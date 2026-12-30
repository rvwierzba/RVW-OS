/*
 * PROJECT:     RVW OS Explorer
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Windows side by side: ready layouts, choice of the window for the free part, joined borders and shake
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include <shellframe.h>
#include "precomp.h"
#include <libernt/dwmframe.h>
#include <libernt/snapwindow.h>
#include "trayflyouts.h"
#include "winpaint.h"
#include "winkeys.h"

extern "C" DWORD_PTR NTAPI NtUserCallTwoParam(DWORD_PTR Param1, DWORD_PTR Param2, DWORD Routine);

#define SNAP_TIMER_DRAG     1
#define SNAP_TIMER_ASSIST   2
#define SNAP_TIMER_HOVER    3

#define SNAP_DRAG_MS        30
#define SNAP_HOVER_MS       150
#define SNAP_HOVER_TICKS    3
#define SNAP_ASK_MS         120

#define SHAKE_TURNS         4
#define SHAKE_MS            1200

#define ASSIST_CARDS        24
#define ASSIST_TIMER        1
#define LAYOUT_ZONES        4

/* A zone in twelfths of the free area of the screen */
struct SNAP_ZONE
{
    BYTE Left, Top, Right, Bottom;
};

struct SNAP_LAYOUT
{
    int Count;
    SNAP_ZONE Zones[LAYOUT_ZONES];
};

static const SNAP_LAYOUT g_Layouts[] =
{
    { 2, { { 0, 0, 6, 12 }, { 6, 0, 12, 12 } } },
    { 2, { { 0, 0, 8, 12 }, { 8, 0, 12, 12 } } },
    { 3, { { 0, 0, 4, 12 }, { 4, 0, 8, 12 }, { 8, 0, 12, 12 } } },
    { 3, { { 0, 0, 6, 12 }, { 6, 0, 12, 6 }, { 6, 6, 12, 12 } } },
    { 4, { { 0, 0, 6, 6 }, { 6, 0, 12, 6 }, { 0, 6, 6, 12 }, { 6, 6, 12, 12 } } },
    { 3, { { 0, 0, 3, 12 }, { 3, 0, 9, 12 }, { 9, 0, 12, 12 } } },
};

typedef CSimpleArray<RECT> CRects;
typedef CSimpleArray<HWND> CWindows;

/* The windows that this file placed itself. Their event is not a wish of the user */
static CWindows g_Placed;

static BOOL IsNear(LONG First, LONG Second)
{
    return abs(First - Second) <= Sc(6);
}

static BOOL WorkArea(HWND hWnd, RECT *Work)
{
    MONITORINFO Monitor = { sizeof(Monitor) };

    if (!GetMonitorInfoW(MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &Monitor))
        return FALSE;
    *Work = Monitor.rcWork;
    return TRUE;
}

static UINT SnapEdge(HWND hWnd)
{
    return (UINT)NtUserCallTwoParam((DWORD_PTR)hWnd, 0, ROS_SNAP_QUERY);
}

static BOOL CanPlace(HWND hWnd)
{
    const LONG_PTR Style = ::GetWindowLongPtrW(hWnd, GWL_STYLE);

    return IsTaskWindow(hWnd) && (Style & WS_THICKFRAME) && !(Style & WS_CHILD) && !IsHungAppWindow(hWnd);
}

static RECT ZoneRect(const RECT &Work, const SNAP_ZONE &Zone)
{
    const int cx = Work.right - Work.left, cy = Work.bottom - Work.top;
    const RECT Rect = { Work.left + cx * Zone.Left / 12, Work.top + cy * Zone.Top / 12,
                        Work.left + cx * Zone.Right / 12, Work.top + cy * Zone.Bottom / 12 };

    return Rect;
}

/* The edge gives the window its old place back when it is dragged away */
static VOID PlaceWindow(HWND hWnd, const RECT &Rect)
{
    RECT Work, Now;
    UINT Edge;

    if (!::IsWindow(hWnd) || !WorkArea(hWnd, &Work))
        return;
    if (::IsIconic(hWnd) || ::IsZoomed(hWnd))
        ::ShowWindow(hWnd, SW_RESTORE);
    Edge = (Rect.left - Work.left) + (Rect.right - Work.left) <= Work.right - Work.left ? HTLEFT : HTRIGHT;
    if (Rect.bottom - Rect.top < Work.bottom - Work.top)
    {
        if (Rect.top == Work.top)
            Edge = Edge == HTLEFT ? HTTOPLEFT : HTTOPRIGHT;
        else
            Edge = Edge == HTLEFT ? HTBOTTOMLEFT : HTBOTTOMRIGHT;
    }
    if (NtUserCallTwoParam((DWORD_PTR)hWnd, Edge, ROS_SNAP_WINDOW))
        g_Placed.Add(hWnd);
    if (::GetWindowRect(hWnd, &Now) && !EqualRect(&Now, &Rect))
        ::SetWindowPos(hWnd, HWND_TOP, Rect.left, Rect.top, Rect.right - Rect.left, Rect.bottom - Rect.top, SWP_NOACTIVATE);
}

struct FIND_AT
{
    POINT Point;
    HWND Skip, Found;
};

static BOOL CALLBACK FindAt(HWND hWnd, LPARAM lParam)
{
    FIND_AT *Find = (FIND_AT *)lParam;
    RECT Rect;

    if (hWnd == Find->Skip || !IsTaskWindow(hWnd) || ::IsIconic(hWnd) || !::GetWindowRect(hWnd, &Rect) || !PtInRect(&Rect, Find->Point))
        return TRUE;
    Find->Found = hWnd;
    return FALSE;
}

/* The placed window that is seen in the middle of an area */
static HWND PlacedAt(const RECT &Rect, HWND Skip)
{
    FIND_AT Find = { { (Rect.left + Rect.right) / 2, (Rect.top + Rect.bottom) / 2 }, Skip, NULL };

    EnumWindows(FindAt, (LPARAM)&Find);
    return Find.Found && !::IsZoomed(Find.Found) && SnapEdge(Find.Found) != HTNOWHERE ? Find.Found : NULL;
}

struct ASSIST_CARD
{
    HWND hWnd;
    WCHAR Title[128];
    HICON Icon;
    HBITMAP Picture;
    SIZE Size;
    BOOL Asked;
    RECT Rect;
};

typedef CWinTraits<WS_POPUP, WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE> CQuietTraits;

/* Fills a free part of the screen with the other windows, to choose the one that goes there */
class CAssistWnd : public CWindowImpl<CAssistWnd, CWindow, CToolTraits>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWSnapAssist", 0, COLOR_WINDOW)

    CRects m_Zones;
    CWindows m_Used;
    CSimpleArray<ASSIST_CARD> m_Cards;
    RECT m_Zone;
    int m_Columns, m_Selected;
    BOOL m_Leaving;
    HWND m_Last;
    SM2_FLYOUT_PALETTE m_Palette;
    HFONT m_Font, m_Bold;

    CAssistWnd() : m_Columns(1), m_Selected(0), m_Leaving(FALSE), m_Last(NULL), m_Font(NULL), m_Bold(NULL)
    {
        SetRectEmpty(&m_Zone);
    }

    static BOOL CALLBACK AddWindow(HWND hWnd, LPARAM lParam)
    {
        CAssistWnd *This = (CAssistWnd *)lParam;
        ASSIST_CARD Card = { hWnd };

        if (This->m_Used.Find(hWnd) >= 0 || !CanPlace(hWnd))
            return TRUE;
        InternalGetWindowText(hWnd, Card.Title, _countof(Card.Title));
        Card.Icon = TrayWindow_GetIcon(hWnd);
        This->m_Cards.Add(Card);
        return This->m_Cards.GetSize() < ASSIST_CARDS;
    }

    VOID Layout()
    {
        const int cx = m_Zone.right - m_Zone.left, cy = m_Zone.bottom - m_Zone.top;
        const int Count = m_Cards.GetSize(), Gap = Sc(14), Title = Sc(34), Margin = Sc(24), Head = Sc(56);
        int cxCard = 0, cyCard = 0;

        for (int Columns = 1; Columns <= Count; Columns++)
        {
            const int Rows = (Count + Columns - 1) / Columns;
            int Width = (cx - 2 * Margin - (Columns - 1) * Gap) / Columns;

            Width = min(min(Width, ((cy - Head - Margin - (Rows - 1) * Gap) / Rows - Title) * 16 / 10), Sc(300));
            if (Width > cxCard)
            {
                cxCard = Width;
                m_Columns = Columns;
            }
        }
        cxCard = max(cxCard, Sc(120));
        cyCard = cxCard * 10 / 16 + Title;

        const int Rows = (Count + m_Columns - 1) / m_Columns;
        const int y = Head + max(0, (cy - Head - Margin - Rows * cyCard - (Rows - 1) * Gap) / 2);

        for (int i = 0; i < Count; i++)
        {
            const int Row = i / m_Columns, InRow = min(m_Columns, Count - Row * m_Columns);
            const int Left = (cx - InRow * cxCard - (InRow - 1) * Gap) / 2 + (i % m_Columns) * (cxCard + Gap);

            SetRect(&m_Cards[i].Rect, Left, y + Row * (cyCard + Gap), Left + cxCard, y + Row * (cyCard + Gap) + cyCard);
        }
    }

    /* The next free part, FALSE when nothing is left to choose */
    BOOL Next()
    {
        if (!m_Zones.GetSize())
            return FALSE;
        m_Zone = m_Zones[0];
        m_Zones.RemoveAt(0);
        FreeCards();
        EnumWindows(AddWindow, (LPARAM)this);
        if (!m_Cards.GetSize())
            return FALSE;
        m_Selected = 0;
        Layout();
        return TRUE;
    }

    BOOL Open()
    {
        if (!Next())
            return FALSE;
        StartMenu2_GetFlyoutPalette(&m_Palette);
        m_Font = MakeFont(12, FW_NORMAL);
        m_Bold = MakeFont(15, FW_SEMIBOLD);
        if (!Create(NULL, m_Zone))
            return FALSE;
        SetPropW(m_hWnd, DWM_PROP_CORNER_RADIUS, (HANDLE)(ULONG_PTR)Sc(8));
        Show();
        return TRUE;
    }

    VOID Show()
    {
        const int Edge = Sc(4);

        ::SetWindowPos(m_hWnd, HWND_TOPMOST, m_Zone.left + Edge, m_Zone.top + Edge, m_Zone.right - m_Zone.left - 2 * Edge,
                       m_Zone.bottom - m_Zone.top - 2 * Edge, SWP_SHOWWINDOW);
        SetForegroundWindow(m_hWnd);
        SetFocus();
        Invalidate(FALSE);
        UpdateWindow();
        SetTimer(ASSIST_TIMER, 10, NULL);
    }

    VOID Close()
    {
        const BOOL Active = ::GetForegroundWindow() == m_hWnd;
        const HWND Last = m_Last;

        if (m_Leaving)
            return;
        m_Leaving = TRUE;
        DestroyWindow();
        if (Active && ::IsWindow(Last))
            SetForegroundWindow(Last);
    }

    VOID Use(int Index)
    {
        const HWND hWnd = m_Cards[Index].hWnd;

        m_Leaving = TRUE;
        PlaceWindow(hWnd, m_Zone);
        SetForegroundWindow(hWnd);
        m_Used.Add(hWnd);
        m_Last = hWnd;
        m_Leaving = FALSE;
        if (Next())
            Show();
        else
            Close();
    }

    int HitTest(LPARAM lParam) const
    {
        const POINT Point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

        for (int i = 0; i < m_Cards.GetSize(); i++)
        {
            if (PtInRect(&m_Cards[i].Rect, Point))
                return i;
        }
        return -1;
    }

    VOID Select(int Index)
    {
        const int Count = m_Cards.GetSize();

        m_Selected = (Index % Count + Count) % Count;
        Invalidate(FALSE);
    }

    LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL &)
    {
        CBufferedPaint Paint(m_hWnd);
        RECT Head = { Sc(24), Sc(8), Paint.Rect.right - Sc(24), Sc(52) };
        HGDIOBJ Old = SelectObject(Paint.Dc, m_Bold);

        FillSolid(Paint.Dc, &Paint.Rect, m_Palette.PanelBg);
        SetTextColor(Paint.Dc, m_Palette.PanelText);
        DrawTextW(Paint.Dc, Text(IDS_WK_ASSIST), -1, &Head, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(Paint.Dc, m_Font);
        for (int i = 0; i < m_Cards.GetSize(); i++)
        {
            const ASSIST_CARD &Card = m_Cards[i];
            RECT Rect = Card.Rect, Title = Card.Rect;

            if (i == m_Selected)
            {
                InflateRect(&Rect, Sc(2), Sc(2));
                ShellFrame::FillRoundSmooth(Paint.Dc, Rect, (float)Sc(10), m_Palette.AccentBg);
            }
            ShellFrame::FillRoundSmooth(Paint.Dc, Card.Rect, (float)Sc(8), m_Palette.HotFill);
            Title.bottom = Title.top + Sc(34);
            if (Card.Icon)
                DrawIconEx(Paint.Dc, Title.left + Sc(10), Title.top + Sc(9), Card.Icon, Sc(16), Sc(16), 0, NULL, DI_NORMAL);
            Title.left += Sc(34);
            Title.right -= Sc(10);
            DrawTextW(Paint.Dc, Card.Title, -1, &Title, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            Rect = Card.Rect;
            Rect.top += Sc(34);
            if (Card.Picture)
                DrawBitmap(Paint.Dc, Card.Picture, (Rect.left + Rect.right - Card.Size.cx) / 2,
                           (Rect.top + Rect.bottom - Sc(8) - Card.Size.cy) / 2, Card.Size.cx, Card.Size.cy, 0, 0);
            else if (Card.Icon)
                DrawIconEx(Paint.Dc, (Rect.left + Rect.right - Sc(40)) / 2, (Rect.top + Rect.bottom - Sc(40)) / 2, Card.Icon,
                           Sc(40), Sc(40), 0, NULL, DI_NORMAL);
        }
        SelectObject(Paint.Dc, Old);
        return 0;
    }

    LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL &)
    {
        return 1;
    }

    LRESULT OnTimer(UINT, WPARAM, LPARAM, BOOL &)
    {
        for (int i = 0; i < m_Cards.GetSize(); i++)
        {
            ASSIST_CARD &Card = m_Cards[i];

            if (Card.Asked)
                continue;
            Card.Asked = TRUE;
            Card.Picture = TrayWindow_Capture(Card.hWnd, Card.Rect.right - Card.Rect.left - Sc(16),
                                              Card.Rect.bottom - Card.Rect.top - Sc(42), &Card.Size);
            InvalidateRect(&Card.Rect, FALSE);
            return 0;
        }
        KillTimer(ASSIST_TIMER);
        return 0;
    }

    LRESULT OnMouseMove(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        const int Hit = HitTest(lParam);

        if (Hit >= 0 && Hit != m_Selected)
            Select(Hit);
        return 0;
    }

    LRESULT OnButtonUp(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        const int Hit = HitTest(lParam);

        if (Hit < 0)
            Close();
        else
            Use(Hit);
        return 0;
    }

    LRESULT OnKeyDown(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        switch (wParam)
        {
            case VK_ESCAPE:
                Close();
                break;
            case VK_RETURN:
            case VK_SPACE:
                Use(m_Selected);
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
        if (LOWORD(wParam) == WA_INACTIVE && !m_Leaving)
            PostMessage(WM_CLOSE);
        return 0;
    }

    LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL &)
    {
        /* The focus came back while the next part was being opened */
        if (::GetForegroundWindow() != m_hWnd)
            Close();
        return 0;
    }

    VOID FreeCards()
    {
        for (int i = 0; i < m_Cards.GetSize(); i++)
        {
            if (m_Cards[i].Picture)
                DeleteObject(m_Cards[i].Picture);
        }
        m_Cards.RemoveAll();
    }

    virtual void OnFinalMessage(HWND) override;

    ~CAssistWnd()
    {
        FreeCards();
        if (m_Font)
            DeleteObject(m_Font);
        if (m_Bold)
            DeleteObject(m_Bold);
    }

    BEGIN_MSG_MAP(CAssistWnd)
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

static CAssistWnd *g_Assist;

void CAssistWnd::OnFinalMessage(HWND)
{
    if (g_Assist == this)
        g_Assist = NULL;
    delete this;
}

static VOID OpenAssist(HWND hWnd, const CRects &Zones)
{
    CAssistWnd *Assist;

    if (g_Assist)
        g_Assist->Close();
    if (!Zones.GetSize())
        return;
    Assist = new CAssistWnd();
    for (int i = 0; i < Zones.GetSize(); i++)
        Assist->m_Zones.Add(Zones[i]);
    Assist->m_Used.Add(hWnd);
    Assist->m_Last = hWnd;
    if (Assist->Open())
        g_Assist = Assist;
    else if (!Assist->IsWindow())
        delete Assist;
}

/* Little pictures of the screen, each part of them is a place for the window */
class CLayoutsWnd : public CWindowImpl<CLayoutsWnd, CWindow, CQuietTraits>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWSnapLayouts", CS_DROPSHADOW, COLOR_WINDOW)

    enum { Columns = 3, Rows = (_countof(g_Layouts) + Columns - 1) / Columns };

    HWND m_Target;
    int m_Hot;
    BOOL m_Keys;
    POINT m_Rest;
    SM2_FLYOUT_PALETTE m_Palette;

    CLayoutsWnd() : m_Target(NULL), m_Hot(-1), m_Keys(FALSE)
    {
        m_Rest.x = m_Rest.y = -1;
    }

    static SIZE WindowSize()
    {
        const SIZE Size = { Columns * Sc(100) + (Columns + 1) * Sc(12), Rows * Sc(62) + (Rows + 1) * Sc(12) };

        return Size;
    }

    static int ZoneCount()
    {
        int Count = 0;

        for (int i = 0; i < (int)_countof(g_Layouts); i++)
            Count += g_Layouts[i].Count;
        return Count;
    }

    static BOOL Zone(int Index, int *Layout, int *Part)
    {
        for (int i = 0; Index >= 0 && i < (int)_countof(g_Layouts); i++)
        {
            if (Index < g_Layouts[i].Count)
            {
                *Layout = i;
                *Part = Index;
                return TRUE;
            }
            Index -= g_Layouts[i].Count;
        }
        return FALSE;
    }

    static RECT PartRect(int Layout, int Part)
    {
        const int x = Sc(12) + Layout % Columns * Sc(112), y = Sc(12) + Layout / Columns * Sc(74), Gap = max(1, Sc(2));
        const RECT Box = { x, y, x + Sc(100), y + Sc(62) };
        RECT Rect = ZoneRect(Box, g_Layouts[Layout].Zones[Part]);

        InflateRect(&Rect, -Gap, -Gap);
        return Rect;
    }

    BOOL Open(HWND Target, int x, int y, BOOL Keys)
    {
        const SIZE Size = WindowSize();
        RECT Work, Rect;

        if (!WorkArea(Target, &Work))
            return FALSE;
        m_Target = Target;
        m_Keys = Keys;
        m_Hot = Keys ? 0 : -1;
        x = max(Work.left + Sc(4), min(x, Work.right - Size.cx - Sc(4)));
        y = max(Work.top + Sc(4), min(y, Work.bottom - Size.cy - Sc(4)));
        SetRect(&Rect, x, y, x + Size.cx, y + Size.cy);
        StartMenu2_GetFlyoutPalette(&m_Palette);
        if (!Create(NULL, Rect, NULL, WS_POPUP, WS_EX_TOOLWINDOW | WS_EX_TOPMOST | (Keys ? 0 : WS_EX_NOACTIVATE)))
            return FALSE;
        SetPropW(m_hWnd, DWM_PROP_CORNER_RADIUS, (HANDLE)(ULONG_PTR)Sc(8));
        GetCursorPos(&m_Rest);
        ::SetWindowPos(m_hWnd, HWND_TOPMOST, x, y, Size.cx, Size.cy, SWP_SHOWWINDOW | (Keys ? 0 : SWP_NOACTIVATE));
        if (Keys)
        {
            SetForegroundWindow(m_hWnd);
            SetFocus();
        }
        UpdateWindow();
        return TRUE;
    }

    VOID SetHot(int Hot)
    {
        if (Hot == m_Hot)
            return;
        m_Hot = Hot;
        Invalidate(FALSE);
        UpdateWindow();
    }

    int HitScreen(POINT Point) const
    {
        int Layout, Part;

        ::ScreenToClient(m_hWnd, &Point);
        for (int i = 0; Zone(i, &Layout, &Part); i++)
        {
            const RECT Rect = PartRect(Layout, Part);

            if (PtInRect(&Rect, Point))
                return i;
        }
        return -1;
    }

    VOID Use(int Index)
    {
        const HWND Target = m_Target;
        int Layout, Part;
        CRects Zones;
        RECT Work;

        if (!Zone(Index, &Layout, &Part) || !WorkArea(Target, &Work))
            return;
        DestroyWindow();
        for (int i = 0; i < g_Layouts[Layout].Count; i++)
        {
            if (i != Part)
                Zones.Add(ZoneRect(Work, g_Layouts[Layout].Zones[i]));
        }
        PlaceWindow(Target, ZoneRect(Work, g_Layouts[Layout].Zones[Part]));
        SetForegroundWindow(Target);
        OpenAssist(Target, Zones);
    }

    LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL &)
    {
        CBufferedPaint Paint(m_hWnd);
        int Layout, Part;

        FillSolid(Paint.Dc, &Paint.Rect, m_Palette.PanelBg);
        for (int i = 0; Zone(i, &Layout, &Part); i++)
        {
            RECT Rect = PartRect(Layout, Part);

            ShellFrame::FillRoundSmooth(Paint.Dc, Rect, (float)Sc(4), i == m_Hot ? m_Palette.AccentBg : m_Palette.DimText);
            if (i == m_Hot)
                continue;
            InflateRect(&Rect, -1, -1);
            ShellFrame::FillRoundSmooth(Paint.Dc, Rect, (float)Sc(3), m_Palette.HotFill);
        }
        return 0;
    }

    LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL &)
    {
        return 1;
    }

    LRESULT OnMouseMove(UINT, WPARAM, LPARAM lParam, BOOL &)
    {
        POINT Point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

        ::ClientToScreen(m_hWnd, &Point);
        /* The window that opens under a resting pointer gets a move too */
        if (m_Keys && Point.x == m_Rest.x && Point.y == m_Rest.y)
            return 0;
        m_Rest.x = -1;
        const int Hit = HitScreen(Point);
        if (Hit >= 0 || !m_Keys)
            SetHot(Hit);
        return 0;
    }

    LRESULT OnButtonUp(UINT, WPARAM, LPARAM, BOOL &)
    {
        Use(m_Hot);
        return 0;
    }

    LRESULT OnMouseActivate(UINT, WPARAM, LPARAM, BOOL &)
    {
        return m_Keys ? MA_ACTIVATE : MA_NOACTIVATE;
    }

    LRESULT OnKeyDown(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        const int Count = ZoneCount();

        switch (wParam)
        {
            case VK_ESCAPE:
                Leave();
                break;
            case VK_RETURN:
            case VK_SPACE:
                Use(m_Hot);
                break;
            case VK_TAB:
                SetHot((m_Hot + (GetKeyState(VK_SHIFT) < 0 ? Count - 1 : 1)) % Count);
                break;
            case VK_LEFT:
                SetHot((m_Hot + Count - 1) % Count);
                break;
            case VK_RIGHT:
                SetHot((m_Hot + 1) % Count);
                break;
            case VK_UP:
            case VK_DOWN:
                MoveRow(wParam == VK_UP ? -Columns : Columns);
                break;
        }
        return 0;
    }

    VOID MoveRow(int Step)
    {
        int Layout, Part, Index = 0;

        if (!Zone(m_Hot, &Layout, &Part) || Layout + Step < 0 || Layout + Step >= (int)_countof(g_Layouts))
            return;
        for (int i = 0; i < Layout + Step; i++)
            Index += g_Layouts[i].Count;
        SetHot(Index);
    }

    VOID Leave()
    {
        const HWND Target = m_Target;
        const BOOL Active = ::GetForegroundWindow() == m_hWnd;

        DestroyWindow();
        if (Active && ::IsWindow(Target))
            SetForegroundWindow(Target);
    }

    LRESULT OnActivate(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        if (LOWORD(wParam) == WA_INACTIVE && m_Keys)
            PostMessage(WM_CLOSE);
        return 0;
    }

    LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL &)
    {
        Leave();
        return 0;
    }

    virtual void OnFinalMessage(HWND) override;

    BEGIN_MSG_MAP(CLayoutsWnd)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnButtonUp)
        MESSAGE_HANDLER(WM_MOUSEACTIVATE, OnMouseActivate)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
        MESSAGE_HANDLER(WM_CLOSE, OnClose)
    END_MSG_MAP()
};

static CLayoutsWnd *g_LayoutsWnd;

void CLayoutsWnd::OnFinalMessage(HWND)
{
    if (g_LayoutsWnd == this)
        g_LayoutsWnd = NULL;
    delete this;
}

static VOID OpenLayouts(HWND Target, int x, int y, BOOL Keys)
{
    if (g_LayoutsWnd)
        g_LayoutsWnd->DestroyWindow();
    g_LayoutsWnd = new CLayoutsWnd();
    if (!g_LayoutsWnd->Open(Target, x, y, Keys) && g_LayoutsWnd && !g_LayoutsWnd->IsWindow())
    {
        delete g_LayoutsWnd;
        g_LayoutsWnd = NULL;
    }
}

struct SNAP_NEIGHBOR
{
    HWND hWnd;
    RECT Rect;
};

/* Follows the windows that the user drags and places */
class CSnapWatcher : public CWindowImpl<CSnapWatcher>
{
public:
    DECLARE_WND_CLASS_EX(L"RVWSnapWatcher", 0, 0)

    HWINEVENTHOOK m_MoveHook, m_SnapHook;
    UINT m_MaximizeMessage;

    HWND m_Drag;
    RECT m_DragStart;
    BOOL m_Moving, m_Sizing;
    CSimpleArray<SNAP_NEIGHBOR> m_Neighbors;

    LONG m_ShakeFrom, m_ShakeLast;
    int m_ShakeWay;
    CSimpleArray<DWORD> m_Turns;

    HWND m_Snapped;
    UINT m_SnappedEdge;

    POINT m_Pointer;
    int m_Still;
    RECT m_Button;
    int m_Away;

    CSnapWatcher() : m_MoveHook(NULL), m_SnapHook(NULL), m_MaximizeMessage(0), m_Drag(NULL), m_Moving(FALSE), m_Sizing(FALSE),
                     m_ShakeFrom(0), m_ShakeLast(0), m_ShakeWay(0), m_Snapped(NULL), m_SnappedEdge(HTNOWHERE), m_Still(0), m_Away(0)
    {
        SetRectEmpty(&m_DragStart);
        SetRectEmpty(&m_Button);
        m_Pointer.x = m_Pointer.y = -1;
    }

    static CSnapWatcher *s_This;

    static VOID CALLBACK OnEvent(HWINEVENTHOOK, DWORD Event, HWND hWnd, LONG Object, LONG Child, DWORD, DWORD)
    {
        if (!s_This || Object != OBJID_WINDOW || !hWnd)
            return;
        if (Event == EVENT_SYSTEM_MOVESIZESTART)
            s_This->StartDrag(hWnd);
        else if (Event == EVENT_SYSTEM_MOVESIZEEND)
            s_This->EndDrag(hWnd);
        else if (Event == EVENT_RVW_SNAPPED)
            s_This->Snapped(hWnd, (UINT)Child);
    }

    BOOL Start()
    {
        if (!Create(HWND_MESSAGE))
            return FALSE;
        s_This = this;
        m_MaximizeMessage = RegisterWindowMessageW(L"RvwIsOverMaximizeButton");
        m_MoveHook = SetWinEventHook(EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MOVESIZEEND, NULL, OnEvent, 0, 0, WINEVENT_OUTOFCONTEXT);
        m_SnapHook = SetWinEventHook(EVENT_RVW_SNAPPED, EVENT_RVW_SNAPPED, NULL, OnEvent, 0, 0, WINEVENT_OUTOFCONTEXT);
        SetTimer(SNAP_TIMER_HOVER, SNAP_HOVER_MS, NULL);
        return TRUE;
    }

    static BOOL CALLBACK AddNeighbor(HWND hWnd, LPARAM lParam)
    {
        CSnapWatcher *This = (CSnapWatcher *)lParam;
        SNAP_NEIGHBOR Neighbor = { hWnd };

        if (hWnd != This->m_Drag && CanPlace(hWnd) && !::IsIconic(hWnd) && ::GetWindowRect(hWnd, &Neighbor.Rect) &&
            PlacedAt(Neighbor.Rect, NULL) == hWnd)
            This->m_Neighbors.Add(Neighbor);
        return TRUE;
    }

    VOID StartDrag(HWND hWnd)
    {
        POINT Point;

        CloseHover();
        if (!CanPlace(hWnd) || ::IsZoomed(hWnd) || !::GetWindowRect(hWnd, &m_DragStart))
            SetRectEmpty(&m_DragStart);
        m_Drag = hWnd;
        m_Moving = m_Sizing = FALSE;
        m_Neighbors.RemoveAll();
        if (!IsRectEmpty(&m_DragStart) && SnapEdge(hWnd) != HTNOWHERE)
            EnumWindows(AddNeighbor, (LPARAM)this);
        GetCursorPos(&Point);
        m_ShakeFrom = m_ShakeLast = Point.x;
        m_ShakeWay = 0;
        m_Turns.RemoveAll();
        SetTimer(SNAP_TIMER_DRAG, SNAP_DRAG_MS, NULL);
    }

    VOID EndDrag(HWND hWnd)
    {
        POINT Point;
        int Hot = -1;

        if (hWnd != m_Drag)
            return;
        KillTimer(SNAP_TIMER_DRAG);
        if (m_Sizing)
            MoveNeighbors();
        m_Drag = NULL;
        if (!g_LayoutsWnd || g_LayoutsWnd->m_Keys)
            return;
        /* Escape gives the window its old place back */
        GetCursorPos(&Point);
        if (GetAsyncKeyState(VK_ESCAPE) >= 0)
            Hot = g_LayoutsWnd->HitScreen(Point);
        if (Hot >= 0)
            g_LayoutsWnd->Use(Hot);
        else
            g_LayoutsWnd->DestroyWindow();
    }

    VOID Snapped(HWND hWnd, UINT Edge)
    {
        const int Own = g_Placed.Find(hWnd);

        if (Own >= 0)
        {
            g_Placed.RemoveAt(Own);
            return;
        }
        m_Snapped = hWnd;
        m_SnappedEdge = Edge;
        SetTimer(SNAP_TIMER_ASSIST, SNAP_ASK_MS, NULL);
    }

    static VOID AddSide(CRects &Zones, const RECT &Side, HWND Skip)
    {
        RECT Upper = Side, Lower = Side;
        HWND First, Second;

        Upper.bottom = Lower.top = (Side.top + Side.bottom) / 2;
        First = PlacedAt(Upper, Skip);
        Second = PlacedAt(Lower, Skip);
        if (!First && !Second)
            Zones.Add(Side);
        else if (!First)
            Zones.Add(Upper);
        else if (!Second)
            Zones.Add(Lower);
    }

    /* What is still free around a window that was just placed */
    VOID Ask()
    {
        const HWND hWnd = m_Snapped;
        RECT Work, Rect, Side;
        CRects Zones;
        BOOL Left;

        if (!::IsWindow(hWnd) || ::IsIconic(hWnd) || ::IsZoomed(hWnd) || SnapEdge(hWnd) != m_SnappedEdge || !IsOn() ||
            !WorkArea(hWnd, &Work) || !::GetWindowRect(hWnd, &Rect))
            return;
        Left = m_SnappedEdge == HTLEFT || m_SnappedEdge == HTTOPLEFT || m_SnappedEdge == HTBOTTOMLEFT;

        /* A window on the other side may have been made wider or narrower before */
        Side = Work;
        if (Left)
            Side.left = Rect.right;
        else
            Side.right = Rect.left;
        const HWND Other = PlacedAt(Side, hWnd);
        RECT OtherRect;
        if (Other && ::GetWindowRect(Other, &OtherRect) && OtherRect.top <= Rect.top && OtherRect.bottom >= Rect.bottom)
        {
            const LONG Border = Left ? OtherRect.left : OtherRect.right;

            if (Border > Work.left + (Work.right - Work.left) / 5 && Border < Work.right - (Work.right - Work.left) / 5 &&
                Border != (Left ? Rect.right : Rect.left))
            {
                if (Left)
                    Rect.right = Side.left = Border;
                else
                    Rect.left = Side.right = Border;
                ::SetWindowPos(hWnd, NULL, Rect.left, Rect.top, Rect.right - Rect.left, Rect.bottom - Rect.top,
                               SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
            }
        }
        if (Rect.bottom - Rect.top < Work.bottom - Work.top)
        {
            RECT Rest = { Rect.left, Work.top, Rect.right, Work.bottom };

            if (Rect.top <= Work.top)
                Rest.top = Rect.bottom;
            else
                Rest.bottom = Rect.top;
            if (!PlacedAt(Rest, hWnd))
                Zones.Add(Rest);
        }
        AddSide(Zones, Side, hWnd);
        OpenAssist(hWnd, Zones);
    }

    static BOOL IsOn()
    {
        DWORD Value = 1, Size = sizeof(Value);

        RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"SnapAssist",
                     RRF_RT_REG_DWORD, NULL, &Value, &Size);
        return Value != 0;
    }

    /* The border between two placed windows moves both */
    VOID MoveNeighbors()
    {
        RECT Now;

        if (!::GetWindowRect(m_Drag, &Now))
            return;
        for (int i = 0; i < m_Neighbors.GetSize(); i++)
        {
            const RECT &Old = m_Neighbors[i].Rect;
            RECT Rect = Old, Current;

            Follow(Rect.left, Old.left);
            Follow(Rect.right, Old.right);
            FollowDown(Rect.top, Old.top);
            FollowDown(Rect.bottom, Old.bottom);
            if (Rect.right - Rect.left < Sc(120) || Rect.bottom - Rect.top < Sc(80) || !::GetWindowRect(m_Neighbors[i].hWnd, &Current) ||
                EqualRect(&Rect, &Current))
                continue;
            ::SetWindowPos(m_Neighbors[i].hWnd, NULL, Rect.left, Rect.top, Rect.right - Rect.left, Rect.bottom - Rect.top,
                           SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
        }
    }

    VOID Follow(LONG &Value, LONG Old) const
    {
        RECT Now;

        if (!::GetWindowRect(m_Drag, &Now))
            return;
        if (Now.right != m_DragStart.right && IsNear(Old, m_DragStart.right))
            Value = Now.right;
        else if (Now.left != m_DragStart.left && IsNear(Old, m_DragStart.left))
            Value = Now.left;
    }

    VOID FollowDown(LONG &Value, LONG Old) const
    {
        RECT Now;

        if (!::GetWindowRect(m_Drag, &Now))
            return;
        if (Now.bottom != m_DragStart.bottom && IsNear(Old, m_DragStart.bottom))
            Value = Now.bottom;
        else if (Now.top != m_DragStart.top && IsNear(Old, m_DragStart.top))
            Value = Now.top;
    }

    VOID Shake(LONG x)
    {
        const int Way = x > m_ShakeLast ? 1 : x < m_ShakeLast ? -1 : 0;
        const DWORD Now = GetTickCount();

        if (Way && Way != m_ShakeWay)
        {
            if (m_ShakeWay && abs(m_ShakeLast - m_ShakeFrom) >= Sc(40))
                m_Turns.Add(Now);
            else
                m_Turns.RemoveAll();
            m_ShakeWay = Way;
            m_ShakeFrom = m_ShakeLast;
        }
        m_ShakeLast = x;
        while (m_Turns.GetSize() && Now - m_Turns[0] > SHAKE_MS)
            m_Turns.RemoveAt(0);
        if (m_Turns.GetSize() >= SHAKE_TURNS)
        {
            m_Turns.RemoveAll();
            WinKeys_OnlyThis();
        }
    }

    VOID OnDrag()
    {
        MONITORINFO Monitor = { sizeof(Monitor) };
        POINT Point;
        RECT Now;

        if (!::IsWindow(m_Drag) || !::GetWindowRect(m_Drag, &Now) || !GetCursorPos(&Point))
        {
            KillTimer(SNAP_TIMER_DRAG);
            return;
        }
        if (!m_Moving && !m_Sizing && !IsRectEmpty(&m_DragStart) && !EqualRect(&Now, &m_DragStart))
        {
            /* A placed window gets its old size back, so only its border says that it is being resized */
            const BOOL Same = Now.left == m_DragStart.left || Now.right == m_DragStart.right;
            const BOOL Level = Now.top == m_DragStart.top || Now.bottom == m_DragStart.bottom;
            const BOOL Size = Now.right - Now.left != m_DragStart.right - m_DragStart.left ||
                              Now.bottom - Now.top != m_DragStart.bottom - m_DragStart.top;

            m_Sizing = Size && Same && Level && SnapEdge(m_Drag) != HTNOWHERE;
            m_Moving = !m_Sizing && !(Size && Same && Level);
        }
        else if (IsRectEmpty(&m_DragStart) && !::IsZoomed(m_Drag) && CanPlace(m_Drag))
            m_Moving = TRUE;
        if (m_Sizing)
        {
            MoveNeighbors();
            return;
        }
        if (!m_Moving)
            return;
        Shake(Point.x);

        GetMonitorInfoW(MonitorFromPoint(Point, MONITOR_DEFAULTTONEAREST), &Monitor);
        if (g_LayoutsWnd)
        {
            RECT Rect;

            g_LayoutsWnd->GetWindowRect(&Rect);
            InflateRect(&Rect, Sc(60), Sc(40));
            if (PtInRect(&Rect, Point))
                g_LayoutsWnd->SetHot(g_LayoutsWnd->HitScreen(Point));
            else
                g_LayoutsWnd->DestroyWindow();
        }
        else if (Point.y <= Monitor.rcWork.top + Sc(6) && CanPlace(m_Drag) &&
                 abs(Point.x - (Monitor.rcWork.left + Monitor.rcWork.right) / 2) < (Monitor.rcWork.right - Monitor.rcWork.left) / 4)
        {
            OpenLayouts(m_Drag, (Monitor.rcWork.left + Monitor.rcWork.right - CLayoutsWnd::WindowSize().cx) / 2,
                        Monitor.rcWork.top + Sc(16), FALSE);
        }
    }

    VOID CloseHover()
    {
        SetRectEmpty(&m_Button);
        if (g_LayoutsWnd && !g_LayoutsWnd->m_Keys)
            g_LayoutsWnd->DestroyWindow();
    }

    BOOL IsOverMaximize(HWND hWnd, POINT Point) const
    {
        const LONG_PTR Style = ::GetWindowLongPtrW(hWnd, GWL_STYLE);
        DWORD_PTR Result = 0;

        if (!(Style & WS_MAXIMIZEBOX) || !CanPlace(hWnd))
            return FALSE;
        if (SendMessageTimeoutW(hWnd, WM_NCHITTEST, 0, MAKELPARAM(Point.x, Point.y), SMTO_ABORTIFHUNG | SMTO_BLOCK, 200, &Result) &&
            Result == HTMAXBUTTON)
            return TRUE;
        /* Programs that draw their own title bar may answer this instead */
        return m_MaximizeMessage && SendMessageTimeoutW(hWnd, m_MaximizeMessage, 0, MAKELPARAM(Point.x, Point.y),
                                                        SMTO_ABORTIFHUNG | SMTO_BLOCK, 200, &Result) && Result == TRUE;
    }

    /* The pointer rests on the maximize button */
    VOID OnHover()
    {
        const BOOL Pressed = GetAsyncKeyState(VK_LBUTTON) < 0;
        POINT Point;

        if (m_Drag || !GetCursorPos(&Point))
            return;
        if (g_LayoutsWnd && !g_LayoutsWnd->m_Keys)
        {
            RECT Rect;

            g_LayoutsWnd->GetWindowRect(&Rect);
            InflateRect(&Rect, Sc(6), Sc(6));
            m_Away = PtInRect(&Rect, Point) || PtInRect(&m_Button, Point) ? 0 : m_Away + 1;
            if (m_Away >= SNAP_HOVER_TICKS || (Pressed && !PtInRect(&Rect, Point)))
                CloseHover();
            return;
        }
        if (Pressed || Point.x != m_Pointer.x || Point.y != m_Pointer.y)
        {
            m_Pointer = Point;
            m_Still = Pressed ? SNAP_HOVER_TICKS + 1 : 0;
            return;
        }
        if (m_Still > SNAP_HOVER_TICKS || ++m_Still != SNAP_HOVER_TICKS || g_LayoutsWnd || g_Assist)
            return;
        const HWND hWnd = ::GetAncestor(WindowFromPoint(Point), GA_ROOT);
        if (!hWnd || !IsOverMaximize(hWnd, Point))
            return;
        SetRect(&m_Button, Point.x - Sc(24), Point.y - Sc(20), Point.x + Sc(24), Point.y + Sc(24));
        m_Away = 0;
        OpenLayouts(hWnd, Point.x - CLayoutsWnd::WindowSize().cx / 2, Point.y + Sc(22), FALSE);
    }

    LRESULT OnTimer(UINT, WPARAM wParam, LPARAM, BOOL &)
    {
        if (wParam == SNAP_TIMER_DRAG)
            OnDrag();
        else if (wParam == SNAP_TIMER_HOVER)
            OnHover();
        else if (wParam == SNAP_TIMER_ASSIST && GetAsyncKeyState(VK_LWIN) >= 0 && GetAsyncKeyState(VK_RWIN) >= 0 &&
                 GetAsyncKeyState(VK_LBUTTON) >= 0)
        {
            /* With the Windows key down the user may still send the window somewhere else */
            KillTimer(SNAP_TIMER_ASSIST);
            Ask();
        }
        return 0;
    }

    BEGIN_MSG_MAP(CSnapWatcher)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
    END_MSG_MAP()
};

CSnapWatcher *CSnapWatcher::s_This;
static CSnapWatcher g_SnapWatcher;

VOID SnapAssist_Start(VOID)
{
    if (!g_SnapWatcher.IsWindow())
        g_SnapWatcher.Start();
}

/* Windows+Z */
VOID SnapAssist_Layouts(VOID)
{
    const HWND hWnd = ::GetForegroundWindow();
    RECT Rect;

    if (g_LayoutsWnd)
    {
        g_LayoutsWnd->Leave();
        return;
    }
    if (!hWnd || !CanPlace(hWnd) || !::GetWindowRect(hWnd, &Rect))
        return;
    OpenLayouts(hWnd, Rect.right - CLayoutsWnd::WindowSize().cx - Sc(8), Rect.top + Sc(40), TRUE);
}
