/*
 * PROJECT:     RVW OS Explorer
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Small tools of the Windows key: window that stays on top, color picker and emoji
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include <shellframe.h>
#include "precomp.h"
#include <gdiplus.h>
#include <libernt/dwmframe.h>
#include "trayflyouts.h"
#include "winpaint.h"
#include "winkeys.h"
#include "res/emoji.h"

#define NOTE_MS             1800
#define COLOR_ZOOM          10
#define COLOR_PIXELS        13
#define EMOJI_COLUMNS       8
#define EMOJI_ROWS          (EMOJI_PER_GROUP / EMOJI_COLUMNS)
#define EMOJI_SHEET_COLUMNS 16
#define EMOJI_HOTKEY        1

typedef CWinTraits<WS_POPUP, WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE> CQuietTraits;

/* A short message near the bottom of the screen */
class CNoteWnd : public CWindowImpl<CNoteWnd, CWindow, CQuietTraits>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWNote", CS_DROPSHADOW, COLOR_WINDOW)

    CStringW m_Glyph, m_Text;
    COLORREF m_Color;
    HFONT m_Font;

    CNoteWnd() : m_Color(CLR_INVALID), m_Font(MakeFont(14, FW_SEMIBOLD))
    {
    }

    VOID Show(LPCWSTR Glyph, LPCWSTR Text, COLORREF Color)
    {
        MONITORINFO Monitor = { sizeof(Monitor) };
        RECT Size = { 0, 0, 0, 0 };
        POINT Point;
        HDC hdc = ::GetDC(NULL);
        HGDIOBJ Old = SelectObject(hdc, m_Font);

        m_Glyph = Glyph ? Glyph : L"";
        m_Text = Text;
        m_Color = Color;
        DrawTextW(hdc, m_Text, -1, &Size, DT_SINGLELINE | DT_CALCRECT | DT_NOPREFIX);
        SelectObject(hdc, Old);
        ::ReleaseDC(NULL, hdc);

        const int cx = Size.right + Sc(68), cy = Sc(46);
        GetCursorPos(&Point);
        GetMonitorInfoW(MonitorFromPoint(Point, MONITOR_DEFAULTTOPRIMARY), &Monitor);
        const int x = (Monitor.rcWork.left + Monitor.rcWork.right - cx) / 2, y = Monitor.rcWork.bottom - cy - Sc(24);
        RECT Rect = { x, y, x + cx, y + cy };

        if (!IsWindow() && !Create(NULL, Rect))
            return;
        SetPropW(m_hWnd, DWM_PROP_CORNER_RADIUS, (HANDLE)(ULONG_PTR)Sc(10));
        ::SetWindowPos(m_hWnd, HWND_TOPMOST, x, y, cx, cy, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        Invalidate(FALSE);
        UpdateWindow();
        SetTimer(1, NOTE_MS, NULL);
    }

    LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL &)
    {
        CBufferedPaint Paint(m_hWnd);
        SM2_FLYOUT_PALETTE Palette;
        RECT Rect = { Sc(14), 0, Sc(38), Paint.Rect.bottom };
        HGDIOBJ Old = SelectObject(Paint.Dc, m_Font);

        StartMenu2_GetFlyoutPalette(&Palette);
        FillSolid(Paint.Dc, &Paint.Rect, Palette.PanelBg);
        if (m_Color != CLR_INVALID)
        {
            const RECT Sample = { Sc(16), Sc(13), Sc(36), Sc(33) };

            ShellFrame::FillRoundSmooth(Paint.Dc, Sample, (float)Sc(5), m_Color);
        }
        else if (!m_Glyph.IsEmpty())
            DrawGlyph(Paint.Dc, m_Glyph, Rect, 16, Palette.AccentBg);
        SetRect(&Rect, Sc(48), 0, Paint.Rect.right - Sc(8), Paint.Rect.bottom);
        SetTextColor(Paint.Dc, Palette.PanelText);
        DrawTextW(Paint.Dc, m_Text, -1, &Rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        SelectObject(Paint.Dc, Old);
        return 0;
    }

    LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL &)
    {
        return 1;
    }

    LRESULT OnLeave(UINT, WPARAM, LPARAM, BOOL &)
    {
        DestroyWindow();
        return 0;
    }

    BEGIN_MSG_MAP(CNoteWnd)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
        MESSAGE_HANDLER(WM_TIMER, OnLeave)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnLeave)
    END_MSG_MAP()
};

static VOID ShowNote(LPCWSTR Glyph, LPCWSTR Text, COLORREF Color)
{
    static CNoteWnd *Note;

    if (!Note)
        Note = new CNoteWnd();
    Note->Show(Glyph, Text, Color);
}

VOID WinTools_Note(LPCWSTR Glyph, LPCWSTR Text)
{
    ShowNote(Glyph, Text, CLR_INVALID);
}

/* Windows+Ctrl+T */
VOID WinTools_KeepOnTop(VOID)
{
    const HWND hWnd = ::GetForegroundWindow();
    const BOOL Top = hWnd && (::GetWindowLongPtrW(hWnd, GWL_EXSTYLE) & WS_EX_TOPMOST);

    if (!hWnd || !IsTaskWindow(hWnd))
        return;
    ::SetWindowPos(hWnd, Top ? HWND_NOTOPMOST : HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
    WinTools_Note(Top ? L"pin_off_16_regular" : L"pin_16_regular", Text(Top ? IDS_WK_TOP_OFF : IDS_WK_TOP_ON));
}

static BOOL CopyText(HWND hWnd, const CStringW &Value)
{
    const SIZE_T Size = (Value.GetLength() + 1) * sizeof(WCHAR);
    HGLOBAL Data = GlobalAlloc(GMEM_MOVEABLE, Size);

    if (!Data)
        return FALSE;
    CopyMemory(GlobalLock(Data), (LPCWSTR)Value, Size);
    GlobalUnlock(Data);
    if (::OpenClipboard(hWnd))
    {
        EmptyClipboard();
        if (SetClipboardData(CF_UNICODETEXT, Data))
            Data = NULL;
        CloseClipboard();
    }
    if (!Data)
        return TRUE;
    GlobalFree(Data);
    return FALSE;
}

/* The color of a point of the screen, seen through a lens */
class CColorWnd : public CWindowImpl<CColorWnd, CWindow, CToolTraits>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWColorPicker", 0, COLOR_WINDOW)

    HBITMAP m_Screen;
    PVOID m_Bits;
    int m_cx, m_cy;
    POINT m_Now;
    HWND m_Before;
    BOOL m_Closing;
    SM2_FLYOUT_PALETTE m_Palette;
    HFONT m_Font;

    CColorWnd() : m_Screen(NULL), m_Bits(NULL), m_cx(0), m_cy(0), m_Before(NULL), m_Closing(FALSE), m_Font(NULL)
    {
        ZeroMemory(&m_Now, sizeof(m_Now));
    }

    BOOL Open()
    {
        RECT Rect = { GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN) };

        m_Before = ::GetForegroundWindow();
        m_Screen = TrayScreenshot_CaptureScreen(&m_cx, &m_cy, &m_Bits);
        if (!m_Screen)
            return FALSE;
        StartMenu2_GetFlyoutPalette(&m_Palette);
        m_Font = MakeFont(14, FW_SEMIBOLD);
        GetCursorPos(&m_Now);
        m_Now.x -= Rect.left;
        m_Now.y -= Rect.top;
        Rect.right = Rect.left + m_cx;
        Rect.bottom = Rect.top + m_cy;
        if (!Create(NULL, Rect))
            return FALSE;
        ::SetWindowPos(m_hWnd, HWND_TOPMOST, Rect.left, Rect.top, m_cx, m_cy, SWP_SHOWWINDOW);
        SetForegroundWindow(m_hWnd);
        SetFocus();
        return TRUE;
    }

    VOID Close()
    {
        const BOOL Active = ::GetForegroundWindow() == m_hWnd;
        const HWND Before = m_Before;

        if (m_Closing)
            return;
        m_Closing = TRUE;
        DestroyWindow();
        if (Active && ::IsWindow(Before))
            SetForegroundWindow(Before);
    }

    COLORREF ColorAt(int x, int y) const
    {
        ULONG Pixel;

        if (x < 0 || y < 0 || x >= m_cx || y >= m_cy)
            return RGB(0, 0, 0);
        Pixel = ((const ULONG *)m_Bits)[(SIZE_T)y * m_cx + x];
        return RGB((Pixel >> 16) & 0xFF, (Pixel >> 8) & 0xFF, Pixel & 0xFF);
    }

    static CStringW Name(COLORREF Color)
    {
        CStringW Result;

        Result.Format(L"#%02X%02X%02X", GetRValue(Color), GetGValue(Color), GetBValue(Color));
        return Result;
    }

    RECT LensRect(POINT At) const
    {
        const int Side = COLOR_PIXELS * Sc(COLOR_ZOOM), cy = Side + Sc(40);
        RECT Rect;

        Rect.left = At.x + Sc(24) + Side > m_cx ? At.x - Sc(24) - Side : At.x + Sc(24);
        Rect.top = At.y + Sc(24) + cy > m_cy ? At.y - Sc(24) - cy : At.y + Sc(24);
        Rect.right = Rect.left + Side;
        Rect.bottom = Rect.top + cy;
        return Rect;
    }

    LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL &)
    {
        CBufferedPaint Paint(m_hWnd);
        const RECT Lens = LensRect(m_Now);
        const int Zoom = Sc(COLOR_ZOOM), Half = COLOR_PIXELS / 2;
        const COLORREF Color = ColorAt(m_Now.x, m_Now.y);
        RECT Rect = Lens;
        HGDIOBJ Old = SelectObject(Paint.Dc, m_Font);

        DrawBitmap(Paint.Dc, m_Screen, 0, 0, m_cx, m_cy, 0, 0);
        InflateRect(&Rect, Sc(4), Sc(4));
        ShellFrame::FillRoundSmooth(Paint.Dc, Rect, (float)Sc(8), m_Palette.PanelBg);
        for (int y = 0; y < COLOR_PIXELS; y++)
        {
            for (int x = 0; x < COLOR_PIXELS; x++)
            {
                const RECT Cell = { Lens.left + x * Zoom, Lens.top + y * Zoom, Lens.left + (x + 1) * Zoom, Lens.top + (y + 1) * Zoom };

                FillSolid(Paint.Dc, &Cell, ColorAt(m_Now.x + x - Half, m_Now.y + y - Half));
            }
        }
        SetRect(&Rect, Lens.left + Half * Zoom - 1, Lens.top + Half * Zoom - 1, Lens.left + (Half + 1) * Zoom + 1, Lens.top + (Half + 1) * Zoom + 1);
        FrameRect(Paint.Dc, &Rect, (HBRUSH)GetStockObject(BLACK_BRUSH));
        InflateRect(&Rect, 1, 1);
        FrameRect(Paint.Dc, &Rect, (HBRUSH)GetStockObject(WHITE_BRUSH));

        SetRect(&Rect, Lens.left + Sc(8), Lens.bottom - Sc(31), Lens.left + Sc(30), Lens.bottom - Sc(9));
        ShellFrame::FillRoundSmooth(Paint.Dc, Rect, (float)Sc(5), Color);
        SetRect(&Rect, Lens.left + Sc(40), Lens.bottom - Sc(40), Lens.right, Lens.bottom);
        SetTextColor(Paint.Dc, m_Palette.PanelText);
        DrawTextW(Paint.Dc, Name(Color), -1, &Rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        SelectObject(Paint.Dc, Old);
        return 0;
    }

    LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL &)
    {
        return 1;
    }

    VOID MoveTo(int x, int y)
    {
        const RECT Before = LensRect(m_Now);
        RECT Rect, After;

        m_Now.x = max(0, min(x, m_cx - 1));
        m_Now.y = max(0, min(y, m_cy - 1));
        After = LensRect(m_Now);
        UnionRect(&Rect, &Before, &After);
        InflateRect(&Rect, Sc(6), Sc(6));
        InvalidateRect(&Rect, FALSE);
    }

    LRESULT OnMouseMove(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        MoveTo(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;
    }

    VOID Use()
    {
        const COLORREF Color = ColorAt(m_Now.x, m_Now.y);
        const CStringW Value = Name(Color);
        const BOOL Copied = CopyText(m_hWnd, Value);
        CStringW Message;

        Close();
        Message.Format(Text(IDS_WK_COLOR_COPIED), (LPCWSTR)Value);
        ShowNote(NULL, Copied ? Message : Value, Color);
    }

    LRESULT OnButtonUp(UINT, WPARAM, LPARAM, BOOL &)
    {
        Use();
        return 0;
    }

    LRESULT OnKeyDown(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        const int Step = GetKeyState(VK_SHIFT) < 0 ? 10 : 1;
        int x = 0, y = 0;

        switch (wParam)
        {
            case VK_ESCAPE: Close(); return 0;
            case VK_RETURN: Use(); return 0;
            case VK_LEFT: x = -Step; break;
            case VK_RIGHT: x = Step; break;
            case VK_UP: y = -Step; break;
            case VK_DOWN: y = Step; break;
            default: return 0;
        }
        MoveTo(m_Now.x + x, m_Now.y + y);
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

    virtual void OnFinalMessage(HWND) override;

    ~CColorWnd()
    {
        if (m_Screen)
            DeleteObject(m_Screen);
        if (m_Font)
            DeleteObject(m_Font);
    }

    BEGIN_MSG_MAP(CColorWnd)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnButtonUp)
        MESSAGE_HANDLER(WM_RBUTTONUP, OnCancel)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
        MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
        MESSAGE_HANDLER(WM_CLOSE, OnCancel)
    END_MSG_MAP()
};

static CColorWnd *g_Color;

void CColorWnd::OnFinalMessage(HWND)
{
    if (g_Color == this)
        g_Color = NULL;
    delete this;
}

/* Windows+Shift+C */
VOID WinTools_PickColor(VOID)
{
    if (g_Color)
        return;
    g_Color = new CColorWnd();
    if (!g_Color->Open() && g_Color && !g_Color->IsWindow())
    {
        delete g_Color;
        g_Color = NULL;
    }
}

static Gdiplus::Bitmap *EmojiSheet()
{
    static Gdiplus::Bitmap *Sheet;
    HRSRC Resource = Sheet ? NULL : FindResourceW(hExplorerInstance, MAKEINTRESOURCEW(IDR_EMOJI), RT_RCDATA);
    IStream *Stream;

    if (!Resource)
        return Sheet;
    Stream = SHCreateMemStream((const BYTE *)LockResource(LoadResource(hExplorerInstance, Resource)),
                               SizeofResource(hExplorerInstance, Resource));
    if (!Stream)
        return NULL;
    Sheet = Gdiplus::Bitmap::FromStream(Stream, FALSE);
    Stream->Release();
    if (Sheet && Sheet->GetLastStatus() != Gdiplus::Ok)
    {
        delete Sheet;
        Sheet = NULL;
    }
    return Sheet;
}

/* The program that is being written in keeps the focus, so each emoji goes straight into its text */
class CEmojiWnd : public CWindowImpl<CEmojiWnd, CWindow, CQuietTraits>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWEmoji", CS_DROPSHADOW, COLOR_WINDOW)

    int m_Group, m_Hot, m_HotGroup;
    SM2_FLYOUT_PALETTE m_Palette;

    CEmojiWnd() : m_Group(0), m_Hot(-1), m_HotGroup(-1)
    {
    }

    static int Cell()
    {
        return Sc(42);
    }

    static SIZE WindowSize()
    {
        const SIZE Size = { EMOJI_COLUMNS * Cell() + Sc(16), Sc(52) + EMOJI_ROWS * Cell() + Sc(8) };

        return Size;
    }

    static RECT GroupRect(int Group)
    {
        const int cx = EMOJI_COLUMNS * Cell() / EMOJI_GROUPS;
        const RECT Rect = { Sc(8) + Group * cx, Sc(6), Sc(8) + (Group + 1) * cx, Sc(46) };

        return Rect;
    }

    static RECT ItemRect(int Item)
    {
        const int x = Sc(8) + Item % EMOJI_COLUMNS * Cell(), y = Sc(52) + Item / EMOJI_COLUMNS * Cell();
        const RECT Rect = { x, y, x + Cell(), y + Cell() };

        return Rect;
    }

    BOOL Open()
    {
        MONITORINFO Monitor = { sizeof(Monitor) };
        GUITHREADINFO Gui = { sizeof(Gui) };
        const HWND Front = ::GetForegroundWindow();
        const SIZE Size = WindowSize();
        POINT Point;

        GetCursorPos(&Point);
        if (GetGUIThreadInfo(GetWindowThreadProcessId(Front, NULL), &Gui) && Gui.hwndCaret)
        {
            Point.x = Gui.rcCaret.left;
            Point.y = Gui.rcCaret.bottom + Sc(8);
            ::ClientToScreen(Gui.hwndCaret, &Point);
        }
        GetMonitorInfoW(MonitorFromPoint(Point, MONITOR_DEFAULTTONEAREST), &Monitor);
        Point.x = max(Monitor.rcWork.left + Sc(8), min(Point.x, Monitor.rcWork.right - Size.cx - Sc(8)));
        Point.y = max(Monitor.rcWork.top + Sc(8), min(Point.y, Monitor.rcWork.bottom - Size.cy - Sc(8)));
        StartMenu2_GetFlyoutPalette(&m_Palette);

        RECT Rect = { Point.x, Point.y, Point.x + Size.cx, Point.y + Size.cy };
        if (!Create(NULL, Rect))
            return FALSE;
        SetPropW(m_hWnd, DWM_PROP_CORNER_RADIUS, (HANDLE)(ULONG_PTR)Sc(10));
        ::SetWindowPos(m_hWnd, HWND_TOPMOST, Rect.left, Rect.top, Size.cx, Size.cy, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        RegisterHotKey(m_hWnd, EMOJI_HOTKEY, 0, VK_ESCAPE);
        SetTimer(1, 60, NULL);
        return TRUE;
    }

    static VOID Draw(Gdiplus::Graphics &Graphics, int Index, const RECT &Rect, int Size)
    {
        Gdiplus::Bitmap *Sheet = EmojiSheet();
        const int Group = Index / EMOJI_PER_GROUP, Item = Index % EMOJI_PER_GROUP;
        const int Row = Group * (EMOJI_PER_GROUP / EMOJI_SHEET_COLUMNS) + Item / EMOJI_SHEET_COLUMNS;

        if (Sheet)
            Graphics.DrawImage(Sheet, Gdiplus::Rect((Rect.left + Rect.right - Size) / 2, (Rect.top + Rect.bottom - Size) / 2, Size, Size),
                               Item % EMOJI_SHEET_COLUMNS * EMOJI_CELL, Row * EMOJI_CELL, EMOJI_CELL, EMOJI_CELL, Gdiplus::UnitPixel);
    }

    LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL &)
    {
        CBufferedPaint Paint(m_hWnd);

        FillSolid(Paint.Dc, &Paint.Rect, m_Palette.PanelBg);
        if (m_HotGroup >= 0)
            ShellFrame::FillRoundSmooth(Paint.Dc, GroupRect(m_HotGroup), (float)Sc(6), m_Palette.HotFill);
        if (m_Hot >= 0)
            ShellFrame::FillRoundSmooth(Paint.Dc, ItemRect(m_Hot), (float)Sc(6), m_Palette.HotFill);

        RECT Line = GroupRect(m_Group);
        Line.top = Line.bottom - Sc(3);
        InflateRect(&Line, -Sc(8), 0);
        ShellFrame::FillRoundSmooth(Paint.Dc, Line, (float)Sc(1), m_Palette.AccentBg);

        Gdiplus::Graphics Graphics(Paint.Dc);
        Graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBilinear);
        for (int i = 0; i < EMOJI_GROUPS; i++)
            Draw(Graphics, i * EMOJI_PER_GROUP, GroupRect(i), Sc(22));
        for (int i = 0; i < EMOJI_PER_GROUP; i++)
            Draw(Graphics, m_Group * EMOJI_PER_GROUP + i, ItemRect(i), Sc(30));
        return 0;
    }

    LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL &)
    {
        return 1;
    }

    VOID HitTest(LPARAM lParam)
    {
        const POINT Point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        int Hot = -1, HotGroup = -1;

        for (int i = 0; i < EMOJI_GROUPS; i++)
        {
            const RECT Rect = GroupRect(i);

            if (PtInRect(&Rect, Point))
                HotGroup = i;
        }
        for (int i = 0; i < EMOJI_PER_GROUP; i++)
        {
            const RECT Rect = ItemRect(i);

            if (PtInRect(&Rect, Point))
                Hot = i;
        }
        if (Hot != m_Hot || HotGroup != m_HotGroup)
        {
            m_Hot = Hot;
            m_HotGroup = HotGroup;
            Invalidate(FALSE);
        }
    }

    LRESULT OnMouseMove(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        HitTest(lParam);
        return 0;
    }

    static VOID Type(LPCWSTR Value)
    {
        INPUT Input[16];
        UINT Count = 0;

        ZeroMemory(Input, sizeof(Input));
        for (; *Value && Count + 1 < _countof(Input); Value++)
        {
            for (int Up = 0; Up < 2; Up++, Count++)
            {
                Input[Count].type = INPUT_KEYBOARD;
                Input[Count].ki.wScan = *Value;
                Input[Count].ki.dwFlags = KEYEVENTF_UNICODE | (Up ? KEYEVENTF_KEYUP : 0);
            }
        }
        SendInput(Count, Input, sizeof(INPUT));
    }

    LRESULT OnButtonUp(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        HitTest(lParam);
        if (m_HotGroup >= 0)
        {
            m_Group = m_HotGroup;
            Invalidate(FALSE);
        }
        else if (m_Hot >= 0)
            Type(g_Emoji[m_Group * EMOJI_PER_GROUP + m_Hot]);
        return 0;
    }

    LRESULT OnMouseWheel(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        m_Group = (m_Group + (GET_WHEEL_DELTA_WPARAM(wParam) < 0 ? 1 : EMOJI_GROUPS - 1)) % EMOJI_GROUPS;
        Invalidate(FALSE);
        return 0;
    }

    LRESULT OnMouseActivate(UINT, WPARAM, LPARAM, BOOL &)
    {
        return MA_NOACTIVATE;
    }

    /* A click anywhere else closes it */
    LRESULT OnTimer(UINT, WPARAM, LPARAM, BOOL &)
    {
        POINT Point;
        RECT Rect;

        GetCursorPos(&Point);
        GetWindowRect(&Rect);
        if (GetAsyncKeyState(VK_LBUTTON) < 0 && !PtInRect(&Rect, Point))
            DestroyWindow();
        return 0;
    }

    LRESULT OnHotKey(UINT, WPARAM, LPARAM, BOOL &)
    {
        DestroyWindow();
        return 0;
    }

    LRESULT OnDestroy(UINT, WPARAM, LPARAM, BOOL &bHandled)
    {
        UnregisterHotKey(m_hWnd, EMOJI_HOTKEY);
        bHandled = FALSE;
        return 0;
    }

    virtual void OnFinalMessage(HWND) override;

    BEGIN_MSG_MAP(CEmojiWnd)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnButtonUp)
        MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
        MESSAGE_HANDLER(WM_MOUSEACTIVATE, OnMouseActivate)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
        MESSAGE_HANDLER(WM_HOTKEY, OnHotKey)
        MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
    END_MSG_MAP()
};

static CEmojiWnd *g_EmojiWnd;

void CEmojiWnd::OnFinalMessage(HWND)
{
    if (g_EmojiWnd == this)
        g_EmojiWnd = NULL;
    delete this;
}

/* Windows+. */
VOID WinTools_Emoji(VOID)
{
    if (g_EmojiWnd)
    {
        g_EmojiWnd->DestroyWindow();
        return;
    }
    g_EmojiWnd = new CEmojiWnd();
    if (!g_EmojiWnd->Open() && g_EmojiWnd && !g_EmojiWnd->IsWindow())
    {
        delete g_EmojiWnd;
        g_EmojiWnd = NULL;
    }
}
