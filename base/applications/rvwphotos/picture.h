/*
 * PROJECT:     RVW OS Photos
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     A picture in memory: reading, turning, drawing and saving
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>

struct PICTURE
{
    int Width = 0;
    int Height = 0;
    std::vector<DWORD> Pixels; /* Premultiplied, top line first */
};

struct FRAMES
{
    std::vector<PICTURE> Pictures;
    std::vector<UINT> Delays; /* Milliseconds; empty for a still picture */
};

extern const PCWSTR PictureTypes[];

bool IsPicture(PCWSTR Path);
bool ReadPicture(const std::wstring &Path, FRAMES &Frames);
void TurnPicture(PICTURE &Picture, bool Right);
bool SaveTurned(const std::wstring &Path, int Turns);
/* Left and Top are the place of the view in the scaled picture */
void DrawView(const PICTURE &Picture, double Scale, double Left, double Top, DWORD *Target, int Width, int Height);
HGLOBAL PictureToDib(const PICTURE &Picture);
