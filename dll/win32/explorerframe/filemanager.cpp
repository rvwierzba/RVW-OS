/*
 * PROJECT:     RVW OS Explorer Frame
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Open the folders in the file manager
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

/* The address that the file manager gives to a folder: a path, or "shell:" and its name when it is not on a disk */
static HRESULT
GetFolderAddress(PCIDLIST_ABSOLUTE Folder, PWSTR Address, DWORD Length)
{
    CComHeapPtr<WCHAR> Name;
    HRESULT hr;

    if (IsFolder(Folder, CSIDL_BITBUCKET))
        return StringCchCopyW(Address, Length, L"recycle:");
    if (ILIsEmpty(Folder))
        return SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, SHGFP_TYPE_CURRENT, Address);
    if (SHGetPathFromIDListEx(Folder, Address, Length, GPFIDL_DEFAULT) &&
        GetFileAttributesW(Address) != INVALID_FILE_ATTRIBUTES)
    {
        return S_OK;
    }
    hr = SHGetNameFromIDList(Folder, SIGDN_DESKTOPABSOLUTEPARSING, &Name);
    return FAILED(hr) ? hr : StringCchPrintfW(Address, Length, L"shell:%s", (PWSTR)Name);
}

/* A backslash before the closing quotation mark would be taken as part of the text */
static HRESULT
AddArgument(PWSTR Command, SIZE_T Length, PCWSTR Text)
{
    SIZE_T Count = wcslen(Text);

    return StringCchPrintfW(Command + wcslen(Command), Length - wcslen(Command), L" \"%s%s\"", Text,
                            Count && Text[Count - 1] == L'\\' ? L"\\" : L"");
}

static HRESULT
AddFolder(PWSTR Command, SIZE_T Length, PCIDLIST_ABSOLUTE Folder)
{
    CComHeapPtr<WCHAR> Address;
    HRESULT hr;

    if (!Address.Allocate(MAX_LONG_PATH))
        return E_OUTOFMEMORY;
    hr = GetFolderAddress(Folder, Address, MAX_LONG_PATH);
    return FAILED(hr) ? hr : AddArgument(Command, Length, Address);
}

static HRESULT
AddFolderAndItem(PWSTR Command, SIZE_T Length, PCIDLIST_ABSOLUTE Item)
{
    CComHeapPtr<ITEMIDLIST_ABSOLUTE> Parent;
    HRESULT hr;

    Parent.Attach(ILClone(Item));
    if (!Parent || !ILRemoveLastID(Parent))
        return E_OUTOFMEMORY;
    hr = AddFolder(Command, Length, Parent);
    if (SUCCEEDED(hr))
        hr = StringCchCatW(Command, Length, L" --select");
    return FAILED(hr) ? hr : AddFolder(Command, Length, Item);
}

HRESULT
FileManager_Open(PCIDLIST_ABSOLUTE Folder, BOOL Select)
{
    CComHeapPtr<WCHAR> Command;
    PROCESS_INFORMATION Process;
    STARTUPINFOW Startup = { sizeof(Startup) };
    WCHAR Program[MAX_PATH];
    HRESULT hr;

    if (!Command.Allocate(MAX_LONG_PATH))
        return E_OUTOFMEMORY;
    if (!ExpandEnvironmentStringsW(FILE_MANAGER, Program, _countof(Program)))
        return HRESULT_FROM_WIN32(GetLastError());
    hr = StringCchPrintfW(Command, MAX_LONG_PATH, L"\"%s\"", Program);
    if (SUCCEEDED(hr) && Folder)
    {
        hr = Select && ILGetNext(Folder) ? AddFolderAndItem(Command, MAX_LONG_PATH, Folder)
                                         : AddFolder(Command, MAX_LONG_PATH, Folder);
    }
    if (FAILED(hr))
        return hr;

    AllowSetForegroundWindow(ASFW_ANY);
    if (!CreateProcessW(Program, Command, NULL, NULL, FALSE, 0, NULL, NULL, &Startup, &Process))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        ERR("Could not start %S: 0x%08lx\n", Program, hr);
        return hr;
    }
    AllowSetForegroundWindow(Process.dwProcessId);
    CloseHandle(Process.hThread);
    CloseHandle(Process.hProcess);
    return S_OK;
}
