/*
 * PROJECT:     RVW OS account
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Turn the picture of the account into the round image that the menu and Settings show
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "account.h"

#include <algorithm>
using std::min;
using std::max;
#include <gdiplus.h>

#define SIDE 192

/* A bitmap with premultiplied alpha, which GdiAlphaBlend draws as it is */
static bool
Write(Gdiplus::Bitmap &Image, const std::wstring &Path)
{
    BITMAPFILEHEADER File = { 0x4D42, sizeof(File) + sizeof(BITMAPINFOHEADER) + SIDE * SIDE * 4, 0, 0,
                              sizeof(File) + sizeof(BITMAPINFOHEADER) };
    BITMAPINFOHEADER Info = { sizeof(Info), SIDE, -SIDE, 1, 32, BI_RGB, SIDE * SIDE * 4 };
    Gdiplus::Rect Area(0, 0, SIDE, SIDE);
    Gdiplus::BitmapData Bits;
    DWORD Written = 0;
    HANDLE Handle;

    if (Image.LockBits(&Area, Gdiplus::ImageLockModeRead, PixelFormat32bppPARGB, &Bits) != Gdiplus::Ok)
        return false;
    Handle = CreateFileW(Path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (Handle != INVALID_HANDLE_VALUE)
    {
        WriteFile(Handle, &File, sizeof(File), &Written, NULL);
        WriteFile(Handle, &Info, sizeof(Info), &Written, NULL);
        for (INT Row = 0; Row < SIDE; Row++)
            WriteFile(Handle, (PBYTE)Bits.Scan0 + Row * Bits.Stride, SIDE * 4, &Written, NULL);
        CloseHandle(Handle);
    }
    Image.UnlockBits(&Bits);
    return Written == SIDE * 4;
}

bool
SavePicture(const std::string &Image, const std::wstring &Path)
{
    Gdiplus::GdiplusStartupInput Input;
    ULONG_PTR Token;
    IStream *Stream;
    bool Done = false;

    if (Gdiplus::GdiplusStartup(&Token, &Input, NULL) != Gdiplus::Ok)
        return false;
    Stream = SHCreateMemStream((const BYTE *)Image.data(), (UINT)Image.size());
    if (Stream)
    {
        Gdiplus::Bitmap Source(Stream, FALSE), Target(SIDE, SIDE, PixelFormat32bppPARGB);

        if (Source.GetLastStatus() == Gdiplus::Ok && Source.GetWidth() && Source.GetHeight())
        {
            Gdiplus::Graphics Canvas(&Target);
            Gdiplus::TextureBrush Brush(&Source, Gdiplus::WrapModeTileFlipXY);
            const INT Side = std::min<INT>(Source.GetWidth(), Source.GetHeight());
            const Gdiplus::REAL Scale = (Gdiplus::REAL)SIDE / Side;

            Brush.TranslateTransform(-(Gdiplus::REAL)(Source.GetWidth() - Side) / 2 * Scale,
                                     -(Gdiplus::REAL)(Source.GetHeight() - Side) / 2 * Scale, Gdiplus::MatrixOrderPrepend);
            Brush.ScaleTransform(Scale, Scale, Gdiplus::MatrixOrderPrepend);
            Canvas.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Canvas.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            Canvas.Clear(Gdiplus::Color(0, 0, 0, 0));
            Canvas.FillEllipse(&Brush, 0, 0, SIDE - 1, SIDE - 1);
            Done = Write(Target, Path);
        }
        Stream->Release();
    }
    Gdiplus::GdiplusShutdown(Token);
    return Done;
}
