/*
 * PROJECT:     RVW OS Setup
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Keeps the desktop free of the shortcuts that installers put there on their own
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

typedef struct _DESKTOP_LINKS
{
    INT Folder;
    BOOL Complete;
    ULONG Count;
    WCHAR Names[128][MAX_PATH];
} DESKTOP_LINKS, *PDESKTOP_LINKS;

VOID RememberDesktopLinks(_Out_ PDESKTOP_LINKS Links, _In_ INT Folder);
VOID RemoveNewDesktopLinks(_In_ const DESKTOP_LINKS *Links, _In_ BOOL OwnOnly);
