/*
 * PROJECT:     RVW OS Explorer Frame
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Open the folders of the disk in the file manager
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "precomp.h"
#include <knownfolders.h>
#include "filemanager.h"

#define FILE_MANAGER    L"%SystemRoot%\\Orbit\\Orbit.exe"
#define MAX_LONG_PATH   0x7FFF

static BOOL
IsFolder(PCIDLIST_ABSOLUTE Folder, INT Csidl)
{
    CComHeapPtr<ITEMIDLIST_ABSOLUTE> Special;

    return SUCCEEDED(SHGetSpecialFolderLocation(NULL, Csidl, &Special)) && ILIsEqual(Folder, Special);
}

static BOOL
GetFolderPath(PCIDLIST_ABSOLUTE Folder, PWSTR Path, DWORD Length)
{
    if (IsFolder(Folder, CSIDL_BITBUCKET))
        return SUCCEEDED(StringCchCopyW(Path, Length, L"recycle:"));
    if (IsFolder(Folder, CSIDL_DRIVES))
    {
        DWORD Count = GetEnvironmentVariableW(L"SystemDrive", Path, Length);

        return Count && Count < Length && SUCCEEDED(StringCchCatW(Path, Length, L"\\"));
    }
    if (ILIsEmpty(Folder))
        return SHGetSpecialFolderPathW(NULL, Path, CSIDL_DESKTOPDIRECTORY, FALSE);
    return SHGetPathFromIDListEx(Folder, Path, Length, GPFIDL_DEFAULT) && *Path;
}

/* A backslash before the closing quotation mark would be taken as part of the text */
static HRESULT
AddArgument(PWSTR Command, SIZE_T Length, PCWSTR Text)
{
    SIZE_T Count = wcslen(Text);

    return StringCchPrintfW(Command + wcslen(Command), Length - wcslen(Command), L" \"%s%s\"", Text,
                            Count && Text[Count - 1] == L'\\' ? L"\\" : L"");
}

BOOL
FileManager_Open(PCIDLIST_ABSOLUTE Folder, BOOL Select)
{
    CComHeapPtr<WCHAR> Path, Command;
    CComHeapPtr<ITEMIDLIST_ABSOLUTE> Parent;
    PROCESS_INFORMATION Process;
    STARTUPINFOW Startup = { sizeof(Startup) };
    WCHAR Program[MAX_PATH];
    DWORD Attributes;

    if (!ExpandEnvironmentStringsW(FILE_MANAGER, Program, _countof(Program)) ||
        GetFileAttributesW(Program) == INVALID_FILE_ATTRIBUTES ||
        !Path.Allocate(MAX_LONG_PATH) || !Command.Allocate(MAX_LONG_PATH) ||
        FAILED(StringCchPrintfW(Command, MAX_LONG_PATH, L"\"%s\"", Program)))
    {
        return FALSE;
    }

    if (Folder)
    {
        if (!GetFolderPath(Folder, Path, MAX_LONG_PATH))
            return FALSE;
        Attributes = wcscmp(Path, L"recycle:") ? GetFileAttributesW(Path) : FILE_ATTRIBUTE_DIRECTORY;
        if (Attributes == INVALID_FILE_ATTRIBUTES)
            return FALSE;
        if (Select && ILGetNext(Folder))
        {
            CComHeapPtr<WCHAR> ParentPath;

            Parent.Attach(ILClone(Folder));
            if (!ParentPath.Allocate(MAX_LONG_PATH) || !Parent || !ILRemoveLastID(Parent) ||
                !GetFolderPath(Parent, ParentPath, MAX_LONG_PATH) ||
                FAILED(AddArgument(Command, MAX_LONG_PATH, ParentPath)) ||
                FAILED(StringCchCatW(Command, MAX_LONG_PATH, L" --select")) ||
                FAILED(AddArgument(Command, MAX_LONG_PATH, Path)))
            {
                return FALSE;
            }
        }
        else if (!(Attributes & FILE_ATTRIBUTE_DIRECTORY) || FAILED(AddArgument(Command, MAX_LONG_PATH, Path)))
        {
            return FALSE;
        }
    }

    AllowSetForegroundWindow(ASFW_ANY);
    if (!CreateProcessW(Program, Command, NULL, NULL, FALSE, 0, NULL, NULL, &Startup, &Process))
        return FALSE;
    AllowSetForegroundWindow(Process.dwProcessId);
    CloseHandle(Process.hThread);
    CloseHandle(Process.hProcess);
    return TRUE;
}
