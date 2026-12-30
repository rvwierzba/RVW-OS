/*
 * PROJECT:     RVW OS Explorer Frame
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Open the folders of the disk in the file manager
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

/* FALSE when the folder is not on a disk, such as the Control Panel, or the file manager is not installed */
BOOL FileManager_Open(PCIDLIST_ABSOLUTE Folder, BOOL Select);
