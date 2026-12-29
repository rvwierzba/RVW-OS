/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Antivirus window: state, scans, quarantine, history and options
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>
#include <shellframe.h>

#include "rvwguard.h"

using namespace ShellFrame;

#define TIMER_WORK      1
#define TIMER_STATE     2
#define MAX_EVENTS      200

enum class Page
{
    Home,
    Scan,
    Quarantine,
    History,
    Options,
    Count
};

enum class Do
{
    None,
    Go,
    Turn,
    Update,
    ScanQuick,
    ScanFiles,
    ScanComputer,
    ScanChosen,
    Stop,
    Done,
    AddFolder,
    AddFiles,
    Tick,
    Restore,
    Forget,
    ForgetAll,
    Isolate,
    Keep,
    Switch,
    Choose,
    ExcludeFolder,
    ExcludeFile,
    Include,
    ClearHistory
};

enum class Look
{
    Nav,
    Primary,
    Button,
    Quiet,
    Tile,
    Tick,
    Switch,
    Segment
};

struct Control
{
    Look Style;
    Do Action;
    int Argument;
    RECT Place;
    std::wstring Text;
    std::wstring Detail;
    LPCWSTR Icon;
    bool On;
};

struct Label
{
    RECT Place;
    std::wstring Text;
    TextStyle Style;
    int Tone;
    UINT Format;
};

struct Target
{
    std::wstring Name;
    std::vector<std::wstring> Paths;
    LPCWSTR Icon;
    int Group;
    bool On;
};

enum
{
    ToneText,
    ToneSecondary,
    ToneGood,
    ToneBad
};

struct Work
{
    std::vector<std::wstring> Paths;
    SCAN_PROGRESS Progress = {};
    SCAN_RESULT Result = {};
    HANDLE Cancel = NULL;
    HANDLE Thread = NULL;
    bool Update = false;
    bool Full = false;
    bool Succeeded = false;
    volatile LONG Loading = TRUE;
};

static std::wstring
Text(UINT id, ...)
{
    WCHAR format[512], text[1024];
    va_list arguments;

    if (!LoadStringW(GetModuleHandleW(NULL), id, format, ARRAYSIZE(format)))
        return std::wstring();
    va_start(arguments, id);
    StringCchVPrintfW(text, ARRAYSIZE(text), format, arguments);
    va_end(arguments);
    return text;
}

static std::wstring
Day(PCWSTR name)
{
    ULARGE_INTEGER value;
    FILETIME local;
    SYSTEMTIME system;
    WCHAR day[64], hour[32];

    value.QuadPart = GuardReadTime(name);
    const FILETIME time = { value.LowPart, value.HighPart };
    if (!value.QuadPart || !FileTimeToLocalFileTime(&time, &local) || !FileTimeToSystemTime(&local, &system) ||
        !GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &system, NULL, day, ARRAYSIZE(day)))
        return Text(IDS_NEVER);
    if (!GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &system, NULL, hour, ARRAYSIZE(hour)))
        return day;
    return std::wstring(day) + L" " + hour;
}

/* The log keeps times that sort; people read them in the way of their country */
static std::wstring
LogDay(PCWSTR text)
{
    SYSTEMTIME system = {};
    WCHAR day[64], hour[32];

    if (swscanf(text, L"%hu-%hu-%hu %hu:%hu", &system.wYear, &system.wMonth, &system.wDay, &system.wHour, &system.wMinute) != 5 ||
        !GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &system, NULL, day, ARRAYSIZE(day)) ||
        !GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &system, NULL, hour, ARRAYSIZE(hour)))
        return text;
    return std::wstring(day) + L" " + hour;
}

static bool
Known(REFKNOWNFOLDERID id, std::wstring &path)
{
    PWSTR text = NULL;
    const bool found = SUCCEEDED(SHGetKnownFolderPath(id, 0, NULL, &text)) && PathIsDirectoryW(text);

    if (found)
        path = text;
    CoTaskMemFree(text);
    return found;
}

static DWORD WINAPI
WorkThread(PVOID parameter)
{
    Work *work = (Work *)parameter;

    if (work->Update || !GuardHasSignatures())
    {
        work->Succeeded = GuardUpdate(work->Cancel) != FALSE;
        if (work->Succeeded && work->Update)
            GuardUpdateEngine();
        if (work->Update || !work->Succeeded)
            return 0;
    }
    std::vector<PCWSTR> paths;
    for (const std::wstring &path : work->Paths)
        paths.push_back(path.c_str());
    work->Succeeded = GuardScan(paths.data(), (ULONG)paths.size(), FALSE, work->Cancel, &work->Progress, &work->Result) != FALSE;
    return 0;
}

class GuardWindow : public FrameWindow
{
public:
    GuardWindow() : m_Page(Page::Home), m_Hot(-1), m_Pressed(-1), m_Focus(-1), m_Scroll(0), m_Height(0), m_Angle(0),
                    m_Finished(false), m_WasUpdate(false), m_Drag(-1)
    {
    }

    /* What the command line asks for: a path to scan, or the page to open */
    void Begin(PCWSTR argument)
    {
        if (!argument)
            return;
        if (!lstrcmpiW(argument, L"/quarantine"))
            Go(Page::Quarantine);
        else if (argument[0] != L'/')
            StartScan({ argument }, false);
    }

protected:
    int CaptionHeight() const override { return m_Theme.Scale(40); }

    void OnCreate() override
    {
        FindTargets();
        SetTimer(m_hwnd, TIMER_STATE, 2000, NULL);
    }

    void OnLayout(const RECT &client) override
    {
        m_Client = client;
        Build();
    }

    void OnPaint(Canvas &canvas, const RECT &client) override
    {
        const Palette &c = m_Theme.Colors();
        RECT caption = { 0, 0, client.right, CaptionHeight() }, title = { S(20), 0, client.right, CaptionHeight() };
        const RECT view = View();
        const Gdiplus::Rect clip(view.left, view.top, view.right - view.left, view.bottom - view.top);

        canvas.Fill(client, c.Window);
        canvas.Fill(caption, Glass(GlassTone::Clear));
        canvas.Text(Text(IDS_TITLE).c_str(), title, GlassFont(TextStyle::Caption),
                    Glass(IsActive() ? GlassTone::Text : GlassTone::TextSecondary), DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        for (size_t i = 0; i < m_Controls.size(); i++)
        {
            if (m_Controls[i].Style == Look::Nav)
                PaintControl(canvas, (int)i);
        }

        const int saved = SaveDC(canvas.Dc());
        IntersectClipRect(canvas.Dc(), view.left, view.top, view.right, view.bottom);
        canvas.Graphics().SetClip(clip);
        for (RECT card : m_Cards)
        {
            OffsetRect(&card, 0, -m_Scroll);
            canvas.FillRound(card, m_Theme.ScaleF(10.0f), c.Card);
            canvas.FrameRound(card, m_Theme.ScaleF(10.0f), c.CardBorder);
        }
        if (m_Shield.right > m_Shield.left)
            PaintShield(canvas);
        for (const Label &label : m_Labels)
        {
            RECT place = label.Place;

            OffsetRect(&place, 0, -m_Scroll);
            canvas.Text(label.Text.c_str(), place, m_Theme.Font(label.Style), Tone(label.Tone), label.Format | DT_NOPREFIX);
        }
        for (size_t i = 0; i < m_Controls.size(); i++)
        {
            if (m_Controls[i].Style != Look::Nav)
                PaintControl(canvas, (int)i);
        }
        if (m_Height > view.bottom - view.top)
        {
            const RECT bar = Bar();

            canvas.FillRound(bar, (float)(bar.right - bar.left) / 2.0f, c.ControlStrongStroke);
        }
        canvas.Graphics().Flush(Gdiplus::FlushIntentionSync);
        canvas.Graphics().ResetClip();
        RestoreDC(canvas.Dc(), saved);
#if SHELLFRAME_CUSTOM_CAPTION_BUTTONS
        PaintCaptionButtons(canvas, client, Glass(GlassTone::Clear));
#endif
    }

    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) override
    {
        const POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

        switch (msg)
        {
            case WM_GETMINMAXINFO:
                ((MINMAXINFO *)lParam)->ptMinTrackSize = { S(760), S(520) };
                return 0;

            case WM_TIMER:
                if (wParam == TIMER_WORK)
                    OnWork();
                else if (!m_Work && !m_Finished)
                    Refresh();
                return 0;

            case WM_MOUSEMOVE:
            {
                TRACKMOUSEEVENT track = { sizeof(track), TME_LEAVE, m_hwnd, 0 };

                if (m_Drag >= 0)
                {
                    const RECT view = View();

                    ScrollTo((int)((LONGLONG)(pt.y - m_Drag - view.top) * m_Height / (view.bottom - view.top)));
                    return 0;
                }
                SetHot(At(pt));
                TrackMouseEvent(&track);
                break;
            }

            case WM_MOUSELEAVE:
                SetHot(-1);
                break;

            case WM_MOUSEWHEEL:
                ScrollTo(m_Scroll - GET_WHEEL_DELTA_WPARAM(wParam) * S(60) / WHEEL_DELTA);
                return 0;

            case WM_LBUTTONDOWN:
            {
                RECT bar = Bar();

                InflateRect(&bar, S(5), 0);
                m_Focus = -1;
                SetCapture(m_hwnd);
                if (m_Height > View().bottom - View().top && PtInRect(&bar, pt))
                {
                    m_Drag = pt.y - bar.top;
                    return 0;
                }
                m_Pressed = At(pt);
                Invalidate();
                return 0;
            }

            case WM_LBUTTONUP:
            {
                const int pressed = m_Pressed;

                m_Pressed = -1;
                m_Drag = -1;
                ReleaseCapture();
                Invalidate();
                if (pressed >= 0 && pressed == At(pt))
                    Act(pressed);
                return 0;
            }

            case WM_SETCURSOR:
                if (LOWORD(lParam) == HTCLIENT)
                {
                    SetCursor(LoadCursorW(NULL, m_Hot >= 0 ? IDC_HAND : IDC_ARROW));
                    return TRUE;
                }
                break;

            case WM_KEYDOWN:
                OnKey((UINT)wParam);
                return 0;

            case WM_CLOSE:
                StopWork();
                break;

            case WM_DESTROY:
                StopWork();
                PostQuitMessage(0);
                break;
        }
        return FrameWindow::HandleMessage(msg, wParam, lParam);
    }

private:
    int S(int value) const { return m_Theme.Scale(value); }
    RECT View() const { return { S(212), CaptionHeight(), m_Client.right, m_Client.bottom }; }
    int Left() const { return S(212 + 16); }
    int Right() const { return m_Client.right - S(28); }

    RECT Bar() const
    {
        const RECT view = View();
        const int size = view.bottom - view.top, length = std::max((int)((LONGLONG)size * size / std::max(m_Height, 1)), S(32));
        const int top = view.top + (int)((LONGLONG)(size - length) * m_Scroll / std::max(m_Height - size, 1));

        return { m_Client.right - S(11), top, m_Client.right - S(5), top + length };
    }

    void ScrollTo(int position)
    {
        const RECT view = View();
        const int scroll = std::max(0, std::min(position, m_Height - (int)(view.bottom - view.top)));

        if (scroll == m_Scroll)
            return;
        m_Scroll = scroll;
        Invalidate();
    }

    COLORREF Tone(int tone) const
    {
        const Palette &c = m_Theme.Colors();
        const bool dark = m_Theme.IsDark();

        return tone == ToneSecondary ? c.TextSecondary : tone == ToneGood ? (dark ? RGB(94, 214, 150) : RGB(16, 124, 65))
               : tone == ToneBad ? (dark ? RGB(255, 138, 128) : RGB(190, 40, 36)) : c.Text;
    }

    int At(POINT pt) const
    {
        const RECT view = View();
        const bool inside = PtInRect(&view, pt) != FALSE;

        for (size_t i = 0; i < m_Controls.size(); i++)
        {
            RECT place = m_Controls[i].Place;

            if (m_Controls[i].Style != Look::Nav)
            {
                if (!inside)
                    continue;
                OffsetRect(&place, 0, -m_Scroll);
            }
            if (PtInRect(&place, pt))
                return (int)i;
        }
        return -1;
    }

    void SetHot(int hot)
    {
        if (hot == m_Hot)
            return;
        m_Hot = hot;
        Invalidate();
    }

    void Refresh()
    {
        Build();
        Invalidate();
    }

    /* What was found and still waits for an answer stays on the page of the scan */
    bool IsUndecided() const
    {
        for (ULONG i = 0; !m_WasUpdate && i < std::min(m_Result.Found, (ULONG)MAX_FOUND); i++)
        {
            if (!m_Result.Items[i].Moved && !GuardIsExcluded(m_Result.Items[i].Path))
                return true;
        }
        return false;
    }

    void Go(Page page)
    {
        m_Page = page;
        m_Scroll = 0;
        m_Hot = m_Focus = -1;
        if (m_Finished && page != Page::Scan && !IsUndecided())
            m_Finished = false;
        Refresh();
    }

    /* Layout: each page adds from the top down and moves m_Top */

    int Measure(const std::wstring &text, TextStyle style, int width) const
    {
        HDC dc = GetDC(m_hwnd);
        HGDIOBJ old = SelectObject(dc, m_Theme.Font(style));
        RECT place = { 0, 0, width, 0 };

        DrawTextW(dc, text.c_str(), -1, &place, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(dc, old);
        ReleaseDC(m_hwnd, dc);
        return place.bottom;
    }

    int Width(const std::wstring &text, TextStyle style) const
    {
        HDC dc = GetDC(m_hwnd);
        HGDIOBJ old = SelectObject(dc, m_Theme.Font(style));
        SIZE size = {};

        GetTextExtentPoint32W(dc, text.c_str(), (int)text.size(), &size);
        SelectObject(dc, old);
        ReleaseDC(m_hwnd, dc);
        return size.cx;
    }

    void Line(const std::wstring &text, TextStyle style, int tone, int left, int top, int right, int height,
              UINT format = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS)
    {
        m_Labels.push_back({ { left, top, right, top + height }, text, style, tone, format });
    }

    void Heading(UINT id)
    {
        Line(Text(id), TextStyle::Title, ToneText, Left(), m_Top, Right(), S(40));
        m_Top += S(48);
    }

    void Section(UINT id)
    {
        m_Top += S(12);
        Line(Text(id), TextStyle::BodyStrong, ToneText, Left(), m_Top, Right(), S(26));
        m_Top += S(32);
    }

    void Paragraph(const std::wstring &text, int tone = ToneSecondary)
    {
        const int height = Measure(text, TextStyle::Body, Right() - Left());

        Line(text, TextStyle::Body, tone, Left(), m_Top, Right(), height, DT_WORDBREAK);
        m_Top += height + S(12);
    }

    int ButtonWidth(const std::wstring &text, LPCWSTR icon) const
    {
        return Width(text, TextStyle::Body) + S(icon ? 32 + 26 : 32);
    }

    /* Returns the right edge, for the next one in the row */
    int Button(UINT id, Do action, int left, int top, Look style = Look::Button, LPCWSTR icon = NULL, int argument = 0)
    {
        const std::wstring text = Text(id);
        const int right = left + ButtonWidth(text, icon);

        m_Controls.push_back({ style, action, argument, { left, top, right, top + S(34) }, text, L"", icon, false });
        return right;
    }

    int ButtonFromRight(UINT id, Do action, int right, int top, Look style = Look::Button, int argument = 0)
    {
        const int left = right - ButtonWidth(Text(id), NULL);

        Button(id, action, left, top, style, NULL, argument);
        return left;
    }

    void SwitchRow(UINT title, UINT detail, PCWSTR option, int index)
    {
        const std::wstring text = Text(detail);
        const int width = Right() - Left() - S(16 + 16 + 60);
        const int height = Measure(text, TextStyle::Caption, width);
        const RECT card = { Left(), m_Top, Right(), m_Top + S(44) + height };

        m_Cards.push_back(card);
        m_Controls.push_back({ Look::Switch, Do::Switch, index, card, Text(title), text, NULL, GuardOption(option) != 0 });
        m_Top = card.bottom + S(8);
    }

    void ChoiceRow(UINT title, PCWSTR option, int index, const UINT *names, int count)
    {
        const RECT card = { Left(), m_Top, Right(), m_Top + S(84) };
        const int chosen = (int)GuardOption(option);
        int left = card.left + S(16);

        m_Cards.push_back(card);
        Line(Text(title), TextStyle::Body, ToneText, left, card.top + S(8), card.right - S(16), S(26));
        for (int i = 0; i < count; i++)
        {
            const std::wstring text = Text(names[i]);
            const int right = left + Width(text, TextStyle::Body) + S(28);

            m_Controls.push_back({ Look::Segment, Do::Choose, index * 16 + i, { left, card.top + S(40), right, card.top + S(72) },
                                   text, L"", NULL, i == chosen });
            left = right + S(6);
        }
        m_Top = card.bottom + S(8);
    }

    void Build()
    {
        static const struct
        {
            UINT Title;
            LPCWSTR Icon;
        } pages[] = { { IDS_NAV_HOME, L"home_20_regular" }, { IDS_NAV_SCAN, L"search_20_regular" },
                      { IDS_NAV_QUARANTINE, L"lock_closed_20_regular" }, { IDS_NAV_HISTORY, L"history_20_regular" },
                      { IDS_NAV_OPTIONS, L"settings_20_regular" } };

        if (!m_hwnd)
            return;
        m_Controls.clear();
        m_Labels.clear();
        m_Cards.clear();
        SetRectEmpty(&m_Shield);
        for (int i = 0; i < (int)Page::Count; i++)
        {
            const int top = CaptionHeight() + S(8) + i * S(42);

            m_Controls.push_back({ Look::Nav, Do::Go, i, { S(8), top, S(204), top + S(38) }, Text(pages[i].Title), L"",
                                   pages[i].Icon, i == (int)m_Page });
        }
        m_Top = CaptionHeight() + S(12);
        if (m_Work && (m_Page == Page::Home || m_Page == Page::Scan))
            BuildWork();
        else if (m_Finished && m_Page == Page::Scan)
            BuildResult();
        else if (m_Page == Page::Home)
            BuildHome();
        else if (m_Page == Page::Scan)
            BuildScan();
        else if (m_Page == Page::Quarantine)
            BuildQuarantine();
        else if (m_Page == Page::History)
            BuildHistory();
        else
            BuildOptions();
        m_Height = m_Top + S(16) - CaptionHeight();
        const RECT view = View();
        m_Scroll = std::max(0, std::min(m_Scroll, m_Height - (int)(view.bottom - view.top)));
        if (m_Hot >= (int)m_Controls.size())
            m_Hot = -1;
        if (m_Focus >= (int)m_Controls.size())
            m_Focus = -1;
    }

    void Tile(UINT title, UINT detail, LPCWSTR icon, Do action, int column, int columns, int top)
    {
        const int gap = S(12), width = (Right() - Left() - gap * (columns - 1)) / columns, left = Left() + column * (width + gap);

        m_Controls.push_back({ Look::Tile, action, 0, { left, top, left + width, top + S(112) }, Text(title), Text(detail), icon,
                               false });
    }

    void Fact(UINT name, const std::wstring &value, int column, int columns, int top)
    {
        const int width = (Right() - Left() - S(32)) / columns, left = Left() + S(16) + column * width;

        Line(Text(name), TextStyle::Caption, ToneSecondary, left, top + S(12), left + width - S(12), S(20));
        Line(value, TextStyle::Body, ToneText, left, top + S(32), left + width - S(12), S(24));
    }

    void BuildHome()
    {
        const bool enabled = GuardEnabled() != FALSE, ready = GuardHasSignatures() != FALSE;
        const RECT card = { Left(), m_Top, Right(), m_Top + S(168) };
        const int left = card.left + S(168);
        WCHAR version[64];

        m_State = !enabled ? 2 : ready ? 0 : 1;
        m_Cards.push_back(card);
        m_Shield = { card.left + S(24), card.top + S(20), card.left + S(24 + 128), card.top + S(20 + 128) };
        Line(Text(!enabled ? IDS_DISABLED : ready ? IDS_PROTECTED : IDS_PREPARING), TextStyle::Subtitle, ToneText, left,
             card.top + S(20), card.right - S(16), S(34));
        Line(Text(!enabled ? IDS_HOME_OFF : ready ? IDS_HOME_ON : IDS_HOME_PREPARING), TextStyle::Body, ToneSecondary, left,
             card.top + S(56), card.right - S(20), S(48), DT_WORDBREAK | DT_END_ELLIPSIS);
        if (enabled)
            Button(IDS_TURN_OFF, Do::Turn, Button(IDS_QUICK, Do::ScanQuick, left, card.top + S(114), Look::Primary) + S(8),
                   card.top + S(114));
        else
            Button(IDS_TURN_ON, Do::Turn, left, card.top + S(114), Look::Primary);
        m_Top = card.bottom + S(12);

        const RECT facts = { Left(), m_Top, Right(), m_Top + S(68) };
        m_Cards.push_back(facts);
        GuardEngineVersion(version, ARRAYSIZE(version));
        Fact(IDS_FACT_SIGNATURES, Day(VALUE_LAST_UPDATE), 0, 3, facts.top);
        Fact(IDS_FACT_SCAN, Day(VALUE_LAST_SCAN), 1, 3, facts.top);
        Fact(IDS_FACT_ENGINE, version, 2, 3, facts.top);
        m_Top = facts.bottom + S(12);

        Tile(IDS_TILE_CHOOSE, IDS_TILE_CHOOSE_TEXT, L"folder_open_20_regular", Do::Go, 0, 3, m_Top);
        m_Controls.back().Argument = (int)Page::Scan;
        Tile(IDS_UPDATE, IDS_TILE_UPDATE_TEXT, L"arrow_sync_20_regular", Do::Update, 1, 3, m_Top);
        Tile(IDS_NAV_QUARANTINE, IDS_TILE_QUARANTINE_TEXT, L"lock_closed_20_regular", Do::Go, 2, 3, m_Top);
        m_Controls.back().Argument = (int)Page::Quarantine;
        m_Top += S(112 + 12);

        Section(IDS_WATCHING);
        SwitchRow(IDS_OPT_DOWNLOADS, IDS_OPT_DOWNLOADS_TEXT, OPTION_DOWNLOADS, 0);
        SwitchRow(IDS_OPT_OPEN, IDS_OPT_OPEN_TEXT, OPTION_BEFORE_OPEN, 3);
    }

    void BuildScan()
    {
        static const UINT groups[] = { IDS_GROUP_FOLDERS, IDS_GROUP_DRIVES, IDS_GROUP_PROGRAMS, IDS_GROUP_ADDED };
        const int gap = S(8), columns = Right() - Left() > S(560) ? 3 : 2;
        const int width = (Right() - Left() - gap * (columns - 1)) / columns;
        size_t chosen = 0;

        Heading(IDS_NAV_SCAN);
        Tile(IDS_QUICK, IDS_QUICK_TEXT, L"flash_16_regular", Do::ScanQuick, 0, 3, m_Top);
        Tile(IDS_SCAN_FILES, IDS_SCAN_FILES_TEXT, L"person_20_regular", Do::ScanFiles, 1, 3, m_Top);
        Tile(IDS_SCAN_ALL, IDS_SCAN_ALL_TEXT, L"desktop_20_regular", Do::ScanComputer, 2, 3, m_Top);
        m_Top += S(112 + 12);

        Section(IDS_CHOOSE);
        m_Top -= S(6);
        Paragraph(Text(IDS_CHOOSE_TEXT));
        for (const Target &target : m_Targets)
            chosen += target.On;
        int left = Button(IDS_ADD_FOLDER, Do::AddFolder, Left(), m_Top, Look::Button, L"folder_add_16_regular") + S(8);
        left = Button(IDS_ADD_FILES, Do::AddFiles, left, m_Top, Look::Button, L"document_add_16_regular") + S(8);
        if (chosen)
            Button(IDS_SCAN_CHOSEN, Do::ScanChosen, left, m_Top, Look::Primary);
        m_Top += S(34 + 8);
        for (int group : { 3, 0, 1, 2 })
        {
            int column = 0;
            bool any = false;

            for (size_t i = 0; i < m_Targets.size(); i++)
            {
                const Target &target = m_Targets[i];

                if (target.Group != group)
                    continue;
                if (!any)
                {
                    m_Top += S(6);
                    Line(Text(groups[group]), TextStyle::Caption, ToneSecondary, Left(), m_Top, Right(), S(22));
                    m_Top += S(26);
                }
                any = true;
                if (column == columns)
                {
                    column = 0;
                    m_Top += S(44 + 8);
                }
                const int x = Left() + column++ * (width + gap);
                m_Controls.push_back({ Look::Tick, Do::Tick, (int)i, { x, m_Top, x + width, m_Top + S(44) }, target.Name, L"",
                                       target.Icon, target.On });
            }
            if (any)
                m_Top += S(44 + 8);
        }
    }

    void BuildWork()
    {
        const RECT card = { Left(), m_Top, Right(), m_Top + S(330) };
        const ULONGLONG seconds = (GetTickCount64() - m_Started) / 1000;
        std::wstring current;
        ULONG files, found;

        AcquireSRWLockShared(&m_Work->Progress.Lock);
        files = m_Work->Progress.Files;
        found = m_Work->Progress.Found;
        current = m_Work->Progress.Current;
        ReleaseSRWLockShared(&m_Work->Progress.Lock);

        m_State = found ? 2 : 1;
        m_Cards.push_back(card);
        const int middle = (card.left + card.right) / 2;
        m_Shield = { middle - S(64), card.top + S(28), middle + S(64), card.top + S(28 + 128) };
        Line(Text(m_Work->Update || !GuardHasSignatures() ? IDS_UPDATING : files ? IDS_SCANNING : IDS_LOADING), TextStyle::Subtitle,
             ToneText, card.left + S(16), card.top + S(176), card.right - S(16), S(32), DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        if (!m_Work->Update)
        {
            WCHAR time[32];

            StringCchPrintfW(time, ARRAYSIZE(time), L"%02llu:%02llu", seconds / 60, seconds % 60);
            Line(Text(IDS_PROGRESS, files, found, time), TextStyle::Body, found ? ToneBad : ToneSecondary, card.left + S(16),
                 card.top + S(212), card.right - S(16), S(24), DT_SINGLELINE | DT_VCENTER | DT_CENTER);
            Line(current, TextStyle::Caption, ToneSecondary, card.left + S(40), card.top + S(238), card.right - S(40), S(22),
                 DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_PATH_ELLIPSIS);
        }
        const int width = ButtonWidth(Text(IDS_STOP), NULL);
        Button(IDS_STOP, Do::Stop, middle - width / 2, card.top + S(276));
        m_Top = card.bottom + S(12);
    }

    void BuildResult()
    {
        const RECT card = { Left(), m_Top, Right(), m_Top + S(168) };
        const ULONG found = m_Result.Found;
        const int left = card.left + S(168);
        UINT heading, detail;

        if (m_WasUpdate)
        {
            heading = m_Succeeded ? IDS_UPDATED : IDS_UPDATE_FAILED;
            detail = m_Succeeded ? IDS_UPDATED_TEXT : IDS_FAILED_TEXT;
        }
        else
        {
            heading = found ? IDS_FOUND : m_Succeeded ? IDS_CLEAN : m_Stopped ? IDS_STOPPED : IDS_FAILED;
            detail = found ? IDS_FOUND_HINT : m_Succeeded || m_Stopped ? IDS_CLEAN_TEXT : IDS_FAILED_TEXT;
        }
        m_State = found || !m_Succeeded ? (m_Stopped && !found ? 1 : 2) : 0;
        m_Cards.push_back(card);
        m_Shield = { card.left + S(24), card.top + S(20), card.left + S(24 + 128), card.top + S(20 + 128) };
        Line(Text(heading, found), TextStyle::Subtitle, ToneText, left, card.top + S(20), card.right - S(16), S(34));
        Line(Text(detail, m_Files), TextStyle::Body, ToneSecondary, left, card.top + S(56), card.right - S(20), S(48),
             DT_WORDBREAK | DT_END_ELLIPSIS);
        Button(IDS_DONE, Do::Done, left, card.top + S(114), Look::Primary);
        m_Top = card.bottom + S(12);

        for (ULONG i = 0; i < std::min(found, (ULONG)MAX_FOUND); i++)
        {
            const FOUND_ITEM &item = m_Result.Items[i];
            const RECT row = { Left(), m_Top, Right(), m_Top + S(76) };
            const bool kept = !item.Moved && GuardIsExcluded(item.Path), open = !item.Moved && !kept;
            int right = row.right - S(16);

            m_Cards.push_back(row);
            if (open)
            {
                right = ButtonFromRight(IDS_KEEP, Do::Keep, right, row.top + S(21), Look::Button, (int)i) - S(8);
                right = ButtonFromRight(IDS_ISOLATE, Do::Isolate, right, row.top + S(21), Look::Primary, (int)i) - S(8);
            }
            Line(PathFindFileNameW(item.Path), TextStyle::BodyStrong, ToneText, row.left + S(16), row.top + S(8), right, S(22));
            Line(ThreatName(item.Threat) + L"  -  " + Text(item.Moved ? IDS_STATE_ISOLATED : kept ? IDS_STATE_KEPT
                                                              : GuardIsDoubtful(item.Threat) ? IDS_STATE_DOUBTFUL : IDS_STATE_OPEN),
                 TextStyle::Caption, item.Moved ? ToneGood : ToneBad, row.left + S(16), row.top + S(30), right, S(18));
            Line(item.Path, TextStyle::Caption, ToneSecondary, row.left + S(16), row.top + S(49), right, S(18),
                 DT_SINGLELINE | DT_VCENTER | DT_PATH_ELLIPSIS);
            m_Top = row.bottom + S(8);
        }
    }

    /* The names of the engine stay as they are, so that they can be searched for. Ours is not in its list */
    static std::wstring ThreatName(LPCWSTR threat)
    {
        return wcscmp(threat, THREAT_DISGUISED) ? std::wstring(threat) : Text(IDS_THREAT_DISGUISED);
    }

    void ReadEvents()
    {
        m_Events.resize(MAX_EVENTS);
        m_Events.resize(GuardEvents(m_Events.data(), MAX_EVENTS));
    }

    void Nothing(UINT id)
    {
        const RECT card = { Left(), m_Top, Right(), m_Top + S(72) };

        m_Cards.push_back(card);
        Line(Text(id), TextStyle::Body, ToneSecondary, card.left + S(16), card.top, card.right - S(16), S(72));
        m_Top = card.bottom + S(8);
    }

    void BuildQuarantine()
    {
        bool any = false;

        ReadEvents();
        Heading(IDS_NAV_QUARANTINE);
        Paragraph(Text(IDS_QUARANTINE_TEXT));
        for (size_t i = 0; i < m_Events.size(); i++)
        {
            const GUARD_EVENT &event = m_Events[i];
            const RECT row = { Left(), m_Top, Right(), m_Top + S(76) };

            if (!event.Kept[0] || !PathFileExistsW(event.Kept))
                continue;
            any = true;
            m_Cards.push_back(row);
            int right = ButtonFromRight(IDS_FORGET, Do::Forget, row.right - S(16), row.top + S(21), Look::Button, (int)i) - S(8);
            right = ButtonFromRight(IDS_RESTORE, Do::Restore, right, row.top + S(21), Look::Button, (int)i) - S(12);
            Line(PathFindFileNameW(event.Path), TextStyle::BodyStrong, ToneText, row.left + S(16), row.top + S(8), right, S(22));
            Line(ThreatName(event.Threat) + L"  -  " + LogDay(event.Time), TextStyle::Caption, ToneBad, row.left + S(16),
                 row.top + S(30), right, S(18));
            Line(event.Path, TextStyle::Caption, ToneSecondary, row.left + S(16), row.top + S(49), right, S(18),
                 DT_SINGLELINE | DT_VCENTER | DT_PATH_ELLIPSIS);
            m_Top = row.bottom + S(8);
        }
        if (!any)
            Nothing(IDS_QUARANTINE_EMPTY);
        else
        {
            ButtonFromRight(IDS_FORGET_ALL, Do::ForgetAll, Right(), m_Top + S(4));
            m_Top += S(34 + 8);
        }
    }

    void BuildHistory()
    {
        ReadEvents();
        Heading(IDS_NAV_HISTORY);
        for (const GUARD_EVENT &event : m_Events)
        {
            const RECT row = { Left(), m_Top, Right(), m_Top + S(56) };
            const bool scan = !wcscmp(event.Threat, L"-");
            const ULONG found = scan ? wcstoul(event.Kept, NULL, 10) : 1;

            m_Cards.push_back(row);
            Line(LogDay(event.Time), TextStyle::Caption, ToneSecondary, row.left + S(16), row.top, row.left + S(150), S(56));
            if (scan)
            {
                Line(Text(IDS_HISTORY_SCAN, event.Path), TextStyle::Body, ToneText, row.left + S(158), row.top + S(6), row.right - S(16),
                     S(24));
                Line(found ? Text(IDS_FOUND, found) : Text(IDS_CLEAN), TextStyle::Caption, found ? ToneBad : ToneGood,
                     row.left + S(158), row.top + S(30), row.right - S(16), S(18));
            }
            else
            {
                Line(PathFindFileNameW(event.Path), TextStyle::Body, ToneText, row.left + S(158), row.top + S(6), row.right - S(16),
                     S(24));
                Line(ThreatName(event.Threat), TextStyle::Caption, ToneBad, row.left + S(158), row.top + S(30), row.right - S(16), S(18));
            }
            m_Top = row.bottom + S(6);
        }
        if (m_Events.empty())
            Nothing(IDS_HISTORY_EMPTY);
    }

    void BuildOptions()
    {
        static const UINT schedules[] = { IDS_NEVER_SCHEDULED, IDS_DAILY, IDS_WEEKLY, IDS_MONTHLY };
        static const UINT areas[] = { IDS_QUICK, IDS_AREA_FILES, IDS_SCAN_ALL };
        static const UINT actions[] = { IDS_ACTION_ISOLATE, IDS_ACTION_ASK };
        PWSTR list = GuardExclusions();

        Heading(IDS_NAV_OPTIONS);
        Section(IDS_WATCHING);
        SwitchRow(IDS_OPT_DOWNLOADS, IDS_OPT_DOWNLOADS_TEXT, OPTION_DOWNLOADS, 0);
        SwitchRow(IDS_OPT_DESKTOP, IDS_OPT_DESKTOP_TEXT, OPTION_DESKTOP, 1);
        SwitchRow(IDS_OPT_REMOVABLE, IDS_OPT_REMOVABLE_TEXT, OPTION_REMOVABLE, 2);
        SwitchRow(IDS_OPT_OPEN, IDS_OPT_OPEN_TEXT, OPTION_BEFORE_OPEN, 3);
        SwitchRow(IDS_OPT_UNWANTED, IDS_OPT_UNWANTED_TEXT, OPTION_UNWANTED, 4);
        ChoiceRow(IDS_OPT_ACTION, OPTION_ASK, 2, actions, ARRAYSIZE(actions));

        Section(IDS_SCHEDULED);
        ChoiceRow(IDS_OPT_WHEN, OPTION_SCHEDULE, 0, schedules, ARRAYSIZE(schedules));
        if (GuardOption(OPTION_SCHEDULE) != ScheduleNever)
            ChoiceRow(IDS_OPT_WHAT, OPTION_SCHEDULED, 1, areas, ARRAYSIZE(areas));

        Section(IDS_EXCLUSIONS);
        Paragraph(Text(IDS_EXCLUSIONS_TEXT));
        m_Exclusions.clear();
        for (PCWSTR path = list; path && *path; path += wcslen(path) + 1)
        {
            const RECT row = { Left(), m_Top, Right(), m_Top + S(48) };

            m_Cards.push_back(row);
            const int right = ButtonFromRight(IDS_INCLUDE, Do::Include, row.right - S(12), row.top + S(7), Look::Button,
                                              (int)m_Exclusions.size());
            Line(path, TextStyle::Body, ToneText, row.left + S(16), row.top, right - S(12), S(48),
                 DT_SINGLELINE | DT_VCENTER | DT_PATH_ELLIPSIS);
            m_Exclusions.push_back(path);
            m_Top = row.bottom + S(6);
        }
        if (list)
            HeapFree(GetProcessHeap(), 0, list);
        Button(IDS_ADD_FILES, Do::ExcludeFile, Button(IDS_ADD_FOLDER, Do::ExcludeFolder, Left(), m_Top, Look::Button,
                                                      L"folder_add_16_regular") + S(8), m_Top, Look::Button, L"document_add_16_regular");
        m_Top += S(34 + 8);
    }

    /* Painting */

    void PaintControl(Canvas &canvas, int index)
    {
        const Palette &c = m_Theme.Colors();
        const Control &control = m_Controls[index];
        const bool hot = m_Hot == index, down = hot && m_Pressed == index;
        RECT place = control.Place;

        if (control.Style != Look::Nav)
            OffsetRect(&place, 0, -m_Scroll);
        const float radius = m_Theme.ScaleF(control.Style == Look::Tile || control.Style == Look::Switch ? 10.0f : 7.0f);
        RECT text = place;

        switch (control.Style)
        {
            case Look::Nav:
                if (control.On || hot)
                    canvas.FillRound(place, radius, control.On ? c.Selected : c.SubtleHover);
                PaintIcon(canvas, control.Icon, place.left + S(12), (place.top + place.bottom) / 2, 20, control.On ? c.Accent : c.Text);
                text.left += S(44);
                canvas.Text(control.Text.c_str(), text, m_Theme.Font(control.On ? TextStyle::BodyStrong : TextStyle::Body), c.Text,
                            DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
                break;

            case Look::Primary:
            case Look::Button:
            case Look::Quiet:
            case Look::Segment:
            {
                const bool accent = control.Style == Look::Primary || control.On;

                canvas.FillRound(place, radius, accent ? Mix(c.Accent, m_Theme.IsDark() ? RGB(255, 255, 255) : RGB(0, 0, 0),
                                                             down ? 24 : hot ? 12 : 0)
                                                       : down ? c.SubtlePressed : hot ? c.CardHover : c.ControlFill);
                if (!accent)
                    canvas.FrameRound(place, radius, c.ControlStroke);
                if (control.Icon)
                {
                    PaintIcon(canvas, control.Icon, place.left + S(14), (place.top + place.bottom) / 2, 16, accent ? c.AccentText : c.Text);
                    text.left += S(14 + 16 + 8);
                    text.right -= S(14);
                }
                canvas.Text(control.Text.c_str(), text, m_Theme.Font(TextStyle::Body), accent ? c.AccentText : c.Text,
                            DT_SINGLELINE | DT_VCENTER | (control.Icon ? DT_LEFT : DT_CENTER));
                break;
            }

            case Look::Tile:
            {
                canvas.FillRound(place, radius, down ? c.SubtlePressed : hot ? c.CardHover : c.Card);
                canvas.FrameRound(place, radius, c.CardBorder);
                PaintIcon(canvas, control.Icon, place.left + S(16), place.top + S(26), 20, c.Accent);
                text = { place.left + S(16), place.top + S(42), place.right - S(12), place.top + S(64) };
                canvas.Text(control.Text.c_str(), text, m_Theme.Font(TextStyle::BodyStrong), c.Text,
                            DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
                text = { place.left + S(16), place.top + S(66), place.right - S(12), place.bottom - S(8) };
                canvas.Text(control.Detail.c_str(), text, m_Theme.Font(TextStyle::Caption), c.TextSecondary,
                            DT_WORDBREAK | DT_END_ELLIPSIS);
                break;
            }

            case Look::Tick:
            {
                RECT box = { place.left + S(12), place.top + S(13), place.left + S(12 + 18), place.top + S(13 + 18) };

                canvas.FillRound(place, radius, down ? c.SubtlePressed : hot ? c.CardHover : c.Card);
                canvas.FrameRound(place, radius, control.On ? c.Accent : c.CardBorder);
                canvas.FillRound(box, m_Theme.ScaleF(4.0f), control.On ? c.Accent : c.ControlFill);
                if (control.On)
                    PaintIcon(canvas, L"checkmark_16_regular", box.left + S(2), (box.top + box.bottom) / 2, 14, c.AccentText);
                else
                    canvas.FrameRound(box, m_Theme.ScaleF(4.0f), c.ControlStrongStroke);
                PaintIcon(canvas, control.Icon, box.right + S(10), (place.top + place.bottom) / 2, 16, c.TextSecondary);
                text.left = box.right + S(34);
                text.right -= S(8);
                canvas.Text(control.Text.c_str(), text, m_Theme.Font(TextStyle::Body), c.Text,
                            DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
                break;
            }

            case Look::Switch:
            {
                const int middle = (place.top + place.bottom) / 2;
                RECT track = { place.right - S(16 + 40), middle - S(10), place.right - S(16), middle + S(10) };
                const int knob = S(hot ? 14 : 12), center = control.On ? track.right - S(10) : track.left + S(10);
                const RECT circle = { center - knob / 2, middle - knob / 2, center - knob / 2 + knob, middle - knob / 2 + knob };

                text = { place.left + S(16), place.top + S(10), track.left - S(16), place.top + S(32) };
                canvas.Text(control.Text.c_str(), text, m_Theme.Font(TextStyle::Body), c.Text,
                            DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
                text = { place.left + S(16), place.top + S(33), track.left - S(16), place.bottom - S(6) };
                canvas.Text(control.Detail.c_str(), text, m_Theme.Font(TextStyle::Caption), c.TextSecondary, DT_WORDBREAK);
                canvas.FillRound(track, m_Theme.ScaleF(10.0f), control.On ? c.Accent : c.ControlFill);
                if (!control.On)
                    canvas.FrameRound(track, m_Theme.ScaleF(10.0f), c.ControlStrongStroke);
                canvas.FillEllipse(circle, control.On ? c.AccentText : c.TextSecondary);
                break;
            }
        }
        if (m_Focus == index)
        {
            InflateRect(&place, S(2), S(2));
            canvas.FrameRound(place, radius + m_Theme.ScaleF(2.0f), c.Text, m_Theme.ScaleF(2.0f));
        }
    }

    static COLORREF Mix(COLORREF a, COLORREF b, int percent)
    {
        return RGB((GetRValue(a) * (100 - percent) + GetRValue(b) * percent) / 100,
                   (GetGValue(a) * (100 - percent) + GetGValue(b) * percent) / 100,
                   (GetBValue(a) * (100 - percent) + GetBValue(b) * percent) / 100);
    }

    void PaintIcon(Canvas &canvas, LPCWSTR name, int left, int middle, int size, COLORREF color)
    {
        const RECT place = { left, middle - S(size) / 2, left + S(size), middle - S(size) / 2 + S(size) };

        canvas.Icon(name, place, color);
    }

    /* The shield of the icon, in the color of the state; a turning ring while the engine works */
    void PaintShield(Canvas &canvas)
    {
        static const Gdiplus::Color colors[][2] =
        {
            { Gdiplus::Color(255, 56, 214, 160), Gdiplus::Color(255, 20, 120, 230) },
            { Gdiplus::Color(255, 84, 170, 255), Gdiplus::Color(255, 40, 92, 220) },
            { Gdiplus::Color(255, 255, 170, 90), Gdiplus::Color(255, 214, 60, 62) },
        };
        Gdiplus::Graphics &graphics = canvas.Graphics();
        const float size = (float)(m_Shield.right - m_Shield.left), x = (float)m_Shield.left, y = (float)(m_Shield.top - m_Scroll);
        const Gdiplus::RectF area(x, y, size, size);
        const float k = size / 128.0f;
        auto at = [&](float px, float py) { return Gdiplus::PointF(x + px * k, y + py * k); };
        Gdiplus::GraphicsPath shield(Gdiplus::FillModeAlternate), half(Gdiplus::FillModeAlternate);

        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        if (m_Work)
        {
            Gdiplus::Pen track(Gdiplus::Color(48, 128, 150, 180), 5.0f * k), arc(colors[m_State][0], 5.0f * k);
            const Gdiplus::RectF ring(x + 3 * k, y + 3 * k, size - 6 * k, size - 6 * k);

            arc.SetStartCap(Gdiplus::LineCapRound);
            arc.SetEndCap(Gdiplus::LineCapRound);
            graphics.DrawEllipse(&track, ring);
            graphics.DrawArc(&arc, ring, (float)m_Angle, 90.0f);
        }
        const float inset = m_Work ? 0.62f : 1.0f;
        auto in = [&](float px, float py) { return at(64 + (px - 64) * inset, 64 + (py - 64) * inset); };
        shield.AddBezier(in(64, 6), in(80, 18), in(98, 23), in(116, 24));
        shield.AddLine(in(116, 24), in(116, 62));
        shield.AddBezier(in(116, 62), in(116, 92), in(92, 112), in(64, 123));
        shield.AddBezier(in(64, 123), in(36, 112), in(12, 92), in(12, 62));
        shield.AddLine(in(12, 62), in(12, 24));
        shield.AddBezier(in(12, 24), in(30, 23), in(48, 18), in(64, 6));
        shield.CloseFigure();
        half.AddBezier(in(64, 6), in(80, 18), in(98, 23), in(116, 24));
        half.AddLine(in(116, 24), in(116, 62));
        half.AddBezier(in(116, 62), in(116, 92), in(92, 112), in(64, 123));
        half.CloseFigure();
        Gdiplus::LinearGradientBrush fill(area, colors[m_State][0], colors[m_State][1], 60.0f);
        Gdiplus::SolidBrush shade(Gdiplus::Color(38, 0, 0, 0));
        graphics.FillPath(&fill, &shield);
        graphics.FillPath(&shade, &half);

        Gdiplus::Pen mark(Gdiplus::Color(255, 255, 255, 255), 11.0f * k * inset);
        mark.SetStartCap(Gdiplus::LineCapRound);
        mark.SetEndCap(Gdiplus::LineCapRound);
        mark.SetLineJoin(Gdiplus::LineJoinRound);
        auto line = [&](Gdiplus::PointF a, Gdiplus::PointF b) { graphics.DrawLine(&mark, a.X, a.Y, b.X, b.Y); };
        if (m_State == 0)
        {
            const Gdiplus::PointF points[] = { in(41, 64), in(58, 81), in(89, 47) };

            graphics.DrawLines(&mark, points, 3);
        }
        else if (m_State == 1)
        {
            graphics.DrawEllipse(&mark, Gdiplus::RectF(in(42, 40).X, in(42, 40).Y, 32 * k * inset, 32 * k * inset));
            line(in(72, 70), in(86, 84));
        }
        else
        {
            line(in(64, 40), in(64, 68));
            line(in(64, 87), in(64, 87.5f));
        }
        graphics.Flush(Gdiplus::FlushIntentionSync);
    }

    /* What can be ticked: the folders of the user, the drives and the programs that are installed */
    void AddTarget(const std::wstring &name, const std::wstring &path, LPCWSTR icon, int group, bool on)
    {
        for (Target &target : m_Targets)
        {
            if (!lstrcmpiW(target.Paths[0].c_str(), path.c_str()))
            {
                target.On = target.On || on;
                return;
            }
        }
        m_Targets.push_back({ name, { path }, icon, group, on });
    }

    void AddPrograms(HKEY root, REGSAM view)
    {
        HKEY key;
        WCHAR name[256];

        if (RegOpenKeyExW(root, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, KEY_READ | view, &key) != ERROR_SUCCESS)
            return;
        for (DWORD i = 0, length = ARRAYSIZE(name); RegEnumKeyExW(key, i, name, &length, NULL, NULL, NULL, NULL) == ERROR_SUCCESS;
             i++, length = ARRAYSIZE(name))
        {
            WCHAR title[256], folder[MAX_PATH] = L"";
            DWORD hidden = 0, size = sizeof(hidden);

            RegGetValueW(key, name, L"SystemComponent", RRF_RT_REG_DWORD, NULL, &hidden, &size);
            size = sizeof(title);
            if (hidden || RegGetValueW(key, name, L"DisplayName", RRF_RT_REG_SZ, NULL, title, &size) != ERROR_SUCCESS)
                continue;
            size = sizeof(folder);
            RegGetValueW(key, name, L"InstallLocation", RRF_RT_REG_SZ, NULL, folder, &size);
            PathUnquoteSpacesW(folder);
            if (!folder[0])
            {
                size = sizeof(folder);
                if (RegGetValueW(key, name, L"DisplayIcon", RRF_RT_REG_SZ, NULL, folder, &size) != ERROR_SUCCESS)
                    continue;
                PathParseIconLocationW(folder);
                PathUnquoteSpacesW(folder);
                if (!_wcsicmp(PathFindExtensionW(folder), L".ico"))
                    continue;
                PathRemoveFileSpecW(folder);
            }
            if (PathIsDirectoryW(folder) && !PathIsRootW(folder))
                AddTarget(title, folder, L"apps_16_regular", 2, false);
        }
        RegCloseKey(key);
    }

    void FindTargets()
    {
        static const struct
        {
            const KNOWNFOLDERID *Id;
            LPCWSTR Icon;
        } folders[] = { { &FOLDERID_Desktop, L"desktop_16_regular" }, { &FOLDERID_Downloads, L"arrow_download_16_regular" },
                        { &FOLDERID_Documents, L"document_16_regular" }, { &FOLDERID_Pictures, L"image_16_regular" },
                        { &FOLDERID_Music, L"folder_open_16_regular" }, { &FOLDERID_Videos, L"folder_open_16_regular" } };

        for (const auto &folder : folders)
        {
            std::wstring path;
            SHFILEINFOW info = {};

            if (!Known(*folder.Id, path))
                continue;
            SHGetFileInfoW(path.c_str(), 0, &info, sizeof(info), SHGFI_DISPLAYNAME);
            AddTarget(info.szDisplayName[0] ? info.szDisplayName : PathFindFileNameW(path.c_str()), path, folder.Icon, 0, false);
        }
        for (WCHAR drive = L'A'; drive <= L'Z'; drive++)
        {
            const WCHAR root[] = { drive, L':', L'\\', UNICODE_NULL };
            const UINT type = GetDriveTypeW(root);
            SHFILEINFOW info = {};

            if ((type != DRIVE_FIXED && type != DRIVE_REMOVABLE) || GetFileAttributesW(root) == INVALID_FILE_ATTRIBUTES)
                continue;
            SHGetFileInfoW(root, 0, &info, sizeof(info), SHGFI_DISPLAYNAME);
            AddTarget(info.szDisplayName[0] ? info.szDisplayName : root, root, L"hard_drive_16_regular", 1, false);
        }
        AddPrograms(HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY);
        AddPrograms(HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY);
        AddPrograms(HKEY_CURRENT_USER, 0);
    }

    std::vector<std::wstring> PickFolder()
    {
        std::vector<std::wstring> paths;
        const std::wstring title = Text(IDS_CHOOSE_FOLDER);
        WCHAR path[MAX_PATH];
        BROWSEINFOW browse = { m_hwnd, NULL, NULL, title.c_str(), BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE };
        PIDLIST_ABSOLUTE folder = SHBrowseForFolderW(&browse);

        if (folder && SHGetPathFromIDListW(folder, path))
            paths.push_back(path);
        CoTaskMemFree(folder);
        return paths;
    }

    std::vector<std::wstring> PickFiles()
    {
        std::vector<std::wstring> paths;
        std::vector<WCHAR> buffer(32768);
        OPENFILENAMEW open = { sizeof(open) };

        open.hwndOwner = m_hwnd;
        open.lpstrFile = buffer.data();
        open.nMaxFile = (DWORD)buffer.size();
        open.Flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR |
                     OFN_NODEREFERENCELINKS;
        if (!GetOpenFileNameW(&open))
            return paths;
        /* One file comes as its path; several come as the folder and then each name */
        const std::wstring first = buffer.data();
        PCWSTR next = buffer.data() + first.size() + 1;
        if (!*next)
            paths.push_back(first);
        for (; *next; next += wcslen(next) + 1)
            paths.push_back(first + (first.back() == L'\\' ? L"" : L"\\") + next);
        return paths;
    }

    /* Work */

    void Start(std::unique_ptr<Work> work)
    {
        if (m_Work)
            return;
        InitializeSRWLock(&work->Progress.Lock);
        work->Cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
        m_Work = std::move(work);
        m_Started = GetTickCount64();
        m_Finished = m_Stopped = false;
        m_Work->Thread = CreateThread(NULL, 0, WorkThread, m_Work.get(), 0, NULL);
        SetTimer(m_hwnd, TIMER_WORK, 50, NULL);
        m_Page = Page::Scan;
        m_Scroll = 0;
        Refresh();
    }

    void StartScan(const std::vector<std::wstring> &paths, bool full)
    {
        std::unique_ptr<Work> work(new Work);

        if (paths.empty())
            return;
        work->Paths = paths;
        work->Full = full;
        Start(std::move(work));
    }

    void StartArea(GUARD_AREA area)
    {
        static WCHAR paths[MAX_AREA_PATHS][MAX_PATH];
        const ULONG count = GuardArea(area, paths);
        std::vector<std::wstring> list;

        for (ULONG i = 0; i < count; i++)
            list.push_back(paths[i]);
        StartScan(list, area != AreaQuick);
    }

    void OnWork()
    {
        if (!m_Work)
            return;
        m_Angle = (m_Angle + 9) % 360;
        if (WaitForSingleObject(m_Work->Thread, 0) != WAIT_OBJECT_0)
        {
            Refresh();
            return;
        }
        KillTimer(m_hwnd, TIMER_WORK);
        m_Result = m_Work->Result;
        m_Succeeded = m_Work->Succeeded && !m_Stopped;
        m_WasUpdate = m_Work->Update;
        m_Files = m_Work->Result.Scanned ? m_Work->Result.Scanned : m_Work->Progress.Files;
        if (!m_WasUpdate && (m_Succeeded || m_Result.Found))
        {
            WCHAR found[16];

            StringCchPrintfW(found, ARRAYSIZE(found), L"%lu", m_Result.Found);
            GuardRecord(L"-", m_Work->Paths.size() == 1 ? m_Work->Paths[0].c_str() : Text(IDS_SEVERAL, (ULONG)m_Work->Paths.size()).c_str(),
                        found);
        }
        if (m_Succeeded && m_Work->Full)
            GuardWriteTime(VALUE_LAST_SCAN, GuardNow());
        CloseWork();
        m_Finished = true;
        m_Page = Page::Scan;
        m_Scroll = 0;
        if (m_Result.Found)
            MessageBeep(MB_ICONWARNING);
        Refresh();
    }

    void CloseWork()
    {
        CloseHandle(m_Work->Thread);
        CloseHandle(m_Work->Cancel);
        m_Work.reset();
    }

    void StopWork()
    {
        if (!m_Work)
            return;
        KillTimer(m_hwnd, TIMER_WORK);
        SetEvent(m_Work->Cancel);
        WaitForSingleObject(m_Work->Thread, INFINITE);
        CloseWork();
    }

    void OnKey(UINT key)
    {
        const int count = (int)m_Controls.size();
        const RECT view = View();
        const int page = view.bottom - view.top - S(60);

        if (key == VK_TAB || key == VK_DOWN || key == VK_UP)
        {
            const bool back = key == VK_UP || (key == VK_TAB && GetKeyState(VK_SHIFT) < 0);

            m_Focus = m_Focus < 0 ? (back ? count - 1 : 0) : (m_Focus + (back ? count - 1 : 1)) % count;
            const Control &control = m_Controls[m_Focus];
            if (control.Style != Look::Nav)
            {
                if (control.Place.top - m_Scroll < view.top + S(8))
                    m_Scroll = std::max(0, (int)(control.Place.top - view.top) - S(40));
                else if (control.Place.bottom - m_Scroll > view.bottom - S(8))
                    m_Scroll = std::min((int)(control.Place.bottom - view.bottom) + S(40), m_Height - (int)(view.bottom - view.top));
            }
            Invalidate();
        }
        else if ((key == VK_RETURN || key == VK_SPACE) && m_Focus >= 0)
            Act(m_Focus);
        else if (key == VK_NEXT || key == VK_PRIOR)
            ScrollTo(m_Scroll + (key == VK_NEXT ? page : -page));
        else if (key == VK_HOME || key == VK_END)
            ScrollTo(key == VK_HOME ? 0 : m_Height);
        else if (key == VK_ESCAPE)
        {
            if (m_Work)
                Stop();
            else
                PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
        }
    }

    void Stop()
    {
        m_Stopped = true;
        SetEvent(m_Work->Cancel);
    }

    void Act(int index)
    {
        static const PCWSTR switches[] = { OPTION_DOWNLOADS, OPTION_DESKTOP, OPTION_REMOVABLE, OPTION_BEFORE_OPEN, OPTION_UNWANTED };
        static const PCWSTR choices[] = { OPTION_SCHEDULE, OPTION_SCHEDULED, OPTION_ASK };
        const Control control = m_Controls[index];
        std::vector<std::wstring> paths;

        switch (control.Action)
        {
            case Do::Go:
                Go((Page)control.Argument);
                return;

            case Do::Turn:
                if (GuardEnabled() && ShowQuestion(m_hwnd, TD_WARNING_ICON, Text(IDS_OFF_ASK).c_str(), Text(IDS_OFF_ASK_TEXT).c_str(),
                                                   IDS_TURN_OFF, IDS_CANCEL, IDNO) != IDYES)
                    return;
                GuardEnable(!GuardEnabled());
                break;

            case Do::Update:
            {
                std::unique_ptr<Work> work(new Work);

                work->Update = true;
                Start(std::move(work));
                return;
            }

            case Do::ScanQuick:
                StartArea(AreaQuick);
                return;

            case Do::ScanFiles:
                StartArea(AreaFiles);
                return;

            case Do::ScanComputer:
                StartArea(AreaComputer);
                return;

            case Do::ScanChosen:
                for (const Target &target : m_Targets)
                {
                    if (target.On)
                        paths.insert(paths.end(), target.Paths.begin(), target.Paths.end());
                }
                StartScan(paths, false);
                return;

            case Do::Stop:
                if (m_Work)
                    Stop();
                return;

            case Do::Done:
                Go(Page::Home);
                return;

            case Do::AddFolder:
            case Do::AddFiles:
                paths = control.Action == Do::AddFolder ? PickFolder() : PickFiles();
                for (const std::wstring &path : paths)
                    AddTarget(PathIsRootW(path.c_str()) ? path : PathFindFileNameW(path.c_str()), path,
                              control.Action == Do::AddFolder ? L"folder_open_16_regular" : L"document_16_regular", 3, true);
                break;

            case Do::Tick:
                m_Targets[control.Argument].On = !m_Targets[control.Argument].On;
                break;

            case Do::Restore:
            {
                const GUARD_EVENT event = m_Events[control.Argument];

                if (ShowQuestion(m_hwnd, TD_WARNING_ICON, Text(IDS_RESTORE_ASK).c_str(),
                                 Text(IDS_RESTORE_ASK_TEXT, event.Path, ThreatName(event.Threat).c_str()).c_str(), IDS_RESTORE, IDS_CANCEL, IDNO) != IDYES)
                    return;
                GuardRestore(&event);
                break;
            }

            case Do::Forget:
            {
                const GUARD_EVENT event = m_Events[control.Argument];

                if (ShowQuestion(m_hwnd, TD_WARNING_ICON, Text(IDS_FORGET_ASK).c_str(), event.Path, IDS_FORGET, IDS_CANCEL, IDNO) != IDYES)
                    return;
                GuardForget(&event);
                break;
            }

            case Do::ForgetAll:
                if (ShowQuestion(m_hwnd, TD_WARNING_ICON, Text(IDS_FORGET_ALL_ASK).c_str(), NULL, IDS_FORGET_ALL, IDS_CANCEL, IDNO) != IDYES)
                    return;
                for (const GUARD_EVENT &event : m_Events)
                {
                    if (event.Kept[0] && wcscmp(event.Threat, L"-") && PathFileExistsW(event.Kept))
                        GuardForget(&event);
                }
                break;

            case Do::Isolate:
            {
                FOUND_ITEM &item = m_Result.Items[control.Argument];

                item.Moved = GuardIsolate(item.Path, item.Threat);
                m_Result.Moved += item.Moved;
                break;
            }

            case Do::Keep:
                GuardExclude(m_Result.Items[control.Argument].Path, TRUE);
                break;

            case Do::Switch:
                GuardSetOption(switches[control.Argument], !GuardOption(switches[control.Argument]));
                break;

            case Do::Choose:
                GuardSetOption(choices[control.Argument / 16], control.Argument % 16);
                break;

            case Do::ExcludeFolder:
            case Do::ExcludeFile:
                paths = control.Action == Do::ExcludeFolder ? PickFolder() : PickFiles();
                for (const std::wstring &path : paths)
                    GuardExclude(path.c_str(), TRUE);
                break;

            case Do::Include:
                GuardExclude(m_Exclusions[control.Argument].c_str(), FALSE);
                break;

            default:
                return;
        }
        Refresh();
    }

    Page m_Page;
    std::vector<Control> m_Controls;
    std::vector<Label> m_Labels;
    std::vector<RECT> m_Cards;
    std::vector<Target> m_Targets;
    std::vector<GUARD_EVENT> m_Events;
    std::vector<std::wstring> m_Exclusions;
    std::unique_ptr<Work> m_Work;
    SCAN_RESULT m_Result = {};
    RECT m_Client = {};
    RECT m_Shield = {};
    ULONGLONG m_Started = 0;
    ULONG m_Files = 0;
    int m_State = 0;
    int m_Hot;
    int m_Pressed;
    int m_Focus;
    int m_Scroll;
    int m_Height;
    int m_Top = 0;
    int m_Angle;
    bool m_Finished;
    bool m_WasUpdate;
    bool m_Succeeded = false;
    bool m_Stopped = false;
    int m_Drag;
};

/* The Dock floats over the work area, so the middle of the screen is a little higher */
static void
PlaceAboveDock(HWND window)
{
    MONITORINFO monitor = { sizeof(monitor) };
    RECT rc;

    if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &monitor) || !GetWindowRect(window, &rc))
        return;
    const int dock = MulDiv(96, (int)GetDpiForWindow(window), 96);
    const int x = (monitor.rcMonitor.left + monitor.rcMonitor.right - (rc.right - rc.left)) / 2;
    const int y = (monitor.rcMonitor.top + monitor.rcMonitor.bottom - dock - (rc.bottom - rc.top)) / 2;

    SetWindowPos(window, NULL, x, std::max(y, (int)monitor.rcMonitor.top), 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

INT
RunPanel(PCWSTR Argument)
{
    const HINSTANCE instance = GetModuleHandleW(NULL);
    GuardWindow *window;
    MSG message;

    if (!Startup())
        return 1;
    window = new GuardWindow;
    if (!window->Create(L"RVWGuardWindow", Text(IDS_TITLE).c_str(), LoadIconW(instance, MAKEINTRESOURCEW(IDI_GUARD)),
                        960, 610, SW_SHOWNORMAL))
        return 1;
    PlaceAboveDock(window->Window());
    SetForegroundWindow(window->Window());
    window->Begin(Argument);
    while (GetMessageW(&message, NULL, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    delete window;
    Shutdown();
    return 0;
}
