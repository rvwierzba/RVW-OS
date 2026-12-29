/*
 * PROJECT:     RVW OS Explorer
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Windows that open with the Windows key: part of the screen, open windows and clipboard history
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include <shellframe.h>
#include "precomp.h"
#include <libernt/dwmframe.h>
#include "trayflyouts.h"
#include "winkeys.h"

#define CLIP_ENTRIES        25
#define CLIP_PICTURES       5
#define CLIP_TEXT_MAX       (2 * 1024 * 1024)
#define CLIP_PICTURE_MAX    (64 * 1024 * 1024)
#define CLIP_TIMER_READ     1
#define CLIP_TIMER_PASTE    2
#define CLIP_ROWS           7
#define TASKS_MAX           40

static int Sc(int Value)
{
    return ShellScaleForDpi(Value);
}

static CStringW Text(UINT Id)
{
    CStringW Result;

    Result.LoadStringW(hExplorerInstance, Id);
    return Result;
}

static HFONT MakeFont(int Height, int Weight)
{
    return CreateFontW(-Sc(Height), 0, 0, 0, Weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

static VOID FillSolid(HDC hdc, const RECT *Rect, COLORREF Color)
{
    HBRUSH Brush = CreateSolidBrush(Color);

    FillRect(hdc, Rect, Brush);
    DeleteObject(Brush);
}

static VOID DrawGlyph(HDC hdc, LPCWSTR Name, const RECT &Rect, int Size, COLORREF Color)
{
    HICON Icon = ShellFrame::CreateGlyphIcon(Name, Sc(Size), Color);

    if (!Icon)
        return;
    DrawIconEx(hdc, (Rect.left + Rect.right - Sc(Size)) / 2, (Rect.top + Rect.bottom - Sc(Size)) / 2, Icon, Sc(Size),
               Sc(Size), 0, NULL, DI_NORMAL);
    DestroyIcon(Icon);
}

static VOID DrawBitmap(HDC hdc, HBITMAP Bitmap, int x, int y, int cx, int cy, int xSource, int ySource)
{
    HDC Memory = CreateCompatibleDC(hdc);
    HGDIOBJ Old = SelectObject(Memory, Bitmap);

    BitBlt(hdc, x, y, cx, cy, Memory, xSource, ySource, SRCCOPY);
    SelectObject(Memory, Old);
    DeleteDC(Memory);
}

/* The picture that stays behind while the user chooses something */
static HBITMAP Dimmed(const ULONG *Bits, int cx, int cy, int Percent)
{
    PVOID Target;
    HBITMAP Bitmap = TrayScreenshot_CreateBitmap(cx, cy, &Target);
    const ULONG Scale = Percent * 256 / 100;

    if (!Bitmap)
        return NULL;
    for (SIZE_T i = 0; i < (SIZE_T)cx * cy; i++)
    {
        const ULONG Pixel = Bits[i];

        ((PULONG)Target)[i] = 0xFF000000 | ((((Pixel & 0xFF00FF) * Scale) >> 8) & 0xFF00FF) |
                              ((((Pixel & 0x00FF00) * Scale) >> 8) & 0x00FF00);
    }
    return Bitmap;
}

static BOOL IsTaskWindow(HWND hWnd)
{
    const LONG_PTR ExStyle = ::GetWindowLongPtrW(hWnd, GWL_EXSTYLE);
    WCHAR Class[64];
    DWORD Cloaked = 0;
    RECT Rect;

    if (!::IsWindowVisible(hWnd) || (ExStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) || !::GetWindowTextLengthW(hWnd) ||
        (::GetWindow(hWnd, GW_OWNER) && !(ExStyle & WS_EX_APPWINDOW)) || !::GetWindowRect(hWnd, &Rect) || IsRectEmpty(&Rect))
        return FALSE;
    if (SUCCEEDED(DwmGetWindowAttribute(hWnd, DWMWA_CLOAKED, &Cloaked, sizeof(Cloaked))) && Cloaked)
        return FALSE;
    return !GetClassNameW(hWnd, Class, _countof(Class)) || (wcscmp(Class, L"Progman") && wcscmp(Class, L"Shell_TrayWnd"));
}

/* A paint buffer, so that nothing flickers */
class CBufferedPaint
{
public:
    CBufferedPaint(HWND hWnd) : m_hWnd(hWnd)
    {
        m_Screen = BeginPaint(hWnd, &m_Paint);
        GetClientRect(hWnd, &Rect);
        Dc = CreateCompatibleDC(m_Screen);
        m_Bitmap = CreateCompatibleBitmap(m_Screen, max(1, Rect.right), max(1, Rect.bottom));
        m_Old = SelectObject(Dc, m_Bitmap);
        SetBkMode(Dc, TRANSPARENT);
    }

    ~CBufferedPaint()
    {
        BitBlt(m_Screen, 0, 0, Rect.right, Rect.bottom, Dc, 0, 0, SRCCOPY);
        SelectObject(Dc, m_Old);
        DeleteObject(m_Bitmap);
        DeleteDC(Dc);
        EndPaint(m_hWnd, &m_Paint);
    }

    HDC Dc;
    RECT Rect;

private:
    HWND m_hWnd;
    HDC m_Screen;
    PAINTSTRUCT m_Paint;
    HBITMAP m_Bitmap;
    HGDIOBJ m_Old;
};

typedef CWinTraits<WS_POPUP, WS_EX_TOOLWINDOW | WS_EX_TOPMOST> CToolTraits;

/* Part of the screen: the area that is dragged, the window that is clicked or everything with Enter */

class CSnipWnd : public CWindowImpl<CSnipWnd, CWindow, CToolTraits>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWScreenSnip", 0, COLOR_WINDOW)

    HBITMAP m_Bright, m_Dark;
    PVOID m_Bits;
    int m_cx, m_cy;
    POINT m_Down, m_Now;
    BOOL m_Dragging;
    HWND m_Before;
    CSimpleArray<RECT> m_Windows;
    SM2_FLYOUT_PALETTE m_Palette;
    HFONT m_Font;

    CSnipWnd() : m_Bright(NULL), m_Dark(NULL), m_Bits(NULL), m_cx(0), m_cy(0), m_Dragging(FALSE), m_Before(NULL), m_Font(NULL)
    {
        ZeroMemory(&m_Down, sizeof(m_Down));
        ZeroMemory(&m_Now, sizeof(m_Now));
    }

    static BOOL CALLBACK AddWindow(HWND hWnd, LPARAM lParam)
    {
        CSnipWnd *This = (CSnipWnd *)lParam;
        RECT Rect;

        if (!IsTaskWindow(hWnd) || ::IsIconic(hWnd))
            return TRUE;
        if (FAILED(DwmGetWindowAttribute(hWnd, DWMWA_EXTENDED_FRAME_BOUNDS, &Rect, sizeof(Rect))) &&
            !::GetWindowRect(hWnd, &Rect))
            return TRUE;
        OffsetRect(&Rect, -GetSystemMetrics(SM_XVIRTUALSCREEN), -GetSystemMetrics(SM_YVIRTUALSCREEN));
        This->m_Windows.Add(Rect);
        return TRUE;
    }

    BOOL Open()
    {
        m_Before = ::GetForegroundWindow();
        m_Bright = TrayScreenshot_CaptureScreen(&m_cx, &m_cy, &m_Bits);
        if (!m_Bright)
            return FALSE;
        m_Dark = Dimmed((const ULONG *)m_Bits, m_cx, m_cy, 45);
        EnumWindows(AddWindow, (LPARAM)this);
        StartMenu2_GetFlyoutPalette(&m_Palette);
        m_Font = MakeFont(14, FW_SEMIBOLD);

        RECT Rect = { GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN) };
        Rect.right = Rect.left + m_cx;
        Rect.bottom = Rect.top + m_cy;
        if (!Create(NULL, Rect))
            return FALSE;
        ::SetWindowPos(m_hWnd, HWND_TOPMOST, Rect.left, Rect.top, Rect.right - Rect.left, Rect.bottom - Rect.top, SWP_SHOWWINDOW);
        SetForegroundWindow(m_hWnd);
        SetFocus();
        return TRUE;
    }

    BOOL Selection(RECT *Rect) const
    {
        SetRect(Rect, min(m_Down.x, m_Now.x), min(m_Down.y, m_Now.y), max(m_Down.x, m_Now.x), max(m_Down.y, m_Now.y));
        if (m_Dragging && Rect->right - Rect->left > 4 && Rect->bottom - Rect->top > 4)
            return TRUE;
        for (int i = 0; i < m_Windows.GetSize(); i++)
        {
            const RECT Screen = { 0, 0, m_cx, m_cy };

            if (PtInRect(&m_Windows[i], m_Now))
                return IntersectRect(Rect, &m_Windows[i], &Screen);
        }
        return FALSE;
    }

    VOID Finish(const RECT &Rect)
    {
        const int cx = Rect.right - Rect.left, cy = Rect.bottom - Rect.top;
        PVOID Bits;
        HBITMAP Bitmap = cx > 0 && cy > 0 ? TrayScreenshot_CreateBitmap(cx, cy, &Bits) : NULL;

        for (int y = 0; Bitmap && y < cy; y++)
            CopyMemory((PULONG)Bits + (SIZE_T)y * cx, (const ULONG *)m_Bits + (SIZE_T)(Rect.top + y) * m_cx + Rect.left,
                       cx * sizeof(ULONG));
        Close();
        if (Bitmap)
            TrayScreenshot_ShowBitmap(Bitmap, Bits, cx, cy);
    }

    VOID Close()
    {
        const HWND Before = m_Before;
        const BOOL Active = ::GetForegroundWindow() == m_hWnd;

        DestroyWindow();
        if (Active && ::IsWindow(Before))
            SetForegroundWindow(Before);
    }

    LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL &)
    {
        CBufferedPaint Paint(m_hWnd);
        RECT Rect;

        DrawBitmap(Paint.Dc, m_Dark ? m_Dark : m_Bright, 0, 0, m_cx, m_cy, 0, 0);
        if (Selection(&Rect))
        {
            HBRUSH Brush = CreateSolidBrush(m_Palette.AccentBg);

            DrawBitmap(Paint.Dc, m_Bright, Rect.left, Rect.top, Rect.right - Rect.left, Rect.bottom - Rect.top, Rect.left, Rect.top);
            for (int i = 0; i < Sc(2); i++)
            {
                FrameRect(Paint.Dc, &Rect, Brush);
                InflateRect(&Rect, -1, -1);
            }
            DeleteObject(Brush);
        }
        if (!m_Dragging)
        {
            const CStringW Hint = Text(IDS_WK_SNIP_HINT);
            RECT Box = { 0, 0, 0, 0 };
            MONITORINFO Monitor = { sizeof(Monitor) };
            POINT Point = m_Now;
            HGDIOBJ Old = SelectObject(Paint.Dc, m_Font);

            ClientToScreen(&Point);
            GetMonitorInfoW(MonitorFromPoint(Point, MONITOR_DEFAULTTOPRIMARY), &Monitor);
            ::MapWindowPoints(NULL, m_hWnd, (POINT *)&Monitor.rcMonitor, 2);
            DrawTextW(Paint.Dc, Hint, -1, &Box, DT_SINGLELINE | DT_CALCRECT | DT_NOPREFIX);
            InflateRect(&Box, Sc(18), Sc(10));
            OffsetRect(&Box, (Monitor.rcMonitor.left + Monitor.rcMonitor.right - (Box.right - Box.left)) / 2 - Box.left,
                       Monitor.rcMonitor.top + Sc(24) - Box.top);
            ShellFrame::FillRoundSmooth(Paint.Dc, Box, (float)Sc(10), m_Palette.PanelBg);
            SetTextColor(Paint.Dc, m_Palette.PanelText);
            DrawTextW(Paint.Dc, Hint, -1, &Box, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
            SelectObject(Paint.Dc, Old);
        }
        return 0;
    }

    LRESULT OnButtonDown(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        m_Down.x = m_Now.x = GET_X_LPARAM(lParam);
        m_Down.y = m_Now.y = GET_Y_LPARAM(lParam);
        m_Dragging = TRUE;
        SetCapture();
        Invalidate(FALSE);
        return 0;
    }

    LRESULT OnMouseMove(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        const POINT Point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

        if (Point.x == m_Now.x && Point.y == m_Now.y)
            return 0;
        m_Now = Point;
        Invalidate(FALSE);
        return 0;
    }

    LRESULT OnButtonUp(UINT, WPARAM, LPARAM, BOOL &)
    {
        RECT Rect;

        if (!m_Dragging)
            return 0;
        ReleaseCapture();
        if (Selection(&Rect))
        {
            const RECT Screen = { 0, 0, m_cx, m_cy };

            IntersectRect(&Rect, &Rect, &Screen);
            Finish(Rect);
            return 0;
        }
        m_Dragging = FALSE;
        Invalidate(FALSE);
        return 0;
    }

    LRESULT OnKeyDown(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        if (wParam == VK_ESCAPE)
            Close();
        else if (wParam == VK_RETURN)
        {
            const RECT Screen = { 0, 0, m_cx, m_cy };

            Finish(Screen);
        }
        return 0;
    }

    LRESULT OnCancel(UINT, WPARAM, LPARAM, BOOL &)
    {
        Close();
        return 0;
    }

    LRESULT OnActivate(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        if (LOWORD(wParam) == WA_INACTIVE)
            PostMessage(WM_CLOSE);
        return 0;
    }

    LRESULT OnSetCursor(UINT, WPARAM, LPARAM, BOOL &)
    {
        ::SetCursor(LoadCursorW(NULL, IDC_CROSS));
        return TRUE;
    }

    LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL &)
    {
        return 1;
    }

    virtual void OnFinalMessage(HWND) override;

    ~CSnipWnd()
    {
        if (m_Bright)
            DeleteObject(m_Bright);
        if (m_Dark)
            DeleteObject(m_Dark);
        if (m_Font)
            DeleteObject(m_Font);
    }

    BEGIN_MSG_MAP(CSnipWnd)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
        MESSAGE_HANDLER(WM_LBUTTONDOWN, OnButtonDown)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnButtonUp)
        MESSAGE_HANDLER(WM_RBUTTONUP, OnCancel)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
        MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
        MESSAGE_HANDLER(WM_CLOSE, OnCancel)
    END_MSG_MAP()
};

static CSnipWnd *g_Snip;

void CSnipWnd::OnFinalMessage(HWND)
{
    if (g_Snip == this)
        g_Snip = NULL;
    delete this;
}

VOID WinKeys_Snip(VOID)
{
    if (g_Snip)
        return;
    g_Snip = new CSnipWnd();
    if (!g_Snip->Open() && g_Snip && !g_Snip->IsWindow())
    {
        delete g_Snip;
        g_Snip = NULL;
    }
}

/* The open windows with their pictures */

#define TASKS_TIMER_PICTURE 1

struct TASK_CARD
{
    HWND hWnd;
    HBITMAP Picture;
    SIZE Size;
    SIZE Room;
    BOOL Asked;
    HICON Icon;
    WCHAR Title[128];
    RECT Rect;
    RECT Close;
};

class CTasksWnd : public CWindowImpl<CTasksWnd, CWindow, CToolTraits>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWOpenWindows", 0, COLOR_WINDOW)

    HBITMAP m_Back;
    int m_cx, m_cy, m_Columns, m_Selected;
    BOOL m_HotClose, m_FirstMove;
    LPARAM m_Pointer;
    HWND m_Before;
    RECT m_Screen;
    CSimpleArray<TASK_CARD> m_Cards;
    SM2_FLYOUT_PALETTE m_Palette;
    HFONT m_Font;

    CTasksWnd() : m_Back(NULL), m_cx(0), m_cy(0), m_Columns(1), m_Selected(0), m_HotClose(FALSE), m_FirstMove(TRUE), m_Pointer(-1),
                  m_Before(NULL), m_Font(NULL)
    {
    }

    static BOOL CALLBACK AddWindow(HWND hWnd, LPARAM lParam)
    {
        CTasksWnd *This = (CTasksWnd *)lParam;
        TASK_CARD Card = { hWnd };

        if (!IsTaskWindow(hWnd))
            return TRUE;
        InternalGetWindowText(hWnd, Card.Title, _countof(Card.Title));
        This->m_Cards.Add(Card);
        return This->m_Cards.GetSize() < TASKS_MAX;
    }

    VOID Layout()
    {
        const int Count = m_Cards.GetSize(), Gap = Sc(20), Title = Sc(36), Margin = Sc(48);
        int Best = 0, cxCard = 0, cyCard = 0;

        for (int Columns = 1; Columns <= Count; Columns++)
        {
            const int Rows = (Count + Columns - 1) / Columns;
            int cx = (m_cx - 2 * Margin - (Columns - 1) * Gap) / Columns;
            int cy = (m_cy - 2 * Margin - Sc(60) - (Rows - 1) * Gap) / Rows - Title;

            cx = min(min(cx, cy * 16 / 10), Sc(420));
            if (cx >= Best && cx > 0)
            {
                Best = cxCard = cx;
                cyCard = cx * 10 / 16;
                m_Columns = Columns;
            }
        }
        const int Rows = (Count + m_Columns - 1) / m_Columns, cyRow = cyCard + Title;
        int y = (m_cy - Sc(60) - Rows * cyRow - (Rows - 1) * Gap) / 2;

        for (int i = 0; i < Count; i++)
        {
            const int Row = i / m_Columns, InRow = min(m_Columns, Count - Row * m_Columns);
            const int x = (m_cx - InRow * cxCard - (InRow - 1) * Gap) / 2 + (i % m_Columns) * (cxCard + Gap);
            TASK_CARD &Card = m_Cards[i];

            SetRect(&Card.Rect, x, y + Row * (cyRow + Gap), x + cxCard, y + Row * (cyRow + Gap) + cyRow);
            SetRect(&Card.Close, Card.Rect.right - Sc(32), Card.Rect.top + Sc(4), Card.Rect.right - Sc(4), Card.Rect.top + Sc(32));
            Card.Room.cx = cxCard - Sc(16);
            Card.Room.cy = cyCard - Sc(8);
            if (!Card.Icon)
                Card.Icon = TrayWindow_GetIcon(Card.hWnd);
        }
    }

    BOOL Open()
    {
        MONITORINFO Monitor = { sizeof(Monitor) };
        PVOID Bits, Shot;
        HBITMAP Bitmap;
        int cx, cy;

        m_Before = ::GetForegroundWindow();
        EnumWindows(AddWindow, (LPARAM)this);
        if (!m_Cards.GetSize())
            return FALSE;
        GetMonitorInfoW(MonitorFromWindow(m_Before, MONITOR_DEFAULTTOPRIMARY), &Monitor);
        m_Screen = Monitor.rcMonitor;
        m_cx = m_Screen.right - m_Screen.left;
        m_cy = m_Screen.bottom - m_Screen.top;
        StartMenu2_GetFlyoutPalette(&m_Palette);
        m_Font = MakeFont(13, FW_SEMIBOLD);

        Bitmap = TrayScreenshot_CaptureScreen(&cx, &cy, &Shot);
        if (Bitmap)
        {
            HBITMAP Part = TrayScreenshot_CreateBitmap(m_cx, m_cy, &Bits);
            const int xFrom = m_Screen.left - GetSystemMetrics(SM_XVIRTUALSCREEN);
            const int yFrom = m_Screen.top - GetSystemMetrics(SM_YVIRTUALSCREEN);

            for (int y = 0; Part && y < m_cy; y++)
                CopyMemory((PULONG)Bits + (SIZE_T)y * m_cx, (const ULONG *)Shot + (SIZE_T)(yFrom + y) * cx + xFrom,
                           m_cx * sizeof(ULONG));
            if (Part)
            {
                m_Back = Dimmed((const ULONG *)Bits, m_cx, m_cy, 25);
                DeleteObject(Part);
            }
            DeleteObject(Bitmap);
        }
        Layout();
        m_Selected = m_Cards.GetSize() > 1 && m_Cards[0].hWnd == m_Before ? 1 : 0;
        if (!Create(NULL, m_Screen))
            return FALSE;
        ::SetWindowPos(m_hWnd, HWND_TOPMOST, m_Screen.left, m_Screen.top, m_Screen.right - m_Screen.left, m_Screen.bottom - m_Screen.top, SWP_SHOWWINDOW);
        SetForegroundWindow(m_hWnd);
        SetFocus();
        UpdateWindow();
        SetTimer(TASKS_TIMER_PICTURE, 10, NULL);
        return TRUE;
    }

    VOID Close(HWND Next)
    {
        const BOOL Active = ::GetForegroundWindow() == m_hWnd;

        DestroyWindow();
        if (Next)
            SwitchToThisWindow(Next, TRUE);
        else if (Active && ::IsWindow(m_Before))
            SetForegroundWindow(m_Before);
    }

    VOID CloseCard(int Index)
    {
        ::PostMessageW(m_Cards[Index].hWnd, WM_SYSCOMMAND, SC_CLOSE, 0);
        FreeCard(m_Cards[Index]);
        m_Cards.RemoveAt(Index);
        if (!m_Cards.GetSize())
        {
            Close(NULL);
            return;
        }
        m_Selected = min(m_Selected, m_Cards.GetSize() - 1);
        Layout();
        Invalidate(FALSE);
    }

    VOID Select(int Index)
    {
        const int Count = m_Cards.GetSize();

        m_Selected = (Index % Count + Count) % Count;
        Invalidate(FALSE);
    }

    int HitTest(LPARAM lParam, BOOL *OnClose) const
    {
        const POINT Point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

        for (int i = 0; i < m_Cards.GetSize(); i++)
        {
            if (PtInRect(&m_Cards[i].Rect, Point))
            {
                *OnClose = PtInRect(&m_Cards[i].Close, Point);
                return i;
            }
        }
        *OnClose = FALSE;
        return -1;
    }

    LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL &)
    {
        CBufferedPaint Paint(m_hWnd);
        HGDIOBJ Old = SelectObject(Paint.Dc, m_Font);

        if (m_Back)
            DrawBitmap(Paint.Dc, m_Back, 0, 0, m_cx, m_cy, 0, 0);
        else
            FillSolid(Paint.Dc, &Paint.Rect, RGB(16, 18, 24));
        for (int i = 0; i < m_Cards.GetSize(); i++)
        {
            const TASK_CARD &Card = m_Cards[i];
            RECT Rect = Card.Rect, Title = Card.Rect;

            if (i == m_Selected)
            {
                InflateRect(&Rect, Sc(3), Sc(3));
                ShellFrame::FillRoundSmooth(Paint.Dc, Rect, (float)Sc(13), m_Palette.AccentBg);
            }
            ShellFrame::FillRoundSmooth(Paint.Dc, Card.Rect, (float)Sc(10), m_Palette.PanelBg);
            Title.bottom = Title.top + Sc(36);
            if (Card.Icon)
                DrawIconEx(Paint.Dc, Title.left + Sc(12), Title.top + Sc(10), Card.Icon, Sc(16), Sc(16), 0, NULL, DI_NORMAL);
            Title.left += Sc(36);
            Title.right -= Sc(36);
            SetTextColor(Paint.Dc, m_Palette.PanelText);
            DrawTextW(Paint.Dc, Card.Title, -1, &Title, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            if (i == m_Selected)
            {
                if (m_HotClose)
                    ShellFrame::FillRoundSmooth(Paint.Dc, Card.Close, (float)Sc(6), RGB(196, 43, 28));
                DrawGlyph(Paint.Dc, L"dismiss_16_regular", Card.Close, 16, m_HotClose ? RGB(255, 255, 255) : m_Palette.PanelText);
            }

            Rect = Card.Rect;
            Rect.top += Sc(36);
            if (Card.Picture)
                DrawBitmap(Paint.Dc, Card.Picture, (Rect.left + Rect.right - Card.Size.cx) / 2,
                           (Rect.top + Rect.bottom - Sc(8) - Card.Size.cy) / 2, Card.Size.cx, Card.Size.cy, 0, 0);
            else if (Card.Icon)
                DrawIconEx(Paint.Dc, (Rect.left + Rect.right - Sc(48)) / 2, (Rect.top + Rect.bottom - Sc(48)) / 2, Card.Icon,
                           Sc(48), Sc(48), 0, NULL, DI_NORMAL);
        }
        SelectObject(Paint.Dc, Old);
        return 0;
    }

    LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL &)
    {
        return 1;
    }

    /* A picture can take a while, so the list opens with the icons and gets them one by one */
    LRESULT OnTimer(UINT, WPARAM, LPARAM, BOOL &)
    {
        for (int i = 0; i < m_Cards.GetSize(); i++)
        {
            TASK_CARD &Card = m_Cards[i];

            if (Card.Asked)
                continue;
            Card.Asked = TRUE;
            Card.Picture = TrayWindow_Capture(Card.hWnd, Card.Room.cx, Card.Room.cy, &Card.Size);
            InvalidateRect(&Card.Rect, FALSE);
            return 0;
        }
        KillTimer(TASKS_TIMER_PICTURE);
        return 0;
    }

    LRESULT OnMouseMove(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        BOOL OnClose;
        const int Hit = HitTest(lParam, &OnClose);

        /* The window that opens under a resting pointer gets a move too */
        if (m_FirstMove)
        {
            m_FirstMove = FALSE;
            m_Pointer = lParam;
        }
        if (lParam == m_Pointer)
            return 0;
        m_Pointer = -1;
        if (Hit >= 0 && (Hit != m_Selected || OnClose != m_HotClose))
        {
            m_HotClose = OnClose;
            Select(Hit);
        }
        return 0;
    }

    LRESULT OnButtonUp(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        BOOL OnClose;
        const int Hit = HitTest(lParam, &OnClose);

        if (Hit < 0)
            Close(NULL);
        else if (OnClose)
            CloseCard(Hit);
        else
            Close(m_Cards[Hit].hWnd);
        return 0;
    }

    LRESULT OnKeyDown(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        switch (wParam)
        {
            case VK_ESCAPE:
                Close(NULL);
                break;
            case VK_RETURN:
            case VK_SPACE:
                Close(m_Cards[m_Selected].hWnd);
                break;
            case VK_DELETE:
                CloseCard(m_Selected);
                break;
            case VK_TAB:
                Select(m_Selected + (GetKeyState(VK_SHIFT) < 0 ? -1 : 1));
                break;
            case VK_LEFT:
                Select(m_Selected - 1);
                break;
            case VK_RIGHT:
                Select(m_Selected + 1);
                break;
            case VK_UP:
                if (m_Selected >= m_Columns)
                    Select(m_Selected - m_Columns);
                break;
            case VK_DOWN:
                if (m_Selected + m_Columns < m_Cards.GetSize())
                    Select(m_Selected + m_Columns);
                break;
        }
        return 0;
    }

    LRESULT OnActivate(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        if (LOWORD(wParam) == WA_INACTIVE)
            PostMessage(WM_CLOSE);
        return 0;
    }

    LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL &)
    {
        Close(NULL);
        return 0;
    }

    static VOID FreeCard(TASK_CARD &Card)
    {
        if (Card.Picture)
            DeleteObject(Card.Picture);
        Card.Picture = NULL;
    }

    virtual void OnFinalMessage(HWND) override;

    ~CTasksWnd()
    {
        for (int i = 0; i < m_Cards.GetSize(); i++)
            FreeCard(m_Cards[i]);
        if (m_Back)
            DeleteObject(m_Back);
        if (m_Font)
            DeleteObject(m_Font);
    }

    BEGIN_MSG_MAP(CTasksWnd)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnButtonUp)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
        MESSAGE_HANDLER(WM_CLOSE, OnClose)
    END_MSG_MAP()
};

static CTasksWnd *g_Tasks;

void CTasksWnd::OnFinalMessage(HWND)
{
    if (g_Tasks == this)
        g_Tasks = NULL;
    delete this;
}

VOID WinKeys_Tasks(BOOL Back)
{
    if (g_Tasks)
    {
        g_Tasks->Select(g_Tasks->m_Selected + (Back ? -1 : 1));
        return;
    }
    g_Tasks = new CTasksWnd();
    if (!g_Tasks->Open() && g_Tasks && !g_Tasks->IsWindow())
    {
        delete g_Tasks;
        g_Tasks = NULL;
    }
}

/* What was copied. It lives in memory only and is gone when the session ends */

struct CLIP_ENTRY
{
    UINT Format;
    HGLOBAL Data;
    SIZE_T Size;
    int cx, cy;
    WCHAR Preview[160];
};

static CSimpleArray<CLIP_ENTRY> g_Clips;

static HGLOBAL CopyGlobal(HGLOBAL Source, SIZE_T Size)
{
    HGLOBAL Copy = GlobalAlloc(GMEM_MOVEABLE, Size);
    PVOID From = Copy ? GlobalLock(Source) : NULL, To = From ? GlobalLock(Copy) : NULL;

    if (To)
        CopyMemory(To, From, Size);
    if (From)
        GlobalUnlock(Source);
    if (To)
    {
        GlobalUnlock(Copy);
        return Copy;
    }
    if (Copy)
        GlobalFree(Copy);
    return NULL;
}

static BOOL SameData(const CLIP_ENTRY &Entry, UINT Format, HGLOBAL Data, SIZE_T Size)
{
    BOOL Same = FALSE;

    if (Entry.Format != Format || Entry.Size != Size)
        return FALSE;
    PVOID First = GlobalLock(Entry.Data), Second = GlobalLock(Data);
    if (First && Second)
        Same = !memcmp(First, Second, Size);
    if (First)
        GlobalUnlock(Entry.Data);
    if (Second)
        GlobalUnlock(Data);
    return Same;
}

static VOID RemoveClip(int Index)
{
    GlobalFree(g_Clips[Index].Data);
    g_Clips.RemoveAt(Index);
}

/* Password managers say with these formats that what they copy is not to be kept */
static BOOL IsSecret()
{
    static const UINT Exclude = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    static const UINT Include = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    static const UINT Ignore = RegisterClipboardFormatW(L"Clipboard Viewer Ignore");
    BOOL Secret = FALSE;

    if (IsClipboardFormatAvailable(Exclude) || IsClipboardFormatAvailable(Ignore))
        return TRUE;
    if (IsClipboardFormatAvailable(Include))
    {
        HANDLE Data = GetClipboardData(Include);
        const DWORD *Value = Data && GlobalSize(Data) >= sizeof(DWORD) ? (const DWORD *)GlobalLock(Data) : NULL;

        if (Value)
        {
            Secret = !*Value;
            GlobalUnlock(Data);
        }
    }
    return Secret;
}

static BOOL IsHistoryOn()
{
    DWORD Value = 1, Size = sizeof(Value);

    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Clipboard", L"EnableClipboardHistory", RRF_RT_REG_DWORD, NULL, &Value,
                 &Size);
    return Value != 0;
}

static VOID AddClip()
{
    CLIP_ENTRY Entry = {};
    HANDLE Data;
    int Pictures = 0;

    if (IsSecret())
        return;
    if (IsClipboardFormatAvailable(CF_UNICODETEXT))
        Entry.Format = CF_UNICODETEXT;
    else if (IsClipboardFormatAvailable(CF_DIB))
        Entry.Format = CF_DIB;
    else
        return;
    Data = GetClipboardData(Entry.Format);
    Entry.Size = Data ? GlobalSize(Data) : 0;
    if (Entry.Size < sizeof(WCHAR) || Entry.Size > (Entry.Format == CF_DIB ? CLIP_PICTURE_MAX : CLIP_TEXT_MAX))
        return;
    for (int i = 0; i < g_Clips.GetSize(); i++)
    {
        if (SameData(g_Clips[i], Entry.Format, Data, Entry.Size))
        {
            CLIP_ENTRY Known = g_Clips[i];

            g_Clips.RemoveAt(i);
            g_Clips.Add(Known);
            return;
        }
    }
    Entry.Data = CopyGlobal(Data, Entry.Size);
    if (!Entry.Data)
        return;
    if (Entry.Format == CF_UNICODETEXT)
    {
        const WCHAR *Source = (const WCHAR *)GlobalLock(Entry.Data);
        const SIZE_T Length = Entry.Size / sizeof(WCHAR);
        SIZE_T From = 0, To = 0;

        for (; Source && From < Length && Source[From] && To < _countof(Entry.Preview) - 1; From++)
        {
            const BOOL Space = Source[From] <= L' ';

            if (!Space || (To && Entry.Preview[To - 1] != L' '))
                Entry.Preview[To++] = Space ? L' ' : Source[From];
        }
        if (Source)
            GlobalUnlock(Entry.Data);
        if (!To)
        {
            GlobalFree(Entry.Data);
            return;
        }
    }
    else
    {
        const BITMAPINFOHEADER *Header = (const BITMAPINFOHEADER *)GlobalLock(Entry.Data);

        if (Header && Entry.Size > sizeof(*Header))
        {
            Entry.cx = Header->biWidth;
            Entry.cy = abs(Header->biHeight);
        }
        if (Header)
            GlobalUnlock(Entry.Data);
        if (Entry.cx <= 0 || Entry.cy <= 0)
        {
            GlobalFree(Entry.Data);
            return;
        }
        StringCchPrintfW(Entry.Preview, _countof(Entry.Preview), Text(IDS_WK_CLIP_PICTURE), Entry.cx, Entry.cy);
    }
    g_Clips.Add(Entry);

    for (int i = g_Clips.GetSize() - 1; i >= 0; i--)
    {
        if (g_Clips[i].Format == CF_DIB && ++Pictures > CLIP_PICTURES)
            RemoveClip(i);
    }
    while (g_Clips.GetSize() > CLIP_ENTRIES)
        RemoveClip(0);
}

static VOID PressPaste()
{
    INPUT Keys[4] = {};

    for (UINT i = 0; i < _countof(Keys); i++)
    {
        Keys[i].type = INPUT_KEYBOARD;
        Keys[i].ki.wVk = i == 1 || i == 2 ? 'V' : VK_CONTROL;
        Keys[i].ki.wScan = (WORD)MapVirtualKeyW(Keys[i].ki.wVk, MAPVK_VK_TO_VSC);
        Keys[i].ki.dwFlags = i > 1 ? KEYEVENTF_KEYUP : 0;
    }
    SendInput(_countof(Keys), Keys, sizeof(Keys[0]));
}

class CClipListener : public CWindowImpl<CClipListener>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWClipboardListener", 0, COLOR_WINDOW)

    HWND m_Target;
    int m_Waits;

    CClipListener() : m_Target(NULL), m_Waits(0)
    {
    }

    VOID Paste(HWND Target)
    {
        m_Target = Target;
        m_Waits = 0;
        SetTimer(CLIP_TIMER_PASTE, 50, NULL);
    }

    LRESULT OnUpdate(UINT, WPARAM, LPARAM, BOOL &)
    {
        SetTimer(CLIP_TIMER_READ, 150, NULL);
        return 0;
    }

    LRESULT OnTimer(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        if (wParam == CLIP_TIMER_READ)
        {
            KillTimer(CLIP_TIMER_READ);
            if (IsHistoryOn() && OpenClipboard())
            {
                AddClip();
                CloseClipboard();
            }
        }
        else if (::GetForegroundWindow() == m_Target && GetAsyncKeyState(VK_LWIN) >= 0 && GetAsyncKeyState(VK_RWIN) >= 0 &&
                 GetAsyncKeyState(VK_RETURN) >= 0 && GetAsyncKeyState(VK_LBUTTON) >= 0)
        {
            KillTimer(CLIP_TIMER_PASTE);
            PressPaste();
        }
        else if (++m_Waits > 40)
            KillTimer(CLIP_TIMER_PASTE);
        return 0;
    }

    BEGIN_MSG_MAP(CClipListener)
        MESSAGE_HANDLER(WM_CLIPBOARDUPDATE, OnUpdate)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
    END_MSG_MAP()
};

static CClipListener g_ClipListener;

class CClipWnd : public CWindowImpl<CClipWnd, CWindow, CToolTraits>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWClipboardHistory", CS_DROPSHADOW, COLOR_WINDOW)

    int m_Selected, m_First, m_Hot;
    HWND m_Before;
    BOOL m_HotDelete, m_HotClear;
    RECT m_Clear;
    SM2_FLYOUT_PALETTE m_Palette;
    HFONT m_Font, m_Bold;

    CClipWnd() : m_Selected(0), m_First(0), m_Hot(-1), m_Before(NULL), m_HotDelete(FALSE), m_HotClear(FALSE), m_Font(NULL),
                 m_Bold(NULL)
    {
        SetRectEmpty(&m_Clear);
    }

    /* The newest one comes first */
    static CLIP_ENTRY &Entry(int Index)
    {
        return g_Clips[g_Clips.GetSize() - 1 - Index];
    }

    SIZE WindowSize() const
    {
        const int Rows = max(2, min(CLIP_ROWS, g_Clips.GetSize()));
        const SIZE Size = { Sc(360), Sc(48) + Rows * Sc(60) + Sc(8) };

        return Size;
    }

    RECT RowRect(int Index) const
    {
        const SIZE Size = WindowSize();
        const int y = Sc(48) + (Index - m_First) * Sc(60);
        const RECT Rect = { Sc(8), y, Size.cx - Sc(8), y + Sc(56) };

        return Rect;
    }

    static RECT DeleteRect(const RECT &Row)
    {
        const RECT Rect = { Row.right - Sc(36), Row.top + Sc(12), Row.right - Sc(6), Row.top + Sc(44) };

        return Rect;
    }

    BOOL Open()
    {
        MONITORINFO Monitor = { sizeof(Monitor) };
        GUITHREADINFO Gui = { sizeof(Gui) };
        const SIZE Size = WindowSize();
        const int Radius = Sc(10);
        POINT Point;

        m_Before = ::GetForegroundWindow();
        GetCursorPos(&Point);
        if (GetGUIThreadInfo(GetWindowThreadProcessId(m_Before, NULL), &Gui) && Gui.hwndCaret)
        {
            Point.x = Gui.rcCaret.left;
            Point.y = Gui.rcCaret.bottom + Sc(8);
            ::ClientToScreen(Gui.hwndCaret, &Point);
        }
        GetMonitorInfoW(MonitorFromPoint(Point, MONITOR_DEFAULTTONEAREST), &Monitor);
        Point.x = max(Monitor.rcWork.left + Sc(8), min(Point.x, Monitor.rcWork.right - Size.cx - Sc(8)));
        Point.y = max(Monitor.rcWork.top + Sc(8), min(Point.y, Monitor.rcWork.bottom - Size.cy - Sc(8)));
        StartMenu2_GetFlyoutPalette(&m_Palette);
        m_Font = MakeFont(13, FW_NORMAL);
        m_Bold = MakeFont(14, FW_SEMIBOLD);

        RECT Rect = { Point.x, Point.y, Point.x + Size.cx, Point.y + Size.cy };
        if (!Create(NULL, Rect))
            return FALSE;
        SetPropW(m_hWnd, DWM_PROP_CORNER_RADIUS, (HANDLE)(ULONG_PTR)Radius);
        ::SetWindowPos(m_hWnd, HWND_TOPMOST, Rect.left, Rect.top, Rect.right - Rect.left, Rect.bottom - Rect.top, SWP_SHOWWINDOW);
        SetForegroundWindow(m_hWnd);
        SetFocus();
        return TRUE;
    }

    VOID Close()
    {
        const HWND Before = m_Before;
        const BOOL Active = ::GetForegroundWindow() == m_hWnd;

        DestroyWindow();
        if (Active && ::IsWindow(Before))
            SetForegroundWindow(Before);
    }

    VOID Use(int Index)
    {
        const HWND Before = m_Before;
        HGLOBAL Copy;

        if (Index < 0 || Index >= g_Clips.GetSize())
            return;
        Copy = CopyGlobal(Entry(Index).Data, Entry(Index).Size);
        if (Copy && OpenClipboard())
        {
            EmptyClipboard();
            if (SetClipboardData(Entry(Index).Format, Copy))
                Copy = NULL;
            CloseClipboard();
        }
        if (Copy)
        {
            GlobalFree(Copy);
            return;
        }
        Close();
        g_ClipListener.Paste(Before);
    }

    VOID Changed()
    {
        const SIZE Size = WindowSize();

        m_Selected = max(0, min(m_Selected, g_Clips.GetSize() - 1));
        m_First = max(0, min(m_First, g_Clips.GetSize() - CLIP_ROWS));
        SetWindowPos(NULL, 0, 0, Size.cx, Size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        Invalidate(FALSE);
    }

    VOID Select(int Index)
    {
        if (Index < 0 || Index >= g_Clips.GetSize())
            return;
        m_Selected = Index;
        m_First = max(min(m_First, m_Selected), m_Selected - CLIP_ROWS + 1);
        Invalidate(FALSE);
    }

    VOID Remove(int Index)
    {
        if (Index < 0 || Index >= g_Clips.GetSize())
            return;
        RemoveClip(g_Clips.GetSize() - 1 - Index);
        Changed();
    }

    VOID HitTest(LPARAM lParam)
    {
        const POINT Point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

        m_HotClear = g_Clips.GetSize() && PtInRect(&m_Clear, Point);
        m_Hot = -1;
        m_HotDelete = FALSE;
        for (int i = m_First; i < min(m_First + CLIP_ROWS, g_Clips.GetSize()); i++)
        {
            const RECT Row = RowRect(i), Delete = DeleteRect(Row);

            if (PtInRect(&Row, Point))
            {
                m_Hot = m_Selected = i;
                m_HotDelete = PtInRect(&Delete, Point);
            }
        }
    }

    static VOID DrawPicture(HDC hdc, const CLIP_ENTRY &Clip, const RECT &Box)
    {
        const BITMAPINFO *Info = (const BITMAPINFO *)GlobalLock(Clip.Data);
        const BITMAPINFOHEADER *Header = Info ? &Info->bmiHeader : NULL;
        int cx = Box.right - Box.left, cy = Box.bottom - Box.top;
        SIZE_T Offset, Needed;

        if (!Header)
            return;
        Offset = Header->biSize;
        if (Header->biBitCount <= 8)
            Offset += (Header->biClrUsed ? Header->biClrUsed : 1 << Header->biBitCount) * sizeof(RGBQUAD);
        else if (Header->biCompression == BI_BITFIELDS && Header->biSize == sizeof(BITMAPINFOHEADER))
            Offset += 3 * sizeof(DWORD);
        Needed = Offset + (SIZE_T)(((ULONGLONG)Clip.cx * Header->biBitCount + 31) / 32 * 4) * Clip.cy;
        if ((Header->biCompression == BI_RGB || Header->biCompression == BI_BITFIELDS) && Needed <= Clip.Size)
        {
            if (cx * Clip.cy > cy * Clip.cx)
                cx = max(1, MulDiv(cy, Clip.cx, Clip.cy));
            else
                cy = max(1, MulDiv(cx, Clip.cy, Clip.cx));
            SetStretchBltMode(hdc, HALFTONE);
            SetBrushOrgEx(hdc, 0, 0, NULL);
            StretchDIBits(hdc, (Box.left + Box.right - cx) / 2, (Box.top + Box.bottom - cy) / 2, cx, cy, 0, 0, Clip.cx, Clip.cy,
                          (const BYTE *)Info + Offset, Info, DIB_RGB_COLORS, SRCCOPY);
        }
        GlobalUnlock(Clip.Data);
    }

    LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL &)
    {
        CBufferedPaint Paint(m_hWnd);
        const CStringW Clear = Text(IDS_WK_CLIP_CLEAR);
        RECT Rect = { Sc(16), 0, Paint.Rect.right - Sc(16), Sc(48) }, Size = { 0, 0, 0, 0 };
        HGDIOBJ Old = SelectObject(Paint.Dc, m_Bold);

        FillSolid(Paint.Dc, &Paint.Rect, m_Palette.PanelBg);
        SetTextColor(Paint.Dc, m_Palette.PanelText);
        DrawTextW(Paint.Dc, Text(IDS_WK_CLIP_TITLE), -1, &Rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        SelectObject(Paint.Dc, m_Font);
        if (g_Clips.GetSize())
        {
            DrawTextW(Paint.Dc, Clear, -1, &Size, DT_SINGLELINE | DT_CALCRECT | DT_NOPREFIX);
            SetRect(&m_Clear, Paint.Rect.right - Sc(28) - Size.right, Sc(9), Paint.Rect.right - Sc(8), Sc(39));
            if (m_HotClear)
                ShellFrame::FillRoundSmooth(Paint.Dc, m_Clear, (float)Sc(6), m_Palette.HotFill);
            DrawTextW(Paint.Dc, Clear, -1, &m_Clear, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        }
        else
        {
            SetRect(&Rect, Sc(24), Sc(56), Paint.Rect.right - Sc(24), Paint.Rect.bottom - Sc(16));
            SetTextColor(Paint.Dc, m_Palette.DimText);
            DrawTextW(Paint.Dc, Text(IsHistoryOn() ? IDS_WK_CLIP_EMPTY : IDS_WK_CLIP_OFF), -1, &Rect, DT_WORDBREAK | DT_CENTER | DT_NOPREFIX);
        }
        for (int i = m_First; i < min(m_First + CLIP_ROWS, g_Clips.GetSize()); i++)
        {
            const CLIP_ENTRY &Clip = Entry(i);
            const RECT Row = RowRect(i), Delete = DeleteRect(Row);

            if (i == m_Selected)
                ShellFrame::FillRoundSmooth(Paint.Dc, Row, (float)Sc(8), m_Palette.HotFill);
            Rect = Row;
            InflateRect(&Rect, -Sc(10), -Sc(8));
            Rect.right = Delete.left - Sc(6);
            if (Clip.Format == CF_DIB)
            {
                RECT Box = Rect;

                Box.right = Box.left + Sc(64);
                DrawPicture(Paint.Dc, Clip, Box);
                Rect.left = Box.right + Sc(12);
            }
            SetTextColor(Paint.Dc, m_Palette.PanelText);
            if (Clip.Format == CF_DIB)
                DrawTextW(Paint.Dc, Clip.Preview, -1, &Rect, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            else
                DrawTextW(Paint.Dc, Clip.Preview, -1, &Rect, DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS | DT_NOPREFIX);
            if (i == m_Selected)
                DrawGlyph(Paint.Dc, L"delete_16_regular", Delete, 16, m_HotDelete ? m_Palette.AccentBg : m_Palette.DimText);
        }
        SelectObject(Paint.Dc, Old);
        return 0;
    }

    LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL &)
    {
        return 1;
    }

    LRESULT OnMouseMove(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        HitTest(lParam);
        Invalidate(FALSE);
        return 0;
    }

    LRESULT OnButtonUp(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        HitTest(lParam);
        if (m_HotClear)
        {
            while (g_Clips.GetSize())
                RemoveClip(0);
            Changed();
        }
        else if (m_HotDelete)
            Remove(m_Hot);
        else
            Use(m_Hot);
        return 0;
    }

    LRESULT OnWheel(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        m_First += GET_WHEEL_DELTA_WPARAM(wParam) > 0 ? -1 : 1;
        Changed();
        return 0;
    }

    LRESULT OnKeyDown(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        if (wParam == VK_ESCAPE)
            Close();
        else if (wParam == VK_RETURN)
            Use(m_Selected);
        else if (wParam == VK_DELETE)
            Remove(m_Selected);
        else if (wParam == VK_UP || wParam == VK_DOWN)
            Select(m_Selected + (wParam == VK_UP ? -1 : 1));
        else if (wParam == VK_HOME || wParam == VK_END)
            Select(wParam == VK_HOME ? 0 : g_Clips.GetSize() - 1);
        return 0;
    }

    LRESULT OnActivate(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        if (LOWORD(wParam) == WA_INACTIVE)
            PostMessage(WM_CLOSE);
        return 0;
    }

    LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL &)
    {
        Close();
        return 0;
    }

    virtual void OnFinalMessage(HWND) override;

    ~CClipWnd()
    {
        if (m_Font)
            DeleteObject(m_Font);
        if (m_Bold)
            DeleteObject(m_Bold);
    }

    BEGIN_MSG_MAP(CClipWnd)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnButtonUp)
        MESSAGE_HANDLER(WM_MOUSEWHEEL, OnWheel)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
        MESSAGE_HANDLER(WM_CLOSE, OnClose)
    END_MSG_MAP()
};

static CClipWnd *g_Clip;

void CClipWnd::OnFinalMessage(HWND)
{
    if (g_Clip == this)
        g_Clip = NULL;
    delete this;
}

VOID WinKeys_Clipboard(VOID)
{
    if (g_Clip)
    {
        g_Clip->Close();
        return;
    }
    g_Clip = new CClipWnd();
    if (!g_Clip->Open() && g_Clip && !g_Clip->IsWindow())
    {
        delete g_Clip;
        g_Clip = NULL;
    }
}

VOID WinKeys_Start(VOID)
{
    ShellFrame::Startup();
    if (!g_ClipListener.IsWindow() && g_ClipListener.Create(HWND_MESSAGE))
        AddClipboardFormatListener(g_ClipListener);
}

/* Windows+Home: only the window in use stays */

static BOOL CALLBACK MinimizeOther(HWND hWnd, LPARAM lParam)
{
    if (hWnd != (HWND)lParam && IsTaskWindow(hWnd) && !::IsIconic(hWnd))
        ShowWindowAsync(hWnd, SW_SHOWMINNOACTIVE);
    return TRUE;
}

static BOOL CALLBACK RestoreOther(HWND hWnd, LPARAM lParam)
{
    if (hWnd != (HWND)lParam && IsTaskWindow(hWnd) && ::IsIconic(hWnd))
        ShowWindowAsync(hWnd, SW_SHOWNOACTIVATE);
    return TRUE;
}

static BOOL CALLBACK FindShown(HWND hWnd, LPARAM lParam)
{
    HWND *Search = (HWND *)lParam;

    if (hWnd == Search[0] || !IsTaskWindow(hWnd) || ::IsIconic(hWnd))
        return TRUE;
    Search[1] = hWnd;
    return FALSE;
}

VOID WinKeys_OnlyThis(VOID)
{
    HWND Search[2] = { ::GetForegroundWindow(), NULL };

    EnumWindows(FindShown, (LPARAM)Search);
    EnumWindows(Search[1] ? MinimizeOther : RestoreOther, (LPARAM)Search[0]);
}
