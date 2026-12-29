/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Background guard: signature updates, new files in Downloads and Desktop, weekly scan
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "rvwguard.h"
#include <wininet.h>

#define MAX_PENDING 64

typedef struct _WATCH
{
    WCHAR Folder[MAX_PATH];
} WATCH, *PWATCH;

static CRITICAL_SECTION Lock;
static WCHAR Pending[MAX_PENDING][MAX_PATH];
static ULONG PendingCount;
static ULONGLONG LastChange;
static WATCH Watches[2];

/* Browsers rename these to the final name when the download ends, and that change is seen too */
static BOOL
IsPartial(_In_ PCWSTR Path)
{
    static const PCWSTR Extensions[] = { L".part", L".crdownload", L".partial", L".download", L".tmp", L".quarantine" };
    PCWSTR Extension = PathFindExtensionW(Path);

    for (ULONG i = 0; i < ARRAYSIZE(Extensions); i++)
    {
        if (!lstrcmpiW(Extension, Extensions[i]))
            return TRUE;
    }
    return FALSE;
}

static VOID
AddPending(_In_ PCWSTR Path)
{
    DWORD Attributes = GetFileAttributesW(Path);
    ULONG i;

    if (Attributes == INVALID_FILE_ATTRIBUTES || (Attributes & FILE_ATTRIBUTE_DIRECTORY) || IsPartial(Path))
        return;
    EnterCriticalSection(&Lock);
    for (i = 0; i < PendingCount && lstrcmpiW(Pending[i], Path); i++);
    if (i == PendingCount && PendingCount < MAX_PENDING)
        StringCchCopyW(Pending[PendingCount++], MAX_PATH, Path);
    LastChange = GetTickCount64();
    LeaveCriticalSection(&Lock);
}

static DWORD WINAPI
WatchThread(_In_ PVOID Parameter)
{
    PWATCH Watch = Parameter;
    HANDLE Folder = CreateFileW(Watch->Folder, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    DWORD Buffer[8192], Size;

    if (Folder == INVALID_HANDLE_VALUE)
        return GetLastError();
    while (ReadDirectoryChangesW(Folder, Buffer, sizeof(Buffer), TRUE,
                                 FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE, &Size, NULL, NULL))
    {
        PFILE_NOTIFY_INFORMATION Change = (PFILE_NOTIFY_INFORMATION)Buffer;

        while (Size)
        {
            if (Change->Action != FILE_ACTION_REMOVED && Change->Action != FILE_ACTION_RENAMED_OLD_NAME)
            {
                WCHAR Path[MAX_PATH];

                if (SUCCEEDED(StringCchPrintfW(Path, ARRAYSIZE(Path), L"%s\\%.*s", Watch->Folder,
                                               (INT)(Change->FileNameLength / sizeof(WCHAR)), Change->FileName)))
                    AddPending(Path);
            }
            if (!Change->NextEntryOffset)
                break;
            Change = (PFILE_NOTIFY_INFORMATION)((PBYTE)Change + Change->NextEntryOffset);
        }
    }
    CloseHandle(Folder);
    return ERROR_SUCCESS;
}

static DWORD WINAPI
FoundThread(_In_ PVOID Parameter)
{
    ShowFound(NULL, Parameter);
    HeapFree(GetProcessHeap(), 0, Parameter);
    return 0;
}

static BOOL
ScanAndTell(_In_reads_(Count) PCWSTR const *Paths, _In_ ULONG Count)
{
    PSCAN_RESULT Copy;
    SCAN_RESULT Result;
    HANDLE Thread;

    if (!GuardScan(Paths, Count, TRUE, NULL, &Result))
        return FALSE;
    if (!Result.Found)
        return TRUE;
    Copy = HeapAlloc(GetProcessHeap(), 0, sizeof(*Copy));
    if (!Copy)
        return TRUE;
    *Copy = Result;
    Thread = CreateThread(NULL, 0, FoundThread, Copy, 0, NULL);
    if (Thread)
        CloseHandle(Thread);
    else
        HeapFree(GetProcessHeap(), 0, Copy);
    return TRUE;
}

static VOID
ScanPending(VOID)
{
    static WCHAR Files[MAX_PENDING][MAX_PATH];
    PCWSTR Paths[MAX_PENDING];
    ULONG Count = 0;

    EnterCriticalSection(&Lock);
    if (PendingCount && GetTickCount64() - LastChange >= 3000)
    {
        for (; Count < PendingCount; Count++)
        {
            StringCchCopyW(Files[Count], MAX_PATH, Pending[Count]);
            Paths[Count] = Files[Count];
        }
        PendingCount = 0;
    }
    LeaveCriticalSection(&Lock);
    if (Count)
        ScanAndTell(Paths, Count);
}

/* The CD runs from memory: nothing to keep there, and the signatures take 300 MB */
static BOOL
IsLiveSystem(VOID)
{
    WCHAR Windows[MAX_PATH];

    return GetSystemWindowsDirectoryW(Windows, ARRAYSIZE(Windows)) && (Windows[0] == L'X' || Windows[0] == L'x');
}

INT
RunGuard(VOID)
{
    static const GUID *const Folders[] = { &FOLDERID_Downloads, &FOLDERID_Desktop };
    HANDLE Mutex = CreateMutexW(NULL, TRUE, GUARD_MUTEX);
    ULONGLONG NextTry = 0, NextEngine = GuardNow() + SECONDS(300);

    if (!Mutex || GetLastError() == ERROR_ALREADY_EXISTS || IsLiveSystem() || !GuardDirectories())
        return 0;
    InitializeCriticalSection(&Lock);
    for (ULONG i = 0; i < ARRAYSIZE(Folders); i++)
    {
        PWSTR Path;
        HANDLE Thread;

        if (FAILED(SHGetKnownFolderPath(Folders[i], KF_FLAG_CREATE, NULL, &Path)))
            continue;
        StringCchCopyW(Watches[i].Folder, ARRAYSIZE(Watches[i].Folder), Path);
        CoTaskMemFree(Path);
        Thread = CreateThread(NULL, 0, WatchThread, &Watches[i], 0, NULL);
        if (Thread)
            CloseHandle(Thread);
    }

    StartTray();
    for (;; Sleep(1000))
    {
        ULONGLONG Now = GuardNow(), WeekStart;
        DWORD Flags;

        if (!GuardEnabled())
        {
            EnterCriticalSection(&Lock);
            PendingCount = 0;
            LeaveCriticalSection(&Lock);
            continue;
        }
        if (Now >= NextTry && (!GuardHasSignatures() || Now - GuardReadTime(VALUE_LAST_UPDATE) > HOURS(6)))
        {
            NextTry = Now + SECONDS(InternetGetConnectedState(&Flags, 0) && !GuardUpdate(NULL) ? 900 : 60);
            continue;
        }
        if (!GuardHasSignatures())
            continue;
        ScanPending();
        if (Now >= NextEngine && Now - GuardReadTime(VALUE_LAST_ENGINE) > DAYS(3))
        {
            NextEngine = Now + HOURS(1);
            if (InternetGetConnectedState(&Flags, 0))
                GuardUpdateEngine();
            continue;
        }

        WeekStart = max(GuardReadTime(VALUE_WEEK_START), GuardReadTime(VALUE_LAST_SCAN));
        if (!WeekStart)
        {
            GuardWriteTime(VALUE_WEEK_START, Now);
        }
        else if (Now - WeekStart > DAYS(7))
        {
            WCHAR Profile[MAX_PATH];
            PCWSTR Path = Profile;

            GuardWriteTime(VALUE_WEEK_START, Now);
            if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, Profile)) &&
                ScanAndTell(&Path, 1))
                GuardWriteTime(VALUE_LAST_SCAN, GuardNow());
        }
    }
}
