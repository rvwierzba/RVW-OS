/*
 * PROJECT:     RVW OS Welcome
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The first window of a new user: what protects the computer and where to go from here
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <tlhelp32.h>
#include <memory>
#include <string>
#include <vector>
#include <shellframe.h>

#include "resource.h"

using namespace ShellFrame;

/* rvwguard.exe writes these while it works */
#define GUARD_KEY       L"Software\\RVW OS\\Antivirus"
#define GUARD_MUTEX     L"Local\\RVW OS Antivirus"

#define TIMER_STATE     1

enum class Guard
{
    Starting,
    Preparing,
    Protected,
    Disabled
};

enum class Action
{
    Guard,
    Look,
    Apps,
    Account,
    Updates,
    Start
};

struct Item
{
    Action What;
    LPCWSTR Icon;
    UINT Title;
    UINT Detail;
    RECT Place;
};

static HINSTANCE Instance;

static std::wstring
Text(UINT id)
{
    LPCWSTR resource = NULL;
    const int length = LoadStringW(Instance, id, (LPWSTR)&resource, 0);

    return length > 0 ? std::wstring(resource, length) : std::wstring();
}

static std::wstring
Format(UINT id, const std::wstring &value)
{
    WCHAR text[256];

    StringCchPrintfW(text, ARRAYSIZE(text), Text(id).c_str(), value.c_str());
    return text;
}

static std::wstring
SystemFile(LPCWSTR name)
{
    WCHAR path[MAX_PATH];

    if (!GetSystemDirectoryW(path, ARRAYSIZE(path)) || !PathAppendW(path, name))
        return std::wstring();
    return path;
}

class WelcomeWindow : public FrameWindow
{
public:
    WelcomeWindow() : m_State(Guard::Starting), m_Hot(-1), m_Pressed(-1), m_Focus(-1), m_Dark(-1)
    {
        m_Items.push_back({ Action::Guard, NULL, IDS_OPEN_GUARD, 0, {} });
        m_Items.push_back({ Action::Look, L"paint_brush_20_regular", IDS_LOOK, IDS_LOOK_TEXT, {} });
        m_Items.push_back({ Action::Apps, L"apps_20_regular", IDS_APPS, IDS_APPS_TEXT, {} });
        if (PathFileExistsW(SystemFile(L"rvwaccount.exe").c_str()))
            m_Items.push_back({ Action::Account, L"person_20_regular", IDS_ACCOUNT, IDS_ACCOUNT_TEXT, {} });
        m_Items.push_back({ Action::Updates, L"arrow_sync_20_regular", IDS_UPDATES, IDS_UPDATES_TEXT, {} });
        m_Items.push_back({ Action::Start, NULL, IDS_START, 0, {} });
    }

protected:
    int CaptionHeight() const override { return m_Theme.Scale(40); }

    void OnCreate() override
    {
        HRSRC resource = FindResourceW(Instance, MAKEINTRESOURCEW(IDR_MARK), (LPCWSTR)RT_RCDATA);

        SetWindowLongPtrW(m_hwnd, GWL_STYLE, GetWindowLongPtrW(m_hwnd, GWL_STYLE) & ~(WS_THICKFRAME | WS_MAXIMIZEBOX));
        if (resource)
        {
            IStream *stream = SHCreateMemStream((const BYTE *)LockResource(LoadResource(Instance, resource)),
                                                SizeofResource(Instance, resource));
            if (stream)
            {
                m_Mark.reset(Gdiplus::Image::FromStream(stream));
                stream->Release();
            }
        }
        ReadState();
        SetTimer(m_hwnd, TIMER_STATE, 1000, NULL);
    }

    void OnLayout(const RECT &client) override
    {
        const int margin = S(28), gap = S(12);
        const int top = S(44 + 156 + 16);
        const size_t cards = m_Items.size() - 2;
        const int width = (client.right - 2 * margin - (int)(cards - 1) * gap) / (int)cards;

        SetRect(&m_Hero, margin, S(44), client.right - margin, S(44 + 156));
        SetRect(&m_Card, margin, top, client.right - margin, top + S(132));
        m_Items[0].Place = { m_Card.right - S(20 + 168), m_Card.top + S(48), m_Card.right - S(20), m_Card.top + S(48 + 36) };
        for (size_t i = 0; i < cards; i++)
        {
            const int left = margin + (int)i * (width + gap);

            SetRect(&m_Items[i + 1].Place, left, m_Card.bottom + S(16), left + width, m_Card.bottom + S(16 + 116));
        }
        m_Items.back().Place = { client.right - margin - S(168), m_Card.bottom + S(16 + 116 + 20), client.right - margin,
                                 m_Card.bottom + S(16 + 116 + 20 + 38) };
    }

    void OnPaint(Canvas &canvas, const RECT &client) override
    {
        const Palette &c = m_Theme.Colors();
        RECT caption = { 0, 0, client.right, CaptionHeight() }, title = { S(28), 0, client.right, CaptionHeight() };

        canvas.Fill(client, c.Window);
        canvas.Fill(caption, Glass(GlassTone::Clear));
        canvas.Text(Text(IDS_TITLE).c_str(), title, GlassFont(TextStyle::Caption),
                    Glass(IsActive() ? GlassTone::Text : GlassTone::TextSecondary), DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        PaintHero(canvas);
        PaintGuard(canvas);
        for (size_t i = 0; i < m_Items.size(); i++)
        {
            if (m_Items[i].Icon)
                PaintCard(canvas, (int)i);
            else
                PaintButton(canvas, (int)i);
        }
#if SHELLFRAME_CUSTOM_CAPTION_BUTTONS
        PaintCaptionButtons(canvas, client, Glass(GlassTone::Clear));
#endif
    }

    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) override
    {
        switch (msg)
        {
            case WM_TIMER:
                if (ReadState())
                    Invalidate();
                return 0;

            case WM_MOUSEMOVE:
            {
                TRACKMOUSEEVENT track = { sizeof(track), TME_LEAVE, m_hwnd, 0 };

                SetHot(ItemAt(lParam));
                TrackMouseEvent(&track);
                break;
            }

            case WM_MOUSELEAVE:
                SetHot(-1);
                break;

            case WM_LBUTTONDOWN:
                m_Pressed = ItemAt(lParam);
                m_Focus = -1;
                SetCapture(m_hwnd);
                Invalidate();
                return 0;

            case WM_LBUTTONUP:
            {
                const int pressed = m_Pressed;

                m_Pressed = -1;
                ReleaseCapture();
                Invalidate();
                if (pressed >= 0 && pressed == ItemAt(lParam))
                    Do(m_Items[pressed].What);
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
                if (wParam == VK_TAB || wParam == VK_RIGHT || wParam == VK_LEFT)
                {
                    const int count = (int)m_Items.size();
                    const bool back = wParam == VK_LEFT || (wParam == VK_TAB && GetKeyState(VK_SHIFT) < 0);

                    m_Focus = m_Focus < 0 ? (back ? count - 1 : 0) : (m_Focus + (back ? count - 1 : 1)) % count;
                    Invalidate();
                    return 0;
                }
                if (wParam == VK_RETURN || (wParam == VK_SPACE && m_Focus >= 0))
                {
                    Do(m_Focus >= 0 ? m_Items[m_Focus].What : Action::Start);
                    return 0;
                }
                if (wParam == VK_ESCAPE)
                    DestroyWindow(m_hwnd);
                return 0;

            case WM_DESTROY:
                KillTimer(m_hwnd, TIMER_STATE);
                PostQuitMessage(0);
                break;
        }
        return FrameWindow::HandleMessage(msg, wParam, lParam);
    }

private:
    int S(int value) const { return m_Theme.Scale(value); }

    int ItemAt(LPARAM position) const
    {
        const POINT pt = { GET_X_LPARAM(position), GET_Y_LPARAM(position) };

        for (size_t i = 0; i < m_Items.size(); i++)
        {
            if (PtInRect(&m_Items[i].Place, pt))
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

    void Open(const std::wstring &file, LPCWSTR parameters)
    {
        ShellExecuteW(m_hwnd, L"open", file.c_str(), parameters, NULL, SW_SHOWNORMAL);
    }

    void Do(Action action)
    {
        switch (action)
        {
            case Action::Guard:
                Open(SystemFile(L"rvwguard.exe"), NULL);
                break;
            case Action::Look:
                Open(L"ms-settings:personalization", NULL);
                break;
            case Action::Apps:
                Open(SystemFile(L"lntget.exe"), L"gui");
                break;
            case Action::Account:
                Open(SystemFile(L"rvwaccount.exe"), NULL);
                break;
            case Action::Updates:
                Open(L"ms-settings:windowsupdate", NULL);
                break;
            case Action::Start:
                DestroyWindow(m_hwnd);
                break;
        }
    }

    /* Returns true when something on the screen has to change */
    bool ReadState()
    {
        DWORD enabled = TRUE, ready = FALSE, size = sizeof(DWORD);
        ULONGLONG updated = 0;
        WCHAR engine[64] = L"", day[64] = L"";
        HANDLE mutex = OpenMutexW(SYNCHRONIZE, FALSE, GUARD_MUTEX);
        const bool running = mutex != NULL;
        Guard state;

        if (mutex)
            CloseHandle(mutex);
        RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, L"Enabled", RRF_RT_REG_DWORD, NULL, &enabled, &size);
        size = sizeof(ready);
        RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, L"Ready", RRF_RT_REG_DWORD, NULL, &ready, &size);
        size = sizeof(engine);
        RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, L"Running", RRF_RT_REG_SZ, NULL, engine, &size);
        size = sizeof(updated);
        RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, L"LastUpdate", RRF_RT_REG_QWORD, NULL, &updated, &size);
        if (updated)
        {
            const FILETIME time = { (DWORD)updated, (DWORD)(updated >> 32) };
            FILETIME local;
            SYSTEMTIME system;

            if (FileTimeToLocalFileTime(&time, &local) && FileTimeToSystemTime(&local, &system))
                GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &system, NULL, day, ARRAYSIZE(day));
        }
        state = !enabled ? Guard::Disabled : !running ? Guard::Starting : ready ? Guard::Protected : Guard::Preparing;
        if (state == m_State && m_Engine == engine && m_Updated == day)
            return false;
        m_State = state;
        m_Engine = engine;
        m_Updated = day;
        return true;
    }

    /* The picture of the theme in use, cut where its waves are */
    void PaintHero(Canvas &canvas)
    {
        const bool dark = m_Theme.IsDark();
        const Gdiplus::RectF place((float)m_Hero.left, (float)m_Hero.top, (float)(m_Hero.right - m_Hero.left),
                                   (float)(m_Hero.bottom - m_Hero.top));
        const float r = 2.0f * m_Theme.ScaleF(12.0f);
        Gdiplus::Graphics &graphics = canvas.Graphics();
        Gdiplus::GraphicsPath path(Gdiplus::FillModeAlternate);
        RECT name = { m_Hero.left + S(132), m_Hero.top + S(44), m_Hero.right - S(24), m_Hero.top + S(80) };
        RECT line = { name.left, name.bottom + S(4), name.right, name.bottom + S(28) };
        const COLORREF ink = dark ? RGB(255, 255, 255) : RGB(20, 28, 40);
        WCHAR user[128];

        if (m_Dark != (int)dark)
        {
            WCHAR file[MAX_PATH];

            m_Dark = dark;
            GetWindowsDirectoryW(file, ARRAYSIZE(file));
            PathAppendW(file, dark ? L"Web\\Wallpaper\\Dark.png" : L"Web\\Wallpaper\\Light.png");
            m_Waves.reset(Gdiplus::Image::FromFile(file));
        }
        path.AddArc(place.X, place.Y, r, r, 180, 90);
        path.AddArc(place.GetRight() - r, place.Y, r, r, 270, 90);
        path.AddArc(place.GetRight() - r, place.GetBottom() - r, r, r, 0, 90);
        path.AddArc(place.X, place.GetBottom() - r, r, r, 90, 90);
        path.CloseFigure();
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        if (m_Waves && m_Waves->GetLastStatus() == Gdiplus::Ok)
        {
            const float scale = place.Width / (float)m_Waves->GetWidth();
            const float height = (float)m_Waves->GetHeight() * scale;
            Gdiplus::TextureBrush brush(m_Waves.get(), Gdiplus::WrapModeClamp);
            Gdiplus::Matrix matrix(scale, 0, 0, scale, place.X, place.Y - height * 0.52f);

            brush.SetTransform(&matrix);
            graphics.FillPath(&brush, &path);
        }
        else
        {
            Gdiplus::SolidBrush brush(dark ? Gdiplus::Color(255, 18, 24, 38) : Gdiplus::Color(255, 226, 236, 246));

            graphics.FillPath(&brush, &path);
        }
        if (m_Mark && m_Mark->GetLastStatus() == Gdiplus::Ok)
        {
            const float side = m_Theme.ScaleF(84.0f);

            graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            graphics.DrawImage(m_Mark.get(), place.X + m_Theme.ScaleF(28.0f), place.Y + (place.Height - side) / 2, side, side);
        }
        graphics.Flush(Gdiplus::FlushIntentionSync);
        canvas.Text((GetAccountName(user, ARRAYSIZE(user)) ? Format(IDS_WELCOME_NAME, user) : Text(IDS_WELCOME)).c_str(), name,
                    m_Theme.Font(TextStyle::Title), ink, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        canvas.Text(Text(IDS_READY).c_str(), line, m_Theme.Font(TextStyle::Body), ink, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    }

    void PaintGuard(Canvas &canvas)
    {
        const Palette &c = m_Theme.Colors();
        const COLORREF tone = m_State == Guard::Protected ? RGB(38, 166, 91)
                              : m_State == Guard::Disabled ? RGB(214, 69, 65) : RGB(33, 125, 235);
        const UINT heading = m_State == Guard::Protected ? IDS_PROTECTED : m_State == Guard::Disabled ? IDS_DISABLED
                             : m_State == Guard::Preparing ? IDS_PREPARING : IDS_STARTING;
        RECT circle = { m_Card.left + S(20), m_Card.top + S(34), m_Card.left + S(20 + 64), m_Card.top + S(34 + 64) };
        RECT glyph = circle, row = { circle.right + S(20), m_Card.top + S(16), m_Items[0].Place.left - S(12), 0 };
        std::vector<std::wstring> lines;

        canvas.FillRound(m_Card, m_Theme.ScaleF(10.0f), c.Card);
        canvas.FrameRound(m_Card, m_Theme.ScaleF(10.0f), c.CardBorder);
        canvas.FillEllipse(circle, tone);
        InflateRect(&glyph, -S(14), -S(14));
        canvas.Icon(m_State == Guard::Protected ? L"shield_checkmark_20_regular" : L"shield_20_regular", glyph, RGB(255, 255, 255));
        row.bottom = row.top + S(28);
        canvas.Text(Text(heading).c_str(), row, m_Theme.Font(TextStyle::Subtitle), c.Text,
                    DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        lines.push_back(Text(heading + 1));
        if (m_State == Guard::Protected || m_State == Guard::Preparing)
        {
            if (!m_Engine.empty())
                lines.push_back(Format(IDS_ENGINE, m_Engine));
            if (m_State == Guard::Protected && !m_Updated.empty())
                lines.push_back(Format(IDS_UPDATED, m_Updated));
            if (m_State == Guard::Protected)
                lines.push_back(Text(IDS_WATCHING));
        }
        for (size_t i = 0; i < lines.size(); i++)
        {
            RECT label = { row.left, row.bottom + S(2) + (int)i * S(20), row.right, row.bottom + S(2) + (int)(i + 1) * S(20) };

            if (i)
            {
                RECT mark = { label.left, label.top + S(3), label.left + S(14), label.top + S(3 + 14) };

                canvas.Icon(L"checkmark_16_regular", mark, tone);
                label.left += S(20);
            }
            canvas.Text(lines[i].c_str(), label, m_Theme.Font(TextStyle::Body), c.TextSecondary,
                        DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        }
    }

    void PaintFocus(Canvas &canvas, int index, float radius)
    {
        RECT ring = m_Items[index].Place;

        if (m_Focus != index)
            return;
        InflateRect(&ring, S(3), S(3));
        canvas.FrameRound(ring, radius + m_Theme.ScaleF(3.0f), m_Theme.Colors().Accent, m_Theme.ScaleF(2.0f));
    }

    void PaintCard(Canvas &canvas, int index)
    {
        const Palette &c = m_Theme.Colors();
        const Item &item = m_Items[index];
        RECT icon = { item.Place.left + S(16), item.Place.top + S(16), item.Place.left + S(16 + 24), item.Place.top + S(16 + 24) };
        RECT title = { icon.left, icon.bottom + S(8), item.Place.right - S(10), icon.bottom + S(8 + 20) };
        RECT detail = { title.left, title.bottom, title.right, item.Place.bottom - S(8) };

        canvas.FillRound(item.Place, m_Theme.ScaleF(10.0f), m_Hot == index ? c.CardHover : c.Card);
        canvas.FrameRound(item.Place, m_Theme.ScaleF(10.0f), m_Hot == index ? c.Accent : c.CardBorder);
        canvas.Icon(item.Icon, icon, c.Accent);
        canvas.Text(Text(item.Title).c_str(), title, m_Theme.Font(TextStyle::BodyStrong), c.Text,
                    DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        canvas.Text(Text(item.Detail).c_str(), detail, m_Theme.Font(TextStyle::Caption), c.TextSecondary,
                    DT_WORDBREAK | DT_LEFT | DT_END_ELLIPSIS);
        PaintFocus(canvas, index, m_Theme.ScaleF(10.0f));
    }

    void PaintButton(Canvas &canvas, int index)
    {
        const Palette &c = m_Theme.Colors();
        const Item &item = m_Items[index];
        const bool main = item.What == Action::Start;
        const float radius = m_Theme.ScaleF(6.0f);

        canvas.FillRound(item.Place, radius, main ? c.Accent : m_Hot == index ? c.SubtleHover : c.ControlFill);
        if (!main)
            canvas.FrameRound(item.Place, radius, m_Hot == index ? c.Accent : c.ControlStrongStroke);
        canvas.Text(Text(item.Title).c_str(), item.Place, m_Theme.Font(TextStyle::BodyStrong), main ? c.AccentText : c.Text,
                    DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        PaintFocus(canvas, index, radius);
    }

    std::vector<Item> m_Items;
    std::unique_ptr<Gdiplus::Image> m_Mark;
    std::unique_ptr<Gdiplus::Image> m_Waves;
    std::wstring m_Engine;
    std::wstring m_Updated;
    Guard m_State;
    RECT m_Hero;
    RECT m_Card;
    int m_Hot;
    int m_Pressed;
    int m_Focus;
    int m_Dark;
};

static bool
IsRunning(LPCWSTR name)
{
    PROCESSENTRY32W entry = { sizeof(entry) };
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    bool found = false;

    if (snapshot == INVALID_HANDLE_VALUE)
        return false;
    for (BOOL more = Process32FirstW(snapshot, &entry); more && !found; more = Process32NextW(snapshot, &entry))
        found = !lstrcmpiW(entry.szExeFile, name);
    CloseHandle(snapshot);
    return found;
}

static void
ShowAtNextSignIn(bool show)
{
    static const WCHAR key[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce";
    const std::wstring command = SystemFile(L"rvwwelcome.exe") + L" /first";

    if (show)
        RegSetKeyValueW(HKEY_CURRENT_USER, key, L"RVW OS Welcome", REG_SZ, command.c_str(),
                        (DWORD)((command.size() + 1) * sizeof(WCHAR)));
    else
        RegDeleteKeyValueW(HKEY_CURRENT_USER, key, L"RVW OS Welcome");
}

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

    SetWindowPos(window, NULL, x, max(y, (int)monitor.rcMonitor.top), 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

int WINAPI
wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR commandLine, int)
{
    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_STANDARD_CLASSES };
    WCHAR windows[MAX_PATH];
    MSG msg;

    Instance = instance;
    if (wcsstr(commandLine, L"/first"))
    {
        /* The CD runs from memory and always has a new user */
        if (GetSystemWindowsDirectoryW(windows, ARRAYSIZE(windows)) && (windows[0] | 0x20) == L'x')
            return 0;
        /* The desktop, the first-use assistant and the sign-in chosen there come first. The assistant may restart the
         * computer, so the next sign-in starts this again until the window has been on the screen */
        ShowAtNextSignIn(true);
        Sleep(3000);
        for (int i = 0; i < 2 * 60 * 60 && (IsRunning(L"oobe.exe") || IsRunning(L"rvwaccount.exe")); i++)
            Sleep(1000);
    }
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    InitCommonControlsEx(&controls);
    if (!Startup())
        return 1;
    {
        WelcomeWindow window;

        if (!window.Create(L"RVWWelcomeWindow", Text(IDS_TITLE).c_str(), LoadIconW(instance, MAKEINTRESOURCEW(IDI_WELCOME)), 880,
                           590, SW_SHOWNORMAL))
            return 1;
        ShowAtNextSignIn(false);
        PlaceAboveDock(window.Window());
        SetForegroundWindow(window.Window());
        while (GetMessageW(&msg, NULL, 0, 0) > 0)
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    Shutdown();
    CoUninitialize();
    return 0;
}
