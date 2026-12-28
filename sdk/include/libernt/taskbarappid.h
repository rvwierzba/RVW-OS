/*
 * PROJECT:     RVW OS headers
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Section where shcore publishes the explicit AppUserModelID of a process to the taskbar
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

#define TASKBAR_APPID_SECTION L"Local\\RVWOS.AppUserModelID.%lu"
#define TASKBAR_APPID_CHARS 128
