/*
 * PROJECT:     RVW OS Setup
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Keeps the desktop free of the shortcuts that installers put there on their own
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "libernt.h"
#include <shlobj.h>
#include "desklinks.h"

static BOOL
LinkPath(
    _In_ INT Folder,
    _In_ PCWSTR Name,
    _Out_writes_(MAX_PATH) PWSTR Path)
{
    return SHGetSpecialFolderPathW(NULL, Path, Folder, FALSE) &&
           SUCCEEDED(StringCchCatW(Path, MAX_PATH, L"\\")) &&
           SUCCEEDED(StringCchCatW(Path, MAX_PATH, Name));
}

VOID
RememberDesktopLinks(
    _Out_ PDESKTOP_LINKS Links,
    _In_ INT Folder)
{
    WCHAR Path[MAX_PATH];
    WIN32_FIND_DATAW Data;
    HANDLE Find;

    Links->Folder = Folder;
    Links->Count = 0;
    Links->Complete = FALSE;
    if (!LinkPath(Folder, L"*.lnk", Path))
        return;
    Find = FindFirstFileW(Path, &Data);
    if (Find == INVALID_HANDLE_VALUE)
    {
        Links->Complete = GetLastError() == ERROR_FILE_NOT_FOUND;
        return;
    }
    do
    {
        if (Links->Count == ARRAYSIZE(Links->Names))
        {
            FindClose(Find);
            return;
        }
        StringCchCopyW(Links->Names[Links->Count++], MAX_PATH, Data.cFileName);
    } while (FindNextFileW(Find, &Data));
    FindClose(Find);
    Links->Complete = TRUE;
}

/* The programs that come with RVW OS */
static BOOL
IsOwnLink(
    _In_ PCWSTR Name)
{
    static const PCWSTR Names[] = { L"Firefox", L"Mozilla Firefox", L"MPC-HC", L"MPC-HC x64", L"ONLYOFFICE", L"Google Drive" };
    ULONG Index;

    for (Index = 0; Index < ARRAYSIZE(Names); Index++)
    {
        SIZE_T Length = wcslen(Names[Index]);

        if (!_wcsnicmp(Name, Names[Index], Length) && !_wcsicmp(Name + Length, L".lnk"))
            return TRUE;
    }
    return FALSE;
}

/* The programs are in the Dock and in the Start menu. A shortcut that was already on the desktop stays there.
 * With OwnOnly the user can be at work meanwhile, and a shortcut of another program can be his */
VOID
RemoveNewDesktopLinks(
    _In_ const DESKTOP_LINKS *Links,
    _In_ BOOL OwnOnly)
{
    WCHAR Path[MAX_PATH];
    WIN32_FIND_DATAW Data;
    HANDLE Find;
    ULONG Index;

    if (!Links->Complete || !LinkPath(Links->Folder, L"*.lnk", Path))
        return;
    Find = FindFirstFileW(Path, &Data);
    if (Find == INVALID_HANDLE_VALUE)
        return;
    do
    {
        for (Index = 0; Index < Links->Count && _wcsicmp(Links->Names[Index], Data.cFileName); Index++);
        if (Index == Links->Count && (!OwnOnly || IsOwnLink(Data.cFileName)) && LinkPath(Links->Folder, Data.cFileName, Path) &&
            DeleteFileW(Path))
        {
            SHChangeNotify(SHCNE_DELETE, SHCNF_PATHW, Path, NULL);
        }
    } while (FindNextFileW(Find, &Data));
    FindClose(Find);
}
