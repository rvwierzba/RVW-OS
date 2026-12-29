/*
 * PROJECT:     RVW OS account
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The Google Drive program of Google, and the end of the disk that version 1.0.1 had in its place
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "account.h"

/* Google keeps here the path of the version in use; its updates change it */
#define DRIVE_UNINSTALL L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{6BBAE539-2232-434A-A4E5-9A33560C6283}"

static std::wstring
DriveProgram()
{
    WCHAR Path[MAX_PATH];
    DWORD Size = sizeof(Path);

    if (RegGetValueW(HKEY_LOCAL_MACHINE, DRIVE_UNINSTALL, L"InstallLocation", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, Path,
                     &Size) != ERROR_SUCCESS || !PathFileExistsW(Path))
        return std::wstring();
    return Path;
}

bool
IsDriveInstalled()
{
    return !DriveProgram().empty();
}

void
OpenDrive()
{
    const std::wstring Program = DriveProgram();

    if (!Program.empty())
        ShellExecuteW(NULL, L"open", Program.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

/* Version 1.0.1 mounted the disk with rclone. Its key to the files must not stay behind */
void
ForgetOldDrive()
{
    WCHAR Path[MAX_PATH + 1] = {};
    SHFILEOPSTRUCTW Operation = { NULL, FO_DELETE, Path, NULL, FOF_NO_UI };

    RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"RVW OS Drive");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\RVW OS\\Account\\Drive");
    if (ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\RVW OS\\Drive", Path, MAX_PATH) && Path[0] != L'%' && PathIsDirectoryW(Path))
        SHFileOperationW(&Operation);
}
