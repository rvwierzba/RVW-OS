/*
 * PROJECT:     LiberNT Desktop Window Manager
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     Glass for display drivers that do not draw the backdrop shader
 * COPYRIGHT:   Copyright 2026 Rafa Wierzba <rafaelwierzba@gmail.com>
 */

#pragma once

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The driver lost the glass once: the processor filters it from then on */
extern BOOL DwmGlassPlain;
/* The next frame has to draw everything again */
extern LONG DwmGlassChanged;

#ifdef __cplusplus
}

#include "gpud3d_internal.h"

BOOL DwmGlassFilter(const DwmGpuTexture &Canvas, const RECT &Bounds, ULONG Radius, ULONG Scale, LONG Width, LONG Height,
                    DwmGpuTexture &Result);
BOOL DwmGlassDraw(DwmGpuTexture &Canvas, const RECT &Clip, const DwmGpuConstants &Data, ID3D11ShaderResourceView *Source);
/* Side is 1 under light text, 2 under dark text and 0 where the glass has no tint */
void DwmGlassSetTone(ULONG Saturation, ULONG Side);
void DwmGlassProbeBegin(DwmGpuTexture &Canvas, const RECT &Band);
void DwmGlassProbeEnd(DwmGpuTexture &Canvas, const FLOAT Tint[4], BOOL Blurred);
void DwmGlassResetResources(void);
#endif
