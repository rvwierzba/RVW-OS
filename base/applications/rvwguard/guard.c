/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Background guard: signature updates, new files in Downloads and Desktop, removable drives, scheduled scans
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "rvwguard.h"
#include <wininet.h>

#define MAX_PENDING 64

typedef struct _WATCH
{
    WCHAR Folder[MAX_PATH];
    PCWSTR Option;
} WATCH, *PWATCH;

static CRITICAL_SECTION Lock;
static WCHAR Pending[MAX_PENDING][MAX_PATH];
static ULONG PendingCount;
static ULONGLONG LastChange;
static WATCH Watches[2];
static volatile LONG Drives;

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
            if (GuardOption(Watch->Option) && Change->Action != FILE_ACTION_REMOVED && Change->Action != FILE_ACTION_RENAMED_OLD_NAME)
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

static VOID
AddDisguised(_In_reads_(Count) PCWSTR const *Paths, _In_ ULONG Count, _Inout_ PSCAN_RESULT Result)
{
    for (ULONG i = 0; i < Count; i++)
    {
        PFOUND_ITEM Item = &Result->Items[Result->Found];

        if (Result->Found >= MAX_FOUND || !GuardIsDisguised(Paths[i]) || GuardIsExcluded(Paths[i]) || !PathFileExistsW(Paths[i]))
            continue;
        StringCchCopyW(Item->Path, ARRAYSIZE(Item->Path), Paths[i]);
        StringCchCopyW(Item->Threat, ARRAYSIZE(Item->Threat), THREAT_DISGUISED);
        Item->Moved = FALSE;
        Result->Found++;
    }
}

static BOOL
ScanAndTell(_In_reads_(Count) PCWSTR const *Paths, _In_ ULONG Count, _In_ BOOL NewFiles)
{
    PSCAN_RESULT Copy;
    static SCAN_RESULT Result;
    HANDLE Thread;

    if (!GuardScan(Paths, Count, TRUE, NULL, NULL, &Result))
        return FALSE;
    if (NewFiles)
    {
        for (ULONG i = 0; !Result.Found && i < Count; i++)
            GuardMarkClean(Paths[i]);
        AddDisguised(Paths, Count, &Result);
    }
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
        for (ULONG i = 0; i < PendingCount; i++)
        {
            /* Writing the mark is a change of the file too */
            if (GuardIsMarkedClean(Pending[i]))
                continue;
            StringCchCopyW(Files[Count], MAX_PATH, Pending[i]);
            Paths[Count] = Files[Count];
            Count++;
        }
        PendingCount = 0;
    }
    LeaveCriticalSection(&Lock);
    if (Count)
        ScanAndTell(Paths, Count, TRUE);
}

VOID
GuardQueueDrive(_In_ WCHAR Drive)
{
    if (Drive >= L'A' && Drive <= L'Z')
        InterlockedOr(&Drives, 1L << (Drive - L'A'));
}

static VOID
ScanDrives(VOID)
{
    const LONG New = InterlockedExchange(&Drives, 0);

    for (WCHAR Drive = L'A'; New && Drive <= L'Z'; Drive++)
    {
        const WCHAR Root[] = { Drive, L':', L'\\', UNICODE_NULL };
        PCWSTR Path = Root;

        if ((New & (1L << (Drive - L'A'))) && GuardOption(OPTION_REMOVABLE) && GetDriveTypeW(Root) == DRIVE_REMOVABLE)
            ScanAndTell(&Path, 1, FALSE);
    }
}

static VOID
ScanOnSchedule(_In_ ULONGLONG Now)
{
    static const ULONGLONG Periods[] = { 0, DAYS(1), DAYS(7), DAYS(30) };
    static WCHAR Areas[MAX_AREA_PATHS][MAX_PATH];
    const DWORD Schedule = min(GuardOption(OPTION_SCHEDULE), ScheduleMonthly);
    const ULONGLONG Start = max(GuardReadTime(VALUE_WEEK_START), GuardReadTime(VALUE_LAST_SCAN));
    PCWSTR Paths[MAX_AREA_PATHS];
    ULONG Count;

    if (!Start)
    {
        GuardWriteTime(VALUE_WEEK_START, Now);
        return;
    }
    if (Schedule == ScheduleNever || Now - Start <= Periods[Schedule])
        return;
    GuardWriteTime(VALUE_WEEK_START, Now);
    Count = GuardArea(GuardOption(OPTION_SCHEDULED), Areas);
    for (ULONG i = 0; i < Count; i++)
        Paths[i] = Areas[i];
    if (Count && ScanAndTell(Paths, Count, FALSE))
        GuardWriteTime(VALUE_LAST_SCAN, GuardNow());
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
    static const PCWSTR Options[] = { OPTION_DOWNLOADS, OPTION_DESKTOP };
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
        Watches[i].Option = Options[i];
        CoTaskMemFree(Path);
        Thread = CreateThread(NULL, 0, WatchThread, &Watches[i], 0, NULL);
        if (Thread)
            CloseHandle(Thread);
    }

    StartTray();
    for (;; Sleep(1000))
    {
        ULONGLONG Now = GuardNow();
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
        ScanDrives();
        if (Now >= NextEngine && Now - GuardReadTime(VALUE_LAST_ENGINE) > DAYS(3))
        {
            NextEngine = Now + HOURS(1);
            if (InternetGetConnectedState(&Flags, 0))
                GuardUpdateEngine();
            continue;
        }
        ScanOnSchedule(Now);
    }
}
