/*
 * PROJECT:     RVW OS Explorer Frame
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Open the folders in the file manager
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

HRESULT FileManager_Open(PCIDLIST_ABSOLUTE Folder, BOOL Select);
BOOL FileManager_IsUnasked(VOID);
