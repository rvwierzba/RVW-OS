/*
 * PROJECT:     RVW OS Photos
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     A picture in memory: reading, turning, drawing and saving
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include <algorithm>
#include <cstdlib>
#include "picture.h"
#include <initguid.h>
#include <wincodec.h>
#include <wincodecsdk.h>
#include <shlwapi.h>

#define SIDE_MAX        30000
#define PIXELS_MAX      (120ull * 1000 * 1000)
#define FRAMES_PIXELS   (100ull * 1000 * 1000)

const PCWSTR PictureTypes[] = { L".png", L".jpg", L".jpeg", L".jpe", L".jfif", L".bmp", L".dib", L".gif", L".tif", L".tiff", L".ico" };

bool
IsPicture(PCWSTR Path)
{
    const PCWSTR Extension = PathFindExtensionW(Path);

    for (PCWSTR Type : PictureTypes)
    {
        if (!lstrcmpiW(Extension, Type))
            return true;
    }
    return false;
}

/* The file stays free while its picture is on the screen, so another program can change it */
static IStream *
ReadToMemory(const std::wstring &Path)
{
    IStream *Stream = NULL;
    LARGE_INTEGER Size;
    HANDLE File = CreateFileW(Path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, 0, NULL);

    if (File == INVALID_HANDLE_VALUE)
        return NULL;
    if (GetFileSizeEx(File, &Size) && Size.QuadPart > 0 && Size.QuadPart < 0x40000000)
    {
        HGLOBAL Memory = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)Size.QuadPart);
        DWORD Read = 0;

        if (Memory)
        {
            const BOOL Done = ReadFile(File, GlobalLock(Memory), Size.LowPart, &Read, NULL) && Read == Size.LowPart;

            GlobalUnlock(Memory);
            if (!Done || FAILED(CreateStreamOnHGlobal(Memory, TRUE, &Stream)))
            {
                GlobalFree(Memory);
                Stream = NULL;
            }
        }
    }
    CloseHandle(File);
    return Stream;
}

static bool
CanHold(UINT Width, UINT Height)
{
    void *Probe;

    if (!Width || !Height || Width > SIDE_MAX || Height > SIDE_MAX || (ULONGLONG)Width * Height > PIXELS_MAX)
        return false;
    Probe = malloc((SIZE_T)Width * Height * sizeof(DWORD) * 2);
    free(Probe);
    return Probe != NULL;
}

static UINT
Number(IWICMetadataQueryReader *Reader, PCWSTR Name, UINT Default)
{
    PROPVARIANT Value;

    PropVariantInit(&Value);
    if (Reader && SUCCEEDED(Reader->GetMetadataByName(Name, &Value)))
    {
        if (Value.vt == VT_UI2)
            Default = Value.uiVal;
        else if (Value.vt == VT_UI1)
            Default = Value.bVal;
        PropVariantClear(&Value);
    }
    return Default;
}

/* The way the camera was held: JPEG and TIFF keep it in different places */
static UINT
Orientation(IWICBitmapFrameDecode *Frame)
{
    IWICMetadataQueryReader *Reader = NULL;
    UINT Value;

    if (FAILED(Frame->GetMetadataQueryReader(&Reader)))
        return 1;
    Value = Number(Reader, L"/app1/ifd/{ushort=274}", Number(Reader, L"/ifd/{ushort=274}", 1));
    Reader->Release();
    return Value >= 1 && Value <= 8 ? Value : 1;
}

static void
Mirror(PICTURE &Picture)
{
    for (int y = 0; y < Picture.Height; y++)
        std::reverse(Picture.Pixels.begin() + (SIZE_T)y * Picture.Width, Picture.Pixels.begin() + (SIZE_T)(y + 1) * Picture.Width);
}

void
TurnPicture(PICTURE &Picture, bool Right)
{
    const int Width = Picture.Width, Height = Picture.Height;
    std::vector<DWORD> Turned(Picture.Pixels.size());

    for (int y = 0; y < Height; y++)
    {
        const DWORD *Line = &Picture.Pixels[(SIZE_T)y * Width];

        for (int x = 0; x < Width; x++)
        {
            const int Column = Right ? Height - 1 - y : y, Row = Right ? x : Width - 1 - x;

            Turned[(SIZE_T)Row * Height + Column] = Line[x];
        }
    }
    Picture.Pixels.swap(Turned);
    Picture.Width = Height;
    Picture.Height = Width;
}

static bool
CopyFrame(IWICImagingFactory *Factory, IWICBitmapFrameDecode *Frame, PICTURE &Picture)
{
    IWICFormatConverter *Converter = NULL;
    UINT Width, Height;
    HRESULT Status;

    if (FAILED(Frame->GetSize(&Width, &Height)) || !CanHold(Width, Height) ||
        FAILED(Factory->CreateFormatConverter(&Converter)))
        return false;
    Status = Converter->Initialize(Frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0.0,
                                   WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(Status))
    {
        Picture.Width = (int)Width;
        Picture.Height = (int)Height;
        Picture.Pixels.assign((SIZE_T)Width * Height, 0);
        Status = Converter->CopyPixels(NULL, Width * 4, (UINT)(Picture.Pixels.size() * 4), (BYTE *)Picture.Pixels.data());
    }
    Converter->Release();
    return SUCCEEDED(Status);
}

/* The frames of a GIF hold only what changes, so each one is put over the picture so far */
static bool
ReadAnimation(IWICImagingFactory *Factory, IWICBitmapDecoder *Decoder, UINT Count, FRAMES &Frames)
{
    IWICMetadataQueryReader *Reader = NULL;
    PICTURE Whole;
    UINT Width = 0, Height = 0;

    if (SUCCEEDED(Decoder->GetMetadataQueryReader(&Reader)))
    {
        Width = Number(Reader, L"/logscrdesc/Width", 0);
        Height = Number(Reader, L"/logscrdesc/Height", 0);
        Reader->Release();
    }
    if (!CanHold(Width, Height) || (ULONGLONG)Width * Height * Count > FRAMES_PIXELS)
        return false;
    Whole.Width = (int)Width;
    Whole.Height = (int)Height;
    Whole.Pixels.assign((SIZE_T)Width * Height, 0);
    for (UINT i = 0; i < Count; i++)
    {
        IWICBitmapFrameDecode *Frame = NULL;
        PICTURE Part;
        UINT Delay = 0, Disposal = 0, Left = 0, Top = 0;

        if (FAILED(Decoder->GetFrame(i, &Frame)))
            break;
        if (SUCCEEDED(Frame->GetMetadataQueryReader(&Reader)))
        {
            Delay = Number(Reader, L"/grctlext/Delay", 0) * 10;
            Disposal = Number(Reader, L"/grctlext/Disposal", 0);
            Left = Number(Reader, L"/imgdesc/Left", 0);
            Top = Number(Reader, L"/imgdesc/Top", 0);
            Reader->Release();
        }
        const bool Read = CopyFrame(Factory, Frame, Part);
        Frame->Release();
        if (!Read)
            break;

        const PICTURE Before = Disposal == 3 ? Whole : PICTURE();
        const int Right = std::min<int>(Whole.Width, (int)Left + Part.Width);
        const int Bottom = std::min<int>(Whole.Height, (int)Top + Part.Height);

        for (int y = (int)Top; y < Bottom; y++)
        {
            for (int x = (int)Left; x < Right; x++)
            {
                const DWORD Pixel = Part.Pixels[(SIZE_T)(y - (int)Top) * Part.Width + x - (int)Left];

                if (Pixel >> 24)
                    Whole.Pixels[(SIZE_T)y * Whole.Width + x] = Pixel;
            }
        }
        Frames.Pictures.push_back(Whole);
        Frames.Delays.push_back(Delay < 20 ? 100 : Delay);
        if (Disposal == 3)
        {
            Whole = Before;
        }
        else if (Disposal == 2)
        {
            for (int y = (int)Top; y < Bottom; y++)
            {
                for (int x = (int)Left; x < Right; x++)
                    Whole.Pixels[(SIZE_T)y * Whole.Width + x] = 0;
            }
        }
    }
    return !Frames.Pictures.empty();
}

static bool
OpenPicture(const std::wstring &Path, IWICImagingFactory **Factory, IWICBitmapDecoder **Decoder)
{
    IStream *Stream = ReadToMemory(Path);
    HRESULT Status;

    *Factory = NULL;
    *Decoder = NULL;
    if (!Stream)
        return false;
    Status = CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(Factory));
    if (SUCCEEDED(Status))
        Status = (*Factory)->CreateDecoderFromStream(Stream, NULL, WICDecodeMetadataCacheOnDemand, Decoder);
    Stream->Release();
    if (SUCCEEDED(Status))
        return true;
    if (*Factory)
        (*Factory)->Release();
    return false;
}

bool
ReadPicture(const std::wstring &Path, FRAMES &Frames)
{
    IWICImagingFactory *Factory;
    IWICBitmapDecoder *Decoder;
    IWICBitmapFrameDecode *Frame;
    UINT Count = 0, Best = 0, Largest = 0;
    GUID Format = {};

    Frames = FRAMES();
    if (!OpenPicture(Path, &Factory, &Decoder))
        return false;
    Decoder->GetFrameCount(&Count);
    Decoder->GetContainerFormat(&Format);
    if (Count < 2 || Format != GUID_ContainerFormatGif || !ReadAnimation(Factory, Decoder, Count, Frames))
    {
        PICTURE Picture;

        Frames = FRAMES();
        /* An icon holds the same drawing in many sizes */
        for (UINT i = 0; Format == GUID_ContainerFormatIco && i < Count; i++)
        {
            UINT Width = 0, Height = 0;

            if (SUCCEEDED(Decoder->GetFrame(i, &Frame)))
            {
                Frame->GetSize(&Width, &Height);
                Frame->Release();
            }
            if (Width > Largest)
            {
                Largest = Width;
                Best = i;
            }
        }
        if (SUCCEEDED(Decoder->GetFrame(Best, &Frame)))
        {
            const UINT Turn = Orientation(Frame);

            if (CopyFrame(Factory, Frame, Picture))
            {
                if (Turn == 2 || Turn == 4 || Turn == 5 || Turn == 7)
                    Mirror(Picture);
                if (Turn == 3 || Turn == 4 || Turn == 6 || Turn == 7)
                    TurnPicture(Picture, true);
                if (Turn == 3 || Turn == 4)
                    TurnPicture(Picture, true);
                if (Turn == 5 || Turn == 8)
                    TurnPicture(Picture, false);
                Frames.Pictures.push_back(std::move(Picture));
            }
            Frame->Release();
        }
    }
    Decoder->Release();
    Factory->Release();
    return !Frames.Pictures.empty();
}

static HRESULT
WriteFrame(IWICImagingFactory *Factory, IWICBitmapFrameDecode *Source, IWICBitmapSource *Turned, const GUID &Format, UINT Turn,
           bool Metadata, const std::wstring &Path)
{
    IWICStream *Stream = NULL;
    IWICBitmapEncoder *Encoder = NULL;
    IWICBitmapFrameEncode *Frame = NULL;
    IPropertyBag2 *Options = NULL;
    IWICMetadataBlockReader *Reader = NULL;
    IWICMetadataBlockWriter *Writer = NULL;
    IWICMetadataQueryWriter *Query = NULL;
    WICPixelFormatGUID Pixels;
    double DpiX, DpiY;
    HRESULT Status = Factory->CreateStream(&Stream);

    if (SUCCEEDED(Status))
        Status = Stream->InitializeFromFilename(Path.c_str(), GENERIC_WRITE);
    if (SUCCEEDED(Status))
        Status = Factory->CreateEncoder(Format, NULL, &Encoder);
    if (SUCCEEDED(Status))
        Status = Encoder->Initialize(Stream, WICBitmapEncoderNoCache);
    if (SUCCEEDED(Status))
        Status = Encoder->CreateNewFrame(&Frame, &Options);
    if (SUCCEEDED(Status) && Format == GUID_ContainerFormatJpeg)
    {
        PROPBAG2 Option = {};
        VARIANT Quality;

        Option.pstrName = (LPOLESTR)L"ImageQuality";
        VariantInit(&Quality);
        Quality.vt = VT_R4;
        Quality.fltVal = 0.95f;
        Options->Write(1, &Option, &Quality);
    }
    if (SUCCEEDED(Status))
        Status = Frame->Initialize(Options);
    if (SUCCEEDED(Status))
        Status = Turned->GetPixelFormat(&Pixels);
    if (SUCCEEDED(Status))
        Status = Frame->SetPixelFormat(&Pixels);
    if (SUCCEEDED(Status) && SUCCEEDED(Source->GetResolution(&DpiX, &DpiY)))
        Frame->SetResolution(DpiX, DpiY);
    if (SUCCEEDED(Status) && Metadata)
    {
        Status = Source->QueryInterface(IID_PPV_ARGS(&Reader));
        if (SUCCEEDED(Status))
            Status = Frame->QueryInterface(IID_PPV_ARGS(&Writer));
        if (SUCCEEDED(Status))
            Status = Writer->InitializeFromBlockReader(Reader);
        /* The pixels are upright now, and the file has to say so */
        if (SUCCEEDED(Status) && Turn != 1)
        {
            PROPVARIANT Value;

            PropVariantInit(&Value);
            Value.vt = VT_UI2;
            Value.uiVal = 1;
            Status = Frame->GetMetadataQueryWriter(&Query);
            if (SUCCEEDED(Status))
                Status = Query->SetMetadataByName(Format == GUID_ContainerFormatTiff ? L"/ifd/{ushort=274}"
                                                                                     : L"/app1/ifd/{ushort=274}", &Value);
        }
    }
    if (SUCCEEDED(Status))
        Status = Frame->WriteSource(Turned, NULL);
    if (SUCCEEDED(Status))
        Status = Frame->Commit();
    if (SUCCEEDED(Status))
        Status = Encoder->Commit();
    for (IUnknown *Object : { (IUnknown *)Query, (IUnknown *)Writer, (IUnknown *)Reader, (IUnknown *)Options, (IUnknown *)Frame,
                              (IUnknown *)Encoder, (IUnknown *)Stream })
    {
        if (Object)
            Object->Release();
    }
    return Status;
}

/* The new file is written next to the old one, which stays whole when something fails */
bool
SaveTurned(const std::wstring &Path, int Turns)
{
    const std::wstring Temporary = Path + L".tmp";
    IWICImagingFactory *Factory;
    IWICBitmapDecoder *Decoder;
    IWICBitmapFrameDecode *Frame = NULL;
    IWICBitmap *Memory = NULL;
    IWICFormatConverter *Converter = NULL;
    FRAMES Frames;
    GUID Format = {};
    UINT Count = 0, Turn = 1;
    HRESULT Status;

    if (!OpenPicture(Path, &Factory, &Decoder))
        return false;
    Decoder->GetFrameCount(&Count);
    Decoder->GetContainerFormat(&Format);
    /* The other pages of a file would be lost */
    Status = Count == 1 && Format != GUID_ContainerFormatGif && Format != GUID_ContainerFormatIco ? Decoder->GetFrame(0, &Frame)
                                                                                                 : E_NOTIMPL;
    if (SUCCEEDED(Status) && !ReadPicture(Path, Frames))
        Status = E_FAIL;
    if (SUCCEEDED(Status))
    {
        PICTURE &Picture = Frames.Pictures[0];
        bool Opaque = true;

        Turn = Orientation(Frame);
        for (int i = 0; i < Turns; i++)
            TurnPicture(Picture, true);
        for (DWORD Pixel : Picture.Pixels)
            Opaque = Opaque && Pixel >= 0xFF000000;
        Status = Factory->CreateBitmapFromMemory(Picture.Width, Picture.Height, GUID_WICPixelFormat32bppPBGRA,
                                                 Picture.Width * 4, (UINT)(Picture.Pixels.size() * 4),
                                                 (BYTE *)Picture.Pixels.data(), &Memory);
        if (SUCCEEDED(Status))
            Status = Factory->CreateFormatConverter(&Converter);
        if (SUCCEEDED(Status))
            Status = Converter->Initialize(Memory, Opaque ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA,
                                           WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
    }
    if (SUCCEEDED(Status))
    {
        Status = WriteFrame(Factory, Frame, Converter, Format, Turn, true, Temporary);
        if (FAILED(Status))
            Status = WriteFrame(Factory, Frame, Converter, Format, Turn, false, Temporary);
    }
    for (IUnknown *Object : { (IUnknown *)Converter, (IUnknown *)Memory, (IUnknown *)Frame, (IUnknown *)Decoder,
                              (IUnknown *)Factory })
    {
        if (Object)
            Object->Release();
    }
    if (SUCCEEDED(Status) && !ReplaceFileW(Path.c_str(), Temporary.c_str(), NULL, 0, NULL, NULL) &&
        !MoveFileExW(Temporary.c_str(), Path.c_str(), MOVEFILE_REPLACE_EXISTING))
        Status = E_ACCESSDENIED;
    if (FAILED(Status))
        DeleteFileW(Temporary.c_str());
    return SUCCEEDED(Status);
}

static DWORD
Between(DWORD First, DWORD Second, DWORD Part)
{
    const DWORD Even = ((First & 0xFF00FF) * (256 - Part) + (Second & 0xFF00FF) * Part) >> 8;
    const DWORD Odd = ((First >> 8) & 0xFF00FF) * (256 - Part) + ((Second >> 8) & 0xFF00FF) * Part;

    return (Even & 0xFF00FF) | (Odd & 0xFF00FF00);
}

void
DrawView(const PICTURE &Picture, double Scale, double Left, double Top, DWORD *Target, int Width, int Height)
{
    const int cx = Picture.Width, cy = Picture.Height;
    const DWORD *Source = Picture.Pixels.data();

    for (int y = 0; y < Height; y++)
    {
        const double From = (y + Top) / Scale, To = (y + 1 + Top) / Scale;

        for (int x = 0; x < Width; x++)
        {
            const double Start = (x + Left) / Scale, End = (x + 1 + Left) / Scale;

            if (Scale < 1.0)
            {
                /* Every pixel of the screen is the average of the ones it covers */
                const int x0 = std::clamp((int)Start, 0, cx - 1), x1 = std::clamp((int)End, x0 + 1, cx);
                const int y0 = std::clamp((int)From, 0, cy - 1), y1 = std::clamp((int)To, y0 + 1, cy);
                ULONGLONG Even = 0, Odd = 0;
                const DWORD Count = (DWORD)(x1 - x0) * (DWORD)(y1 - y0);

                for (int sy = y0; sy < y1; sy++)
                {
                    const DWORD *Line = Source + (SIZE_T)sy * cx;

                    for (int sx = x0; sx < x1; sx++)
                    {
                        const ULONGLONG Pixel = Line[sx];

                        Even += (Pixel & 0xFF) | ((Pixel & 0xFF0000) << 16);
                        Odd += ((Pixel >> 8) & 0xFF) | ((Pixel >> 24) << 32);
                    }
                }
                Target[(SIZE_T)y * Width + x] = ((DWORD)Even / Count) | ((DWORD)(Even >> 32) / Count << 16) |
                                                ((DWORD)Odd / Count << 8) | ((DWORD)(Odd >> 32) / Count << 24);
            }
            else if (Scale >= 4.0 || Scale == 1.0)
            {
                Target[(SIZE_T)y * Width + x] = Source[(SIZE_T)std::clamp((int)(From + 0.0001), 0, cy - 1) * cx +
                                                       std::clamp((int)(Start + 0.0001), 0, cx - 1)];
            }
            else
            {
                const double px = std::max((x + 0.5 + Left) / Scale - 0.5, 0.0), py = std::max((y + 0.5 + Top) / Scale - 0.5, 0.0);
                const int x0 = std::min((int)px, cx - 1), y0 = std::min((int)py, cy - 1);
                const int x1 = std::min(x0 + 1, cx - 1), y1 = std::min(y0 + 1, cy - 1);
                const DWORD Right = (DWORD)((px - x0) * 256) & 0xFF, Down = (DWORD)((py - y0) * 256) & 0xFF;
                const DWORD *First = Source + (SIZE_T)y0 * cx, *Second = Source + (SIZE_T)y1 * cx;

                Target[(SIZE_T)y * Width + x] = Between(Between(First[x0], First[x1], Right),
                                                        Between(Second[x0], Second[x1], Right), Down);
            }
        }
    }
}

/* On white, because few programs understand a transparent picture from the clipboard */
HGLOBAL
PictureToDib(const PICTURE &Picture)
{
    HGLOBAL Memory = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + Picture.Pixels.size() * sizeof(DWORD));
    BITMAPINFOHEADER *Header;
    DWORD *Bits;

    if (!Memory)
        return NULL;
    Header = (BITMAPINFOHEADER *)GlobalLock(Memory);
    ZeroMemory(Header, sizeof(*Header));
    Header->biSize = sizeof(*Header);
    Header->biWidth = Picture.Width;
    Header->biHeight = Picture.Height;
    Header->biPlanes = 1;
    Header->biBitCount = 32;
    Bits = (DWORD *)(Header + 1);
    for (int y = 0; y < Picture.Height; y++)
    {
        const DWORD *Line = &Picture.Pixels[(SIZE_T)(Picture.Height - 1 - y) * Picture.Width];

        for (int x = 0; x < Picture.Width; x++)
            *Bits++ = ((Line[x] & 0xFFFFFF) + (255 - (Line[x] >> 24)) * 0x010101) | 0xFF000000;
    }
    GlobalUnlock(Memory);
    return Memory;
}
