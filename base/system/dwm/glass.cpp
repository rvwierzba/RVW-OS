/*
 * PROJECT:     LiberNT Desktop Window Manager
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     Glass for display drivers that do not draw the backdrop shader
 * COPYRIGHT:   Copyright 2026 Rafa Wierzba <rafaelwierzba@gmail.com>
 */

#include <windows.h>
#include <d3d11.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "glass.h"
#include "compinfo.h"

#define GLASS_PROBES        3
#define GLASS_PROBE_SIZE    32
#define GLASS_PROBE_TRIES   240

extern "C" BOOL DwmGlassPlain = FALSE;
extern "C" LONG DwmGlassChanged = FALSE;

namespace
{
ID3D11Texture2D *g_Staging, *g_ProbeStaging;
LONG g_StagingWidth, g_StagingHeight;
DwmGpuTexture g_Tint;
ULONG g_TintColor;
ULONG g_Saturation = 100, g_Side;
RECT g_Probe[GLASS_PROBES];
BOOL g_ProbePending;
ULONG g_ProbeTries, g_ProbePasses;

ID3D11Texture2D *
CreateStaging(ID3D11Device *Device, LONG Width, LONG Height)
{
    D3D11_TEXTURE2D_DESC Desc = {};
    ID3D11Texture2D *Texture = NULL;

    Desc.Width = Width;
    Desc.Height = Height;
    Desc.MipLevels = Desc.ArraySize = Desc.SampleDesc.Count = 1;
    Desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    Desc.Usage = D3D11_USAGE_STAGING;
    Desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    return SUCCEEDED(Device->CreateTexture2D(&Desc, NULL, &Texture)) ? Texture : NULL;
}

void
CopyRegion(ID3D11DeviceContext *Context, ID3D11Texture2D *Target, LONG Left, LONG Top, const DwmGpuTexture &Source,
           const RECT &Region)
{
    D3D11_BOX Box = {(UINT)Region.left, (UINT)Region.top, 0, (UINT)Region.right, (UINT)Region.bottom, 1};

    Context->CopySubresourceRegion(Target, 0, Left, Top, 0, Source.Resource, 0, &Box);
}

/* One pass of a running average over Count pixels that are Step apart, with the edges repeated */
void
BoxPass(const USHORT *Source, USHORT *Target, LONG Count, LONG Step, LONG Radius)
{
    for (LONG Channel = 0; Channel < 3; ++Channel)
    {
        const USHORT *In = Source + Channel;
        USHORT *Out = Target + Channel;
        ULONG Size = 2 * Radius + 1, Sum = In[0] * (ULONG)(Radius + 1);

        for (LONG Index = 1; Index <= Radius; ++Index)
            Sum += In[(SIZE_T)min(Index, Count - 1) * Step];
        for (LONG Index = 0; Index < Count; ++Index)
        {
            Out[(SIZE_T)Index * Step] = (USHORT)(Sum / Size);
            Sum += In[(SIZE_T)min(Index + Radius + 1, Count - 1) * Step];
            Sum -= In[(SIZE_T)max(Index - Radius, 0L) * Step];
        }
    }
}

/* The colours are kept in 1/64 steps, which keeps a dark gradient free of bands */
void
Shrink(const BYTE *Bits, ULONG Pitch, LONG SourceWidth, LONG SourceHeight, ULONG Scale, USHORT *Target, LONG Width,
       LONG Height)
{
    for (LONG Y = 0; Y < Height; ++Y)
    {
        LONG Top = min((LONG)(Y * Scale), SourceHeight - 1), Bottom = min((LONG)(Top + Scale), SourceHeight);

        for (LONG X = 0; X < Width; ++X, Target += 3)
        {
            LONG Left = min((LONG)(X * Scale), SourceWidth - 1), Right = min((LONG)(Left + Scale), SourceWidth);
            ULONG Sum[3] = {0, 0, 0}, Count = (ULONG)((Right - Left) * (Bottom - Top));

            for (LONG Row = Top; Row < Bottom; ++Row)
            {
                const BYTE *Pixel = Bits + (SIZE_T)Row * Pitch + (SIZE_T)Left * 4;

                for (LONG Column = Left; Column < Right; ++Column, Pixel += 4)
                {
                    Sum[0] += Pixel[0];
                    Sum[1] += Pixel[1];
                    Sum[2] += Pixel[2];
                }
            }
            for (ULONG Channel = 0; Channel < 3; ++Channel)
                Target[Channel] = (USHORT)(Sum[Channel] * 64 / Count);
        }
    }
}

ULONG
Finish(const USHORT *Pixel)
{
    FLOAT Factor = g_Saturation / 100.0f, Blue = Pixel[0] / 64.0f, Green = Pixel[1] / 64.0f, Red = Pixel[2] / 64.0f;
    FLOAT Luma = 0.213f * Red + 0.715f * Green + 0.072f * Blue;
    FLOAT Value[3] = {Luma + (Blue - Luma) * Factor, Luma + (Green - Luma) * Factor, Luma + (Red - Luma) * Factor};
    ULONG Result = 0xFF000000;

    for (ULONG Channel = 0; Channel < 3; ++Channel)
        Value[Channel] = min(max(Value[Channel], 0.0f), 255.0f);
    if (g_Side != 0)
    {
        FLOAT Side = g_Side == 1 ? 0.0f : 255.0f, Knee = 0.35f * 255.0f;
        FLOAT Far = fabsf(Side - (0.213f * Value[2] + 0.715f * Value[1] + 0.072f * Value[0]));

        if (Far > Knee)
        {
            FLOAT Scale = (Knee + (Far - Knee) * 0.25f) / Far;

            for (ULONG Channel = 0; Channel < 3; ++Channel)
                Value[Channel] = Side + (Value[Channel] - Side) * Scale;
        }
    }
    for (ULONG Channel = 0; Channel < 3; ++Channel)
        Result |= (ULONG)(Value[Channel] + 0.5f) << (8 * Channel);
    return Result;
}

/* Mean colour of a probe, and how much each pixel differs from the one beside it */
void
Measure(const D3D11_MAPPED_SUBRESOURCE &Map, LONG Left, LONG Top, FLOAT Mean[3], FLOAT *Detail)
{
    ULONG Sum[3] = {0, 0, 0}, Edges = 0;

    for (LONG Y = 0; Y < GLASS_PROBE_SIZE; ++Y)
    {
        const BYTE *Pixel = (const BYTE *)Map.pData + (SIZE_T)(Top + Y) * Map.RowPitch + (SIZE_T)Left * 4;

        for (LONG X = 0; X < GLASS_PROBE_SIZE; ++X, Pixel += 4)
        {
            for (ULONG Channel = 0; Channel < 3; ++Channel)
            {
                Sum[Channel] += Pixel[Channel];
                if (X + 1 < GLASS_PROBE_SIZE)
                    Edges += (ULONG)abs((int)Pixel[Channel] - (int)Pixel[Channel + 4]);
            }
        }
    }
    for (ULONG Channel = 0; Channel < 3; ++Channel)
        Mean[Channel] = (FLOAT)Sum[Channel] / (GLASS_PROBE_SIZE * GLASS_PROBE_SIZE);
    *Detail = (FLOAT)Edges / (3 * GLASS_PROBE_SIZE * (GLASS_PROBE_SIZE - 1));
}

} // namespace

void
DwmGlassSetTone(ULONG Saturation, ULONG Side)
{
    g_Saturation = Saturation;
    g_Side = Side;
}

BOOL
DwmGlassFilter(const DwmGpuTexture &Canvas, const RECT &Bounds, ULONG Radius, ULONG Scale, LONG Width, LONG Height,
               DwmGpuTexture &Result)
{
    LONG SourceWidth = Bounds.right - Bounds.left, SourceHeight = Bounds.bottom - Bounds.top;
    /* Three averages this wide spread as far as the Gaussian of the shader, whose deviation is a third of its radius */
    LONG Box = max(1L, (LONG)(Radius / 3.0f / Scale + 0.5f));
    SIZE_T Count = (SIZE_T)Width * Height;
    ID3D11Device *Device = NULL;
    ID3D11DeviceContext *Context = NULL;
    D3D11_MAPPED_SUBRESOURCE Map = {};
    USHORT *First, *Second;
    BOOL Success = FALSE;

    if (Canvas.Format != DXGI_FORMAT_B8G8R8A8_UNORM || SourceWidth <= 0 || SourceHeight <= 0)
        return FALSE;
    First = (USHORT *)HeapAlloc(GetProcessHeap(), 0, Count * 2 * 3 * sizeof(USHORT));
    if (First == NULL)
        return FALSE;
    Second = First + Count * 3;
    Canvas.Resource->GetDevice(&Device);
    Device->GetImmediateContext(&Context);
    if (g_Staging == NULL || g_StagingWidth < SourceWidth || g_StagingHeight < SourceHeight)
    {
        if (g_Staging != NULL)
            g_Staging->Release();
        g_StagingWidth = max(g_StagingWidth, SourceWidth);
        g_StagingHeight = max(g_StagingHeight, SourceHeight);
        g_Staging = CreateStaging(Device, g_StagingWidth, g_StagingHeight);
    }
    if (g_Staging != NULL)
    {
        CopyRegion(Context, g_Staging, 0, 0, Canvas, Bounds);
        if (SUCCEEDED(Context->Map(g_Staging, 0, D3D11_MAP_READ, 0, &Map)))
        {
            Shrink((const BYTE *)Map.pData, Map.RowPitch, SourceWidth, SourceHeight, Scale, First, Width, Height);
            Context->Unmap(g_Staging, 0);
            Success = TRUE;
        }
    }
    if (Success)
    {
        ULONG *Pixels = (ULONG *)Second;
        D3D11_BOX Area = {0, 0, 0, (UINT)Width, (UINT)Height, 1};

        for (ULONG Pass = 0; Pass < 3; ++Pass)
        {
            for (LONG Y = 0; Y < Height; ++Y)
                BoxPass(First + (SIZE_T)Y * Width * 3, Second + (SIZE_T)Y * Width * 3, Width, 3, Box);
            for (LONG X = 0; X < Width; ++X)
                BoxPass(Second + X * 3, First + X * 3, Height, Width * 3, Box);
        }
        for (SIZE_T Index = 0; Index < Count; ++Index)
            Pixels[Index] = Finish(First + Index * 3);
        Context->UpdateSubresource(Result.Resource, 0, &Area, Pixels, (UINT)Width * 4, 0);
    }
    Context->Release();
    Device->Release();
    HeapFree(GetProcessHeap(), 0, First);
    return Success;
}

/* The shader that draws every window puts the filtered picture and then its tint inside the same rounded shape */
BOOL
DwmGlassDraw(DwmGpuTexture &Canvas, const RECT &Clip, const DwmGpuConstants &Data, ID3D11ShaderResourceView *Source)
{
    FLOAT Width = Data.Rectangle[2] - Data.Rectangle[0], Height = Data.Rectangle[3] - Data.Rectangle[1];
    FLOAT Tint = Source != NULL ? Data.Brush[3] : 1.0f;
    DwmGpuConstants Layer = {};
    BYTE Pixel[4];

    memcpy(Layer.Rectangle, Data.Rectangle, sizeof(Layer.Rectangle));
    Layer.SourceSize[0] = Layer.CaptureRect[2] = Width;
    Layer.SourceSize[1] = Layer.CaptureRect[3] = Height;
    Layer.CaptureRect[0] = Data.Rectangle[0];
    Layer.CaptureRect[1] = Data.Rectangle[1];
    Layer.SourceSize[2] = Data.SourceSize[2] * Data.Extra[3];
    Layer.SourceSize[3] = Data.SourceSize[3];
    if (Source != NULL && Data.CaptureRect[2] > 0 && Data.CaptureRect[3] > 0)
    {
        DwmGpuConstants Picture = Layer;

        Picture.SourceOrigin[0] = Data.Rectangle[0] - Data.CaptureRect[0];
        Picture.SourceOrigin[1] = Data.Rectangle[1] - Data.CaptureRect[1];
        Picture.SourceOrigin[2] = 1.0f / (Data.CaptureRect[2] * Data.SampleExtent[0]);
        Picture.SourceOrigin[3] = 1.0f / (Data.CaptureRect[3] * Data.SampleExtent[1]);
        if (!DwmGpuInternalDraw(Canvas, DwmShaderWindow, Clip, Picture, Source, NULL, TRUE, TRUE))
            return FALSE;
    }
    if (Tint <= 0.0f)
        return TRUE;
    for (ULONG Channel = 0; Channel < 3; ++Channel)
        Pixel[Channel] = (BYTE)(min(max(Data.Brush[2 - Channel], 0.0f), 1.0f) * 255.0f + 0.5f);
    Pixel[3] = 255;
    if (g_Tint.Resource == NULL || g_TintColor != *(const ULONG *)Pixel)
    {
        if (!DwmGpuInternalCreateTexture(g_Tint, 1, 1, FALSE, Pixel, 4))
            return FALSE;
        g_TintColor = *(const ULONG *)Pixel;
    }
    Layer.SourceSize[2] *= Tint;
    return DwmGpuInternalDraw(Canvas, DwmShaderWindow, Clip, Layer, g_Tint.View, NULL, TRUE, TRUE);
}

/* The first glass of a session is looked at before and after it is drawn */
void
DwmGlassProbeBegin(DwmGpuTexture &Canvas, const RECT &Band)
{
    LONG Width = Band.right - Band.left, Height = Band.bottom - Band.top;
    ID3D11Device *Device = NULL;
    ID3D11DeviceContext *Context = NULL;

    g_ProbePending = FALSE;
    if (DwmGlassPlain || g_ProbePasses >= GLASS_PROBES || g_ProbeTries >= GLASS_PROBE_TRIES ||
        Canvas.Format != DXGI_FORMAT_B8G8R8A8_UNORM || Width < 2 * GLASS_PROBE_SIZE || Height < 4 * GLASS_PROBE_SIZE)
        return;
    ++g_ProbeTries;
    Canvas.Resource->GetDevice(&Device);
    Device->GetImmediateContext(&Context);
    if (g_ProbeStaging == NULL)
        g_ProbeStaging = CreateStaging(Device, GLASS_PROBE_SIZE * GLASS_PROBES, GLASS_PROBE_SIZE * 2);
    if (g_ProbeStaging != NULL)
    {
        for (LONG Index = 0; Index < GLASS_PROBES; ++Index)
        {
            LONG Left = Band.left + (Width - GLASS_PROBE_SIZE) / 4;
            LONG Top = Band.top + (Height - GLASS_PROBE_SIZE) * (2 * Index + 1) / (2 * GLASS_PROBES);

            SetRect(&g_Probe[Index], Left, Top, Left + GLASS_PROBE_SIZE, Top + GLASS_PROBE_SIZE);
            if (!DwmGpuInternalDrawsWhole(g_Probe[Index]))
                break;
            CopyRegion(Context, g_ProbeStaging, Index * GLASS_PROBE_SIZE, 0, Canvas, g_Probe[Index]);
            g_ProbePending = Index == GLASS_PROBES - 1;
        }
    }
    Context->Release();
    Device->Release();
}

void
DwmGlassProbeEnd(DwmGpuTexture &Canvas, const FLOAT Tint[4], BOOL Blurred)
{
    ID3D11Device *Device = NULL;
    ID3D11DeviceContext *Context = NULL;
    D3D11_MAPPED_SUBRESOURCE Map = {};
    BOOL Lost = FALSE, Seen = FALSE;

    if (!g_ProbePending)
        return;
    g_ProbePending = FALSE;
    Canvas.Resource->GetDevice(&Device);
    Device->GetImmediateContext(&Context);
    for (LONG Index = 0; Index < GLASS_PROBES; ++Index)
        CopyRegion(Context, g_ProbeStaging, Index * GLASS_PROBE_SIZE, GLASS_PROBE_SIZE, Canvas, g_Probe[Index]);
    if (SUCCEEDED(Context->Map(g_ProbeStaging, 0, D3D11_MAP_READ, 0, &Map)))
    {
        for (LONG Index = 0; Index < GLASS_PROBES; ++Index)
        {
            FLOAT Before[3], After[3], DetailBefore, DetailAfter, Expected = 0, Change = 0;

            Measure(Map, Index * GLASS_PROBE_SIZE, 0, Before, &DetailBefore);
            Measure(Map, Index * GLASS_PROBE_SIZE, GLASS_PROBE_SIZE, After, &DetailAfter);
            for (ULONG Channel = 0; Channel < 3; ++Channel)
            {
                Expected += fabsf(Tint[2 - Channel] * 255.0f - Before[Channel]) * Tint[3];
                Change += fabsf(After[Channel] - Before[Channel]);
            }
            if (Expected > 30.0f)
            {
                Seen = TRUE;
                Lost = Lost || Change < 3.0f;
            }
            if (Blurred && DetailBefore > 5.0f)
            {
                Seen = TRUE;
                Lost = Lost || DetailAfter > 0.3f * DetailBefore;
            }
        }
        Context->Unmap(g_ProbeStaging, 0);
    }
    Context->Release();
    Device->Release();
    if (Lost)
    {
        DWORD Value = 1;

        DwmGlassPlain = TRUE;
        DwmGpuInternalDropBlurs();
        InterlockedExchange(&DwmGlassChanged, TRUE);
        RegSetKeyValueW(HKEY_CURRENT_USER, DWM_COMPOSITION_INFO_KEY, L"PlainGlass", REG_DWORD, &Value, sizeof(Value));
    }
    else if (Seen)
        ++g_ProbePasses;
}

void
DwmGlassResetResources(void)
{
    if (g_Staging != NULL)
        g_Staging->Release();
    if (g_ProbeStaging != NULL)
        g_ProbeStaging->Release();
    g_Staging = g_ProbeStaging = NULL;
    g_StagingWidth = g_StagingHeight = 0;
    g_Tint.Reset();
    g_ProbePending = FALSE;
}
