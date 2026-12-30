/*
 * PROJECT:     RVW OS Photos
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The window: one picture, its folder and the bar with the commands
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#define NOMINMAX
#include <algorithm>
#include <cmath>

namespace Gdiplus
{
using std::max;
using std::min;
}

#include <shellframe.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include "picture.h"
#include "resource.h"

using namespace ShellFrame;

#define PHOTOS_CLASS    L"RVWPhotos"
#define PHOTOS_KEY      L"Software\\RVW OS\\Photos"
#define TIMER_FRAME     1
#define TIMER_SLIDE     2
#define TIMER_BAR       3
#define SLIDE_TIME      5000
#define BAR_TIME        2500
#define SCALE_MAX       32.0

struct BUTTON
{
    UINT Command;
    PCWSTR Glyph;
    RECT Rect;
};

static HINSTANCE Instance;

static std::wstring
Text(UINT Id)
{
    WCHAR Buffer[256] = L"";

    LoadStringW(Instance, Id, Buffer, ARRAYSIZE(Buffer));
    return Buffer;
}

class PhotosWindow : public FrameWindow
{
public:
    void Open(const std::wstring &Path)
    {
        WCHAR Full[MAX_PATH];

        if (!GetFullPathNameW(Path.c_str(), ARRAYSIZE(Full), Full, NULL))
            return;
        ReadFolder(Full);
        Show(m_Index);
    }

    BOOL FullScreen() const { return m_FullScreen; }

protected:
    int S(int Value) const { return m_Theme.Scale(Value); }
    int CaptionHeight() const override { return m_FullScreen ? 0 : m_Theme.Scale(40); }
    int BarHeight() const { return S(56); }

    const PICTURE *Current() const { return m_Frames.Pictures.empty() ? NULL : &m_Frames.Pictures[m_Frame]; }

    RECT ViewRect() const
    {
        RECT Rect;

        GetClientRect(m_hwnd, &Rect);
        if (!m_FullScreen)
        {
            Rect.top = CaptionHeight();
            Rect.bottom = std::max<LONG>(Rect.top, Rect.bottom - BarHeight());
        }
        return Rect;
    }

    void OnCreate() override
    {
        DragAcceptFiles(m_hwnd, TRUE);
        m_Tips = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0,
                                 m_hwnd, NULL, Instance, NULL);
    }

    /* Folder ------------------------------------------------------------------------------------------------------ */

    void ReadFolder(const std::wstring &Path)
    {
        const SIZE_T Separator = Path.rfind(L'\\');
        WIN32_FIND_DATAW Data;
        HANDLE Find;

        m_Files.clear();
        m_Folder = Path.substr(0, Separator + 1);
        Find = FindFirstFileW((m_Folder + L"*").c_str(), &Data);
        if (Find != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(Data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN)) && IsPicture(Data.cFileName))
                    m_Files.push_back(Data.cFileName);
            } while (FindNextFileW(Find, &Data));
            FindClose(Find);
        }
        std::sort(m_Files.begin(), m_Files.end(), [](const std::wstring &First, const std::wstring &Second)
                  { return StrCmpLogicalW(First.c_str(), Second.c_str()) < 0; });

        const std::wstring Name = Path.substr(Separator + 1);
        m_Index = 0;
        while (m_Index < (int)m_Files.size() && lstrcmpiW(m_Files[m_Index].c_str(), Name.c_str()))
            m_Index++;
        if (m_Index == (int)m_Files.size())
            m_Files.push_back(Name);
    }

    std::wstring Path() const { return m_Files.empty() ? L"" : m_Folder + m_Files[m_Index]; }

    void ReadTime()
    {
        WIN32_FILE_ATTRIBUTE_DATA Data = {};

        GetFileAttributesExW(Path().c_str(), GetFileExInfoStandard, &Data);
        m_Time = Data.ftLastWriteTime;
    }

    void Show(int Index)
    {
        const HCURSOR Cursor = SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_WAIT));

        KillTimer(m_hwnd, TIMER_FRAME);
        m_Index = Index;
        m_Frame = m_Turns = 0;
        m_Fit = TRUE;
        if (m_Files.empty())
        {
            m_Frames = FRAMES();
            m_Failed = FALSE;
            SetWindowTextW(m_hwnd, Text(IDS_TITLE).c_str());
        }
        else
        {
            m_Failed = !ReadPicture(Path(), m_Frames);
            ReadTime();
            SetWindowTextW(m_hwnd, (m_Files[m_Index] + L" - " + Text(IDS_TITLE)).c_str());
            if (!m_Frames.Delays.empty())
                SetTimer(m_hwnd, TIMER_FRAME, m_Frames.Delays[0], NULL);
        }
        SetCursor(Cursor);
        Refresh();
    }

    void Step(int By)
    {
        const int Count = (int)m_Files.size();

        if (Count > 1)
            Show((m_Index + By + Count) % Count);
    }

    /* View -------------------------------------------------------------------------------------------------------- */

    double FitScale() const
    {
        const RECT View = ViewRect();
        const PICTURE *Picture = Current();
        const int Margin = m_FullScreen ? 0 : S(16);

        if (!Picture)
            return 1.0;
        return std::max(0.001, std::min({ 1.0, (double)(View.right - View.left - 2 * Margin) / Picture->Width,
                                          (double)(View.bottom - View.top - 2 * Margin) / Picture->Height }));
    }

    double Scale() const { return m_Fit ? FitScale() : m_Scale; }

    /* The picture stays on the screen: centered when it is smaller than the view, without gaps when it is larger */
    void KeepInside()
    {
        const RECT View = ViewRect();
        const PICTURE *Picture = Current();
        const double Zoom = Scale();

        if (!Picture)
            return;
        const double Width = View.right - View.left, Height = View.bottom - View.top;
        const double cx = Picture->Width * Zoom, cy = Picture->Height * Zoom;

        m_Left = cx <= Width ? floor((cx - Width) / 2) : std::clamp(m_Left, 0.0, cx - Width);
        m_Top = cy <= Height ? floor((cy - Height) / 2) : std::clamp(m_Top, 0.0, cy - Height);
    }

    void Zoom(double To, const POINT *Around)
    {
        const RECT View = ViewRect();
        const double From = Scale(), x = Around ? Around->x - View.left : (View.right - View.left) / 2.0,
                     y = Around ? Around->y - View.top : (View.bottom - View.top) / 2.0;

        if (!Current())
            return;
        KeepInside();
        To = std::clamp(To, std::min(FitScale(), 0.05), SCALE_MAX);
        /* Stops at the real size on the way */
        if ((From < 0.999 && To > 1.0) || (From > 1.001 && To < 1.0))
            To = 1.0;
        m_Left = (m_Left + x) * To / From - x;
        m_Top = (m_Top + y) * To / From - y;
        m_Scale = To;
        m_Fit = FALSE;
        Refresh();
    }

    void Refresh()
    {
        KeepInside();
        m_Dirty = TRUE;
        LayoutBar();
        Invalidate(NULL);
    }

    void OnLayout(const RECT &) override
    {
        KeepInside();
        m_Dirty = TRUE;
        LayoutBar();
    }

    void OnThemeChanged() override
    {
        Refresh();
    }

    bool Enabled(UINT Command) const
    {
        switch (Command)
        {
            case ID_OPEN:
                return true;
            case ID_PREVIOUS:
            case ID_NEXT:
            case ID_SLIDES:
                return m_Files.size() > 1;
            case ID_EDIT:
            case ID_DELETE:
            case ID_FOLDER:
                return !m_Files.empty();
            case ID_SAVE:
                return Current() && m_Turns;
            default:
                return Current() != NULL;
        }
    }

    void LayoutBar()
    {
        /* A zero leaves a gap */
        static const struct
        {
            UINT Command;
            PCWSTR Glyph;
        } Items[] =
        {
            { ID_OPEN, L"folder_open_20_regular" }, { 0, NULL },
            { ID_PREVIOUS, L"chevron_left_20_regular" }, { ID_NEXT, L"chevron_right_20_regular" }, { 0, NULL },
            { ID_ZOOM_OUT, L"zoom_out_20_regular" }, { ID_ZOOM_IN, L"zoom_in_20_regular" }, { ID_FIT, L"image_20_regular" },
            { 0, NULL }, { ID_ROTATE_LEFT, L"arrow_counterclockwise_16_regular" },
            { ID_ROTATE_RIGHT, L"arrow_clockwise_16_regular" }, { ID_SAVE, L"save_edit_20_regular" }, { 0, NULL },
            { ID_EDIT, L"edit_20_regular" }, { ID_COPY, L"copy_20_regular" }, { ID_DELETE, L"delete_20_regular" }, { 0, NULL },
            { ID_SLIDES, L"play_16_regular" }, { ID_FULL, L"full_screen_maximize_16_regular" },
        };
        const int Side = S(36), Gap = S(12);
        RECT Client;
        int Width = 0, Left;

        for (const auto &Item : Items)
        {
            if (Item.Command != ID_SAVE || m_Turns)
                Width += Item.Command ? Side + S(2) : Gap;
        }
        GetClientRect(m_hwnd, &Client);
        m_Buttons.clear();
        m_BarRect.left = std::max(0, (int)(Client.right - Width) / 2 - S(10));
        m_BarRect.right = m_BarRect.left + Width + S(20);
        m_BarRect.top = Client.bottom - BarHeight() + S(2) - (m_FullScreen ? S(12) : 0);
        m_BarRect.bottom = m_BarRect.top + S(48);
        Left = m_BarRect.left + S(10);
        for (const auto &Item : Items)
        {
            if (Item.Command == ID_SAVE && !m_Turns)
                continue;
            if (Item.Command)
            {
                BUTTON Button = { Item.Command, Item.Glyph };

                SetRect(&Button.Rect, Left, m_BarRect.top + S(6), Left + Side, m_BarRect.top + S(6) + Side);
                m_Buttons.push_back(Button);
            }
            Left += Item.Command ? Side + S(2) : Gap;
        }
        if (m_Hot >= (int)m_Buttons.size())
            m_Hot = -1;
        LayoutTips();
    }

    void LayoutTips()
    {
        TTTOOLINFOW Tool = { sizeof(Tool), TTF_SUBCLASS, m_hwnd };

        while (m_TipCount)
        {
            Tool.uId = m_TipCount--;
            SendMessageW(m_Tips, TTM_DELTOOLW, 0, (LPARAM)&Tool);
        }
        if (!BarShown())
            return;
        for (const BUTTON &Button : m_Buttons)
        {
            std::wstring Tip = Text(Button.Command == ID_FIT && m_Fit ? IDS_ACTUAL : Button.Command);

            Tool.uId = ++m_TipCount;
            Tool.rect = Button.Rect;
            Tool.lpszText = &Tip[0];
            SendMessageW(m_Tips, TTM_ADDTOOLW, 0, (LPARAM)&Tool);
        }
    }

    bool BarShown() const { return !m_FullScreen || m_BarVisible; }

    void Render(HDC Dc, const RECT &View)
    {
        const int Width = View.right - View.left, Height = View.bottom - View.top;
        const PICTURE *Picture = Current();
        const double Zoom = Scale();

        if (Width <= 0 || Height <= 0)
            return;
        /* Only the part with the picture goes through the drawing */
        const int x0 = std::max(0, (int)-m_Left), y0 = std::max(0, (int)-m_Top);
        const int x1 = std::min(Width, (int)ceil(Picture->Width * Zoom - m_Left));
        const int y1 = std::min(Height, (int)ceil(Picture->Height * Zoom - m_Top));

        if (x1 <= x0 || y1 <= y0)
            return;
        if (m_Dirty || !m_View)
        {
            BITMAPINFO Info = { { sizeof(BITMAPINFOHEADER), x1 - x0, y0 - y1, 1, 32, BI_RGB } };
            PVOID Bits;

            if (m_View)
                DeleteObject(m_View);
            m_View = CreateDIBSection(NULL, &Info, DIB_RGB_COLORS, &Bits, NULL, 0);
            if (!m_View)
                return;
            DrawView(*Picture, Zoom, m_Left + x0, m_Top + y0, (DWORD *)Bits, x1 - x0, y1 - y0);
            m_Dirty = FALSE;
        }

        HDC Source = CreateCompatibleDC(Dc);
        const HGDIOBJ Old = SelectObject(Source, m_View);
        const BLENDFUNCTION Blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };

        AlphaBlend(Dc, View.left + x0, View.top + y0, x1 - x0, y1 - y0, Source, 0, 0, x1 - x0, y1 - y0, Blend);
        SelectObject(Source, Old);
        DeleteDC(Source);
    }

    void OnPaint(Canvas &Surface, const RECT &Client) override
    {
        const Palette &c = m_Theme.Colors();
        const RECT View = ViewRect();

        Surface.Fill(Client, m_FullScreen ? RGB(0, 0, 0) : c.Window);
        Surface.Graphics().Flush(Gdiplus::FlushIntentionSync);
        if (Current())
        {
            Render(Surface.Dc(), View);
        }
        else
        {
            const int Side = S(64), x = (View.left + View.right - Side) / 2, y = (View.top + View.bottom) / 2 - Side;
            const RECT Glyph = { x, y, x + Side, y + Side };
            const RECT Line = { View.left, y + Side + S(12), View.right, y + Side + S(44) };

            Surface.Icon(L"image_20_regular", Glyph, c.TextTertiary);
            Surface.Text(Text(m_Failed ? IDS_UNREADABLE : IDS_EMPTY).c_str(), Line, m_Theme.Font(TextStyle::Body),
                         c.TextSecondary, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        }
        if (!m_FullScreen)
            PaintCaption(Surface, Client);
        if (BarShown())
            PaintBar(Surface, Client);
    }

    void PaintCaption(Canvas &Surface, const RECT &Client)
    {
        const Palette &c = m_Theme.Colors();
        RECT Caption = { 0, 0, Client.right, CaptionHeight() };
        RECT Title = { S(44), 0, Client.right - CaptionButtonsWidth() - S(8), CaptionHeight() };
        const RECT Glyph = { S(16), (CaptionHeight() - S(18)) / 2, S(34), (CaptionHeight() + S(18)) / 2 };

        Surface.Fill(Caption, c.Window);
        Surface.Icon(L"image_20_regular", Glyph, c.Accent);
        Surface.Text(m_Files.empty() ? Text(IDS_TITLE).c_str() : m_Files[m_Index].c_str(), Title,
                     m_Theme.Font(TextStyle::Body), IsActive() ? c.Text : c.TextTertiary,
                     DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    void PaintBar(Canvas &Surface, const RECT &Client)
    {
        const Palette &c = m_Theme.Colors();
        RECT Frame = m_BarRect;
        WCHAR Buffer[64];

        if (m_FullScreen)
        {
            Surface.FillRound(m_BarRect, m_Theme.ScaleF(12.0f), c.Window);
            Frame.right--;
            Frame.bottom--;
            Surface.FrameRound(Frame, m_Theme.ScaleF(12.0f), c.CardBorder);
        }
        for (int i = 0; i < (int)m_Buttons.size(); i++)
        {
            const BUTTON &Button = m_Buttons[i];
            const bool Usable = Enabled(Button.Command);
            const int Size = S(20);
            RECT Glyph = Button.Rect;

            if (Usable && i == m_Hot)
                Surface.FillRound(Button.Rect, m_Theme.ScaleF(8.0f), i == m_Pressed ? c.SubtlePressed : c.SubtleHover);
            Glyph.left += (Glyph.right - Glyph.left - Size) / 2;
            Glyph.top += (Glyph.bottom - Glyph.top - Size) / 2;
            Glyph.right = Glyph.left + Size;
            Glyph.bottom = Glyph.top + Size;
            Surface.Icon(Button.Glyph, Glyph, !Usable ? c.TextDisabled : Button.Command == ID_SAVE ? c.Accent : c.Glyph);
        }
        if (m_FullScreen || !Current())
            return;

        RECT Left = { S(16), m_BarRect.top, m_BarRect.left - S(8), m_BarRect.bottom };
        RECT Right = { m_BarRect.right + S(8), m_BarRect.top, Client.right - S(16), m_BarRect.bottom };

        StringCchPrintfW(Buffer, ARRAYSIZE(Buffer), Text(IDS_COUNTER).c_str(), m_Index + 1, (int)m_Files.size());
        if (Surface.MeasureText(Buffer, m_Theme.Font(TextStyle::Caption)).cx <= Left.right - Left.left)
            Surface.Text(Buffer, Left, m_Theme.Font(TextStyle::Caption), c.TextSecondary, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        StringCchPrintfW(Buffer, ARRAYSIZE(Buffer), L"%d \x00D7 %d    %d%%", Current()->Width, Current()->Height,
                         (int)(Scale() * 100 + 0.5));
        if (Surface.MeasureText(Buffer, m_Theme.Font(TextStyle::Caption)).cx <= Right.right - Right.left)
            Surface.Text(Buffer, Right, m_Theme.Font(TextStyle::Caption), c.TextSecondary, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    }

    /* Commands ---------------------------------------------------------------------------------------------------- */

    void Turn(bool Right)
    {
        for (PICTURE &Picture : m_Frames.Pictures)
            TurnPicture(Picture, Right);
        m_Turns = (m_Turns + (Right ? 1 : 3)) & 3;
        m_Fit = TRUE;
        Refresh();
    }

    void Save()
    {
        if (!SaveTurned(Path(), m_Turns))
        {
            MessageBoxW(m_hwnd, Text(IDS_NOT_SAVED).c_str(), Text(IDS_TITLE).c_str(), MB_ICONERROR);
            return;
        }
        SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW, Path().c_str(), NULL);
        Show(m_Index);
    }

    void Copy()
    {
        const std::wstring Name = Path();
        const SIZE_T Bytes = sizeof(DROPFILES) + (Name.size() + 2) * sizeof(WCHAR);
        HGLOBAL Dib = PictureToDib(*Current()), Files = GlobalAlloc(GHND, Bytes);

        if (Files)
        {
            DROPFILES *Drop = (DROPFILES *)GlobalLock(Files);

            Drop->pFiles = sizeof(*Drop);
            Drop->fWide = TRUE;
            CopyMemory(Drop + 1, Name.c_str(), Name.size() * sizeof(WCHAR));
            GlobalUnlock(Files);
        }
        if (OpenClipboard(m_hwnd))
        {
            EmptyClipboard();
            if (Dib && SetClipboardData(CF_DIB, Dib))
                Dib = NULL;
            if (Files && SetClipboardData(CF_HDROP, Files))
                Files = NULL;
            CloseClipboard();
        }
        if (Dib)
            GlobalFree(Dib);
        if (Files)
            GlobalFree(Files);
    }

    void Delete()
    {
        const std::wstring From = Path() + L'\0';
        SHFILEOPSTRUCTW Operation = { m_hwnd, FO_DELETE, From.c_str() };

        Operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING;
        if (SHFileOperationW(&Operation) || Operation.fAnyOperationsAborted)
            return;
        m_Files.erase(m_Files.begin() + m_Index);
        Show(m_Files.empty() ? 0 : m_Index % (int)m_Files.size());
    }

    void SetWallpaper()
    {
        IDesktopWallpaper *Wallpaper;

        if (FAILED(CoCreateInstance(CLSID_DesktopWallpaper, NULL, CLSCTX_ALL, IID_PPV_ARGS(&Wallpaper))))
            return;
        Wallpaper->SetWallpaper(NULL, Path().c_str());
        Wallpaper->Release();
    }

    void ShowInFolder()
    {
        PIDLIST_ABSOLUTE Item = ILCreateFromPathW(Path().c_str());

        if (!Item)
            return;
        SHOpenFolderAndSelectItems(Item, 0, NULL, 0);
        ILFree(Item);
    }

    void AskOpen()
    {
        WCHAR Name[MAX_PATH] = L"", Pictures[MAX_PATH] = L"";
        std::wstring Filter = Text(IDS_FILTER) + L'\0';
        OPENFILENAMEW File = { sizeof(File) };

        for (PCWSTR Type : { L"png", L"jpg", L"jpeg", L"jpe", L"jfif", L"bmp", L"dib", L"gif", L"tif", L"tiff", L"ico" })
            Filter += std::wstring(L"*.") + Type + L";";
        Filter.back() = L'\0';
        Filter += L'\0';
        SHGetFolderPathW(NULL, CSIDL_MYPICTURES, NULL, SHGFP_TYPE_CURRENT, Pictures);
        File.hwndOwner = m_hwnd;
        File.lpstrFilter = Filter.c_str();
        File.lpstrFile = Name;
        File.nMaxFile = ARRAYSIZE(Name);
        File.lpstrInitialDir = m_Folder.empty() ? Pictures : m_Folder.c_str();
        File.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
        if (GetOpenFileNameW(&File))
            Open(Name);
    }

    void SetFullScreen(BOOL Full)
    {
        if (Full == m_FullScreen)
            return;
        if (Full)
        {
            MONITORINFO Monitor = { sizeof(Monitor) };

            m_Placement.length = sizeof(m_Placement);
            GetWindowPlacement(m_hwnd, &m_Placement);
            m_Style = GetWindowLongW(m_hwnd, GWL_STYLE);
            m_FullScreen = TRUE;
            m_BarVisible = FALSE;
            GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &Monitor);
            SetWindowLongW(m_hwnd, GWL_STYLE, m_Style & ~(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX));
            SetWindowPos(m_hwnd, HWND_TOP, Monitor.rcMonitor.left, Monitor.rcMonitor.top,
                         Monitor.rcMonitor.right - Monitor.rcMonitor.left, Monitor.rcMonitor.bottom - Monitor.rcMonitor.top,
                         SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        }
        else
        {
            KillTimer(m_hwnd, TIMER_SLIDE);
            KillTimer(m_hwnd, TIMER_BAR);
            m_FullScreen = FALSE;
            SetWindowLongW(m_hwnd, GWL_STYLE, m_Style);
            SetWindowPlacement(m_hwnd, &m_Placement);
            SetWindowPos(m_hwnd, NULL, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
        }
        Refresh();
    }

    void Command(UINT Id)
    {
        if (!Enabled(Id))
            return;
        switch (Id)
        {
            case ID_OPEN: AskOpen(); break;
            case ID_PREVIOUS: Step(-1); break;
            case ID_NEXT: Step(1); break;
            case ID_ZOOM_OUT: Zoom(Scale() / 1.25, NULL); break;
            case ID_ZOOM_IN: Zoom(Scale() * 1.25, NULL); break;
            case ID_ROTATE_LEFT: Turn(false); break;
            case ID_ROTATE_RIGHT: Turn(true); break;
            case ID_SAVE: Save(); break;
            case ID_COPY: Copy(); break;
            case ID_WALLPAPER: SetWallpaper(); break;
            case ID_DELETE: Delete(); break;
            case ID_FULL: SetFullScreen(!m_FullScreen); break;
            case ID_FOLDER: ShowInFolder(); break;

            case ID_EDIT:
                ShellExecuteW(m_hwnd, NULL, L"mspaint.exe", (L"\"" + Path() + L"\"").c_str(), NULL, SW_SHOWNORMAL);
                break;

            case ID_FIT:
                if (m_Fit && FitScale() < 1.0)
                {
                    Zoom(1.0, NULL);
                    break;
                }
                m_Fit = TRUE;
                Refresh();
                break;

            case ID_SLIDES:
                SetFullScreen(TRUE);
                SetTimer(m_hwnd, TIMER_SLIDE, SLIDE_TIME, NULL);
                break;
        }
    }

    void ShowMenu(POINT Point)
    {
        static const struct
        {
            UINT Command;
            PCWSTR Glyph;
        } Items[] =
        {
            { ID_OPEN, L"folder_open_16_regular" }, { ID_EDIT, L"edit_16_regular" }, { ID_COPY, L"copy_16_regular" },
            { ID_DELETE, L"delete_16_regular" }, { 0, NULL }, { ID_WALLPAPER, L"desktop_16_regular" },
            { ID_FOLDER, L"folder_arrow_right_16_regular" }, { 0, NULL }, { ID_SLIDES, L"play_16_regular" },
            { ID_FULL, L"full_screen_maximize_16_regular" },
        };
        HMENU Menu = CreatePopupMenu();
        UINT Id;

        for (const auto &Item : Items)
        {
            AppendMenuW(Menu, Item.Command ? Enabled(Item.Command) ? MF_STRING : MF_STRING | MF_GRAYED : MF_SEPARATOR,
                        Item.Command, Text(Item.Command).c_str());
            if (Item.Command)
                SetMenuGlyph(Menu, Item.Command, FALSE, Item.Glyph);
        }
        Id = TrackPopupMenu(Menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, Point.x, Point.y, 0, m_hwnd, NULL);
        DestroyMenu(Menu);
        if (Id)
            Command(Id);
    }

    BOOL OnKey(WPARAM Key)
    {
        const BOOL Control = GetKeyState(VK_CONTROL) < 0;

        switch (Key)
        {
            case VK_LEFT: case VK_UP: case VK_PRIOR: case VK_BACK: Command(ID_PREVIOUS); return TRUE;
            case VK_RIGHT: case VK_DOWN: case VK_NEXT: case VK_SPACE: Command(ID_NEXT); return TRUE;
            case VK_HOME: if (!m_Files.empty()) Show(0); return TRUE;
            case VK_END: if (!m_Files.empty()) Show((int)m_Files.size() - 1); return TRUE;
            case VK_ADD: case VK_OEM_PLUS: Command(ID_ZOOM_IN); return TRUE;
            case VK_SUBTRACT: case VK_OEM_MINUS: Command(ID_ZOOM_OUT); return TRUE;
            case VK_DELETE: Command(ID_DELETE); return TRUE;
            case VK_F5: Command(ID_SLIDES); return TRUE;
            case VK_F11: case VK_RETURN: Command(ID_FULL); return TRUE;
            case VK_ESCAPE:
                if (m_FullScreen)
                    SetFullScreen(FALSE);
                else
                    PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
                return TRUE;
        }
        if (!Control)
            return FALSE;
        switch (Key)
        {
            case 'O': Command(ID_OPEN); return TRUE;
            case 'C': Command(ID_COPY); return TRUE;
            case 'E': Command(ID_EDIT); return TRUE;
            case 'S': Command(ID_SAVE); return TRUE;
            case 'R': Command(ID_ROTATE_RIGHT); return TRUE;
            case '0': case VK_NUMPAD0: Command(ID_FIT); return TRUE;
        }
        return FALSE;
    }

    int HitButton(POINT Point) const
    {
        for (int i = 0; BarShown() && i < (int)m_Buttons.size(); i++)
        {
            if (PtInRect(&m_Buttons[i].Rect, Point))
                return i;
        }
        return -1;
    }

    void SetHot(int Hot)
    {
        if (Hot == m_Hot)
            return;
        m_Hot = Hot;
        InvalidateRect(m_hwnd, &m_BarRect, FALSE);
    }

    void ShowBar()
    {
        if (!m_FullScreen)
            return;
        SetTimer(m_hwnd, TIMER_BAR, BAR_TIME, NULL);
        if (m_BarVisible)
            return;
        m_BarVisible = TRUE;
        LayoutBar();
        InvalidateRect(m_hwnd, &m_BarRect, FALSE);
    }

    LRESULT HandleMessage(UINT Message, WPARAM WParam, LPARAM LParam) override
    {
        POINT Point = { GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) };

        switch (Message)
        {
            case WM_MOUSEMOVE:
                if (LParam != m_LastMove)
                {
                    m_LastMove = LParam;
                    ShowBar();
                }
                if (m_Dragging)
                {
                    m_Left -= Point.x - m_Drag.x;
                    m_Top -= Point.y - m_Drag.y;
                    m_Drag = Point;
                    KeepInside();
                    m_Dirty = TRUE;
                    Invalidate(NULL);
                    return 0;
                }
                if (!m_Tracking)
                {
                    TRACKMOUSEEVENT Track = { sizeof(Track), TME_LEAVE, m_hwnd, 0 };

                    m_Tracking = TrackMouseEvent(&Track);
                }
                SetHot(HitButton(Point));
                break;

            case WM_MOUSELEAVE:
                m_Tracking = FALSE;
                SetHot(-1);
                break;

            case WM_LBUTTONDOWN:
            case WM_LBUTTONDBLCLK:
                m_Pressed = HitButton(Point);
                if (m_Pressed >= 0)
                {
                    SetCapture(m_hwnd);
                    InvalidateRect(m_hwnd, &m_BarRect, FALSE);
                }
                else if (Current() && Message == WM_LBUTTONDBLCLK)
                {
                    if (m_Fit && FitScale() < 1.0)
                        Zoom(1.0, &Point);
                    else
                        Command(m_Fit ? ID_FULL : ID_FIT);
                }
                else if (Current())
                {
                    m_Dragging = TRUE;
                    m_Drag = Point;
                    SetCapture(m_hwnd);
                }
                return 0;

            case WM_LBUTTONUP:
            {
                const int Pressed = m_Pressed;

                m_Pressed = -1;
                m_Dragging = FALSE;
                if (GetCapture() == m_hwnd)
                    ReleaseCapture();
                InvalidateRect(m_hwnd, &m_BarRect, FALSE);
                if (Pressed >= 0 && HitButton(Point) == Pressed)
                    Command(m_Buttons[Pressed].Command);
                else if (Pressed < 0 && !Current() && HitButton(Point) < 0)
                    AskOpen();
                return 0;
            }

            case WM_CAPTURECHANGED:
                m_Dragging = FALSE;
                break;

            case WM_MOUSEWHEEL:
                ScreenToClient(m_hwnd, &Point);
                if (GetKeyState(VK_SHIFT) < 0)
                    Command(GET_WHEEL_DELTA_WPARAM(WParam) > 0 ? ID_PREVIOUS : ID_NEXT);
                else
                    Zoom(Scale() * (GET_WHEEL_DELTA_WPARAM(WParam) > 0 ? 1.2 : 1 / 1.2), &Point);
                return 0;

            case WM_XBUTTONUP:
                Command(GET_XBUTTON_WPARAM(WParam) == XBUTTON1 ? ID_PREVIOUS : ID_NEXT);
                return TRUE;

            case WM_CONTEXTMENU:
                if (LParam == -1)
                {
                    Point = { S(40), CaptionHeight() + S(40) };
                    ClientToScreen(m_hwnd, &Point);
                }
                ShowMenu(Point);
                return 0;

            case WM_KEYDOWN:
                if (OnKey(WParam))
                    return 0;
                break;

            case WM_SETCURSOR:
                if (LOWORD(LParam) == HTCLIENT && m_FullScreen && !m_BarVisible)
                {
                    SetCursor(NULL);
                    return TRUE;
                }
                break;

            case WM_TIMER:
                if (WParam == TIMER_FRAME && !m_Frames.Delays.empty())
                {
                    m_Frame = (m_Frame + 1) % (int)m_Frames.Pictures.size();
                    m_Dirty = TRUE;
                    SetTimer(m_hwnd, TIMER_FRAME, m_Frames.Delays[m_Frame], NULL);
                    Invalidate(NULL);
                }
                else if (WParam == TIMER_SLIDE)
                {
                    SetThreadExecutionState(ES_DISPLAY_REQUIRED);
                    Step(1);
                }
                else if (WParam == TIMER_BAR && m_Hot < 0)
                {
                    KillTimer(m_hwnd, TIMER_BAR);
                    m_BarVisible = FALSE;
                    SetCursor(NULL);
                    LayoutTips();
                    InvalidateRect(m_hwnd, &m_BarRect, FALSE);
                }
                return 0;

            case WM_ACTIVATE:
                /* The picture can come back changed from Paint */
                if (LOWORD(WParam) != WA_INACTIVE && !m_Files.empty() && !m_Turns)
                {
                    const FILETIME Before = m_Time;

                    ReadTime();
                    if (CompareFileTime(&Before, &m_Time) && m_Time.dwHighDateTime)
                        Show(m_Index);
                }
                break;

            case WM_DROPFILES:
            {
                WCHAR Name[MAX_PATH];

                if (DragQueryFileW((HDROP)WParam, 0, Name, ARRAYSIZE(Name)))
                    Open(Name);
                DragFinish((HDROP)WParam);
                return 0;
            }

            case WM_GETMINMAXINFO:
                if (m_FullScreen)
                    break;
                ((MINMAXINFO *)LParam)->ptMinTrackSize.x = S(640);
                ((MINMAXINFO *)LParam)->ptMinTrackSize.y = S(360);
                return 0;

            case WM_DESTROY:
                if (!m_FullScreen)
                {
                    m_Placement.length = sizeof(m_Placement);
                    GetWindowPlacement(m_hwnd, &m_Placement);
                }
                SHSetValueW(HKEY_CURRENT_USER, PHOTOS_KEY, L"Placement", REG_BINARY, &m_Placement, sizeof(m_Placement));
                PostQuitMessage(0);
                break;
        }
        return FrameWindow::HandleMessage(Message, WParam, LParam);
    }

    std::wstring m_Folder;
    std::vector<std::wstring> m_Files;
    int m_Index = 0;
    FILETIME m_Time = {};
    FRAMES m_Frames;
    int m_Frame = 0;
    int m_Turns = 0;
    BOOL m_Failed = FALSE;

    BOOL m_Fit = TRUE;
    double m_Scale = 1.0;
    double m_Left = 0;
    double m_Top = 0;
    HBITMAP m_View = NULL;
    BOOL m_Dirty = TRUE;

    std::vector<BUTTON> m_Buttons;
    RECT m_BarRect = {};
    HWND m_Tips = NULL;
    UINT m_TipCount = 0;
    int m_Hot = -1;
    int m_Pressed = -1;
    BOOL m_Tracking = FALSE;
    BOOL m_Dragging = FALSE;
    POINT m_Drag = {};
    LPARAM m_LastMove = -1;

    BOOL m_FullScreen = FALSE;
    BOOL m_BarVisible = FALSE;
    LONG m_Style = 0;
    WINDOWPLACEMENT m_Placement = {};
};

INT WINAPI
wWinMain(_In_ HINSTANCE Module, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ INT Show)
{
    static PhotosWindow Window;
    WINDOWPLACEMENT Placement = {};
    DWORD Size = sizeof(Placement);
    INT Count = 0;
    PWSTR *Arguments = CommandLineToArgvW(GetCommandLineW(), &Count);
    MSG Message;

    Instance = Module;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (!Startup())
        return 1;
    if (!Window.Create(PHOTOS_CLASS, Text(IDS_TITLE).c_str(), LoadIconW(Module, MAKEINTRESOURCEW(IDI_PHOTOS)), 960, 660, SW_HIDE))
    {
        Shutdown();
        return 1;
    }
    if (SHGetValueW(HKEY_CURRENT_USER, PHOTOS_KEY, L"Placement", NULL, &Placement, &Size) == ERROR_SUCCESS &&
        Size == sizeof(Placement) && Placement.length == sizeof(Placement))
    {
        Placement.showCmd = Placement.showCmd == SW_SHOWMAXIMIZED && Show == SW_SHOWNORMAL ? SW_SHOWMAXIMIZED : Show;
        Placement.flags = 0;
        SetWindowPlacement(Window.Window(), &Placement);
    }
    ShowWindow(Window.Window(), Placement.length ? (INT)Placement.showCmd : Show);
    if (Count > 1)
        Window.Open(Arguments[1]);
    LocalFree(Arguments);
    while (GetMessageW(&Message, NULL, 0, 0) > 0)
    {
        TranslateMessage(&Message);
        DispatchMessageW(&Message);
    }
    Shutdown();
    CoUninitialize();
    return (INT)Message.wParam;
}
