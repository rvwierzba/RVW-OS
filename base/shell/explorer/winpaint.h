/*
 * PROJECT:     RVW OS Explorer
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     What the windows that open with the Windows key share: texts, fonts and painting
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

static inline int Sc(int Value)
{
    return ShellScaleForDpi(Value);
}

static inline CStringW Text(UINT Id)
{
    CStringW Result;

    Result.LoadStringW(hExplorerInstance, Id);
    return Result;
}

static inline HFONT MakeFont(int Height, int Weight)
{
    return CreateFontW(-Sc(Height), 0, 0, 0, Weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

static inline VOID FillSolid(HDC hdc, const RECT *Rect, COLORREF Color)
{
    HBRUSH Brush = CreateSolidBrush(Color);

    FillRect(hdc, Rect, Brush);
    DeleteObject(Brush);
}

static inline VOID DrawGlyph(HDC hdc, LPCWSTR Name, const RECT &Rect, int Size, COLORREF Color)
{
    HICON Icon = ShellFrame::CreateGlyphIcon(Name, Sc(Size), Color);

    if (!Icon)
        return;
    DrawIconEx(hdc, (Rect.left + Rect.right - Sc(Size)) / 2, (Rect.top + Rect.bottom - Sc(Size)) / 2, Icon, Sc(Size),
               Sc(Size), 0, NULL, DI_NORMAL);
    DestroyIcon(Icon);
}

static inline VOID DrawBitmap(HDC hdc, HBITMAP Bitmap, int x, int y, int cx, int cy, int xSource, int ySource)
{
    HDC Memory = CreateCompatibleDC(hdc);
    HGDIOBJ Old = SelectObject(Memory, Bitmap);

    BitBlt(hdc, x, y, cx, cy, Memory, xSource, ySource, SRCCOPY);
    SelectObject(Memory, Old);
    DeleteDC(Memory);
}

/* The picture that stays behind while the user chooses something */
static inline HBITMAP Dimmed(const ULONG *Bits, int cx, int cy, int Percent)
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

static inline BOOL IsTaskWindow(HWND hWnd)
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
