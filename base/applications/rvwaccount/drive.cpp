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

static void
DeleteFolder(PCWSTR Folder)
{
    WCHAR Path[MAX_PATH + 1] = {};
    SHFILEOPSTRUCTW Operation = { NULL, FO_DELETE, Path, NULL, FOF_NO_UI };

    if (ExpandEnvironmentStringsW(Folder, Path, MAX_PATH) && Path[0] != L'%' && PathIsDirectoryW(Path))
        SHFileOperationW(&Operation);
}

static void
UninstallFileSystem()
{
    HKEY Programs;
    WCHAR Product[64], Name[64], Command[128];

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0,
                      KEY_READ | KEY_WOW64_32KEY, &Programs) != ERROR_SUCCESS)
        return;
    for (DWORD Index = 0, Size = ARRAYSIZE(Product);; Index++, Size = ARRAYSIZE(Product))
    {
        const LONG Error = RegEnumKeyExW(Programs, Index, Product, &Size, NULL, NULL, NULL, NULL);
        DWORD NameSize = sizeof(Name);
        STARTUPINFOW Startup = { sizeof(Startup) };
        PROCESS_INFORMATION Process;

        if (Error == ERROR_NO_MORE_ITEMS)
            break;
        if (Error != ERROR_SUCCESS || Product[0] != L'{' ||
            RegGetValueW(Programs, Product, L"DisplayName", RRF_RT_REG_SZ, NULL, Name, &NameSize) != ERROR_SUCCESS ||
            wcsncmp(Name, L"WinFsp", 6))
            continue;
        StringCchPrintfW(Command, ARRAYSIZE(Command), L"msiexec.exe /x %s /qn /norestart", Product);
        if (CreateProcessW(NULL, Command, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &Startup, &Process))
        {
            WaitForSingleObject(Process.hProcess, INFINITE);
            CloseHandle(Process.hThread);
            CloseHandle(Process.hProcess);
        }
        break;
    }
    RegCloseKey(Programs);
}

/* Up to 1.0.2 the disk was made with rclone and WinFsp. Neither they nor their key to the files must stay behind */
void
ForgetOldDrive()
{
    WCHAR Folder[MAX_PATH];

    RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"RVW OS Drive");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\RVW OS\\Account\\Drive");
    DeleteFolder(L"%LOCALAPPDATA%\\RVW OS\\Drive");

    /* The update empties this folder; while it is there, the file system is the one that RVW OS installed */
    if (ExpandEnvironmentStringsW(L"%SystemRoot%\\CloudDrive", Folder, ARRAYSIZE(Folder)) && PathIsDirectoryW(Folder))
    {
        UninstallFileSystem();
        DeleteFolder(Folder);
    }
}
