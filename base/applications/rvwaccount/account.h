/*
 * PROJECT:     RVW OS account
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Shared declarations of the optional Google account
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <lm.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <wininet.h>

#include <algorithm>
#include <string>

#include "resource.h"

struct PROFILE
{
    std::wstring Id;
    std::wstring Name;
    std::wstring Email;
    std::string Picture;
};

/* google.cpp */
bool SignIn(HANDLE Cancel, PROFILE &Profile);
bool Fetch(const std::string &Url, const std::string &Post, std::string &Answer);

/* picture.cpp */
bool SavePicture(const std::string &Image, const std::wstring &Path);

/* drive.cpp */
bool IsDriveAvailable();
bool IsDriveConnected();
bool ConnectDrive(HANDLE Cancel);
int MountDrive();
void OpenDrive();
void DisconnectDrive();
