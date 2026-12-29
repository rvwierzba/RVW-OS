/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Options, files left out of the scans, quarantine and history
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "rvwguard.h"

#define VALUE_EXCLUSIONS L"Exclusions"

DWORD
GuardOption(_In_ PCWSTR Name)
{
    static const struct
    {
        PCWSTR Name;
        DWORD Value;
    } Defaults[] =
    {
        { OPTION_DOWNLOADS, TRUE },
        { OPTION_DESKTOP, TRUE },
        { OPTION_REMOVABLE, TRUE },
        { OPTION_BEFORE_OPEN, TRUE },
        { OPTION_UNWANTED, TRUE },
        { OPTION_ASK, FALSE },
        { OPTION_SCHEDULE, ScheduleWeekly },
        { OPTION_SCHEDULED, AreaFiles },
    };
    DWORD Value = 0, Size = sizeof(Value);

    if (RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, Name, RRF_RT_REG_DWORD, NULL, &Value, &Size) == ERROR_SUCCESS)
        return Value;
    for (ULONG i = 0; i < ARRAYSIZE(Defaults); i++)
    {
        if (!wcscmp(Defaults[i].Name, Name))
            return Defaults[i].Value;
    }
    return 0;
}

VOID
GuardSetOption(_In_ PCWSTR Name, _In_ DWORD Value)
{
    RegSetKeyValueW(HKEY_CURRENT_USER, GUARD_KEY, Name, REG_DWORD, &Value, sizeof(Value));
}

/* The list as the registry keeps it, one string after the other; the caller frees it */
PWSTR
GuardExclusions(VOID)
{
    DWORD Size = 0;
    PWSTR List;

    if (RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_EXCLUSIONS, RRF_RT_REG_MULTI_SZ, NULL, NULL, &Size) != ERROR_SUCCESS)
        return NULL;
    List = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size + 2 * sizeof(WCHAR));
    if (List &&
        RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_EXCLUSIONS, RRF_RT_REG_MULTI_SZ, NULL, List, &Size) != ERROR_SUCCESS)
    {
        HeapFree(GetProcessHeap(), 0, List);
        List = NULL;
    }
    return List;
}

BOOL
GuardIsExcluded(_In_ PCWSTR Path)
{
    PWSTR List = GuardExclusions();
    BOOL Excluded = FALSE;

    for (PCWSTR Entry = List; Entry && *Entry && !Excluded; Entry += wcslen(Entry) + 1)
    {
        const SIZE_T Length = wcslen(Entry);

        Excluded = !_wcsnicmp(Entry, Path, Length) &&
                   (Path[Length] == UNICODE_NULL || Path[Length] == L'\\' || Entry[Length - 1] == L'\\');
    }
    if (List)
        HeapFree(GetProcessHeap(), 0, List);
    return Excluded;
}

VOID
GuardExclude(_In_ PCWSTR Path, _In_ BOOL Exclude)
{
    PWSTR List = GuardExclusions(), New, End;
    SIZE_T Length = wcslen(Path) + 2;

    for (PCWSTR Entry = List; Entry && *Entry; Entry += wcslen(Entry) + 1)
        Length += wcslen(Entry) + 1;
    New = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Length * sizeof(WCHAR));
    if (New)
    {
        End = New;
        for (PCWSTR Entry = List; Entry && *Entry; Entry += wcslen(Entry) + 1)
        {
            if (!_wcsicmp(Entry, Path))
                continue;
            wcscpy(End, Entry);
            End += wcslen(Entry) + 1;
        }
        if (Exclude)
        {
            wcscpy(End, Path);
            End += wcslen(Path) + 1;
        }
        RegSetKeyValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_EXCLUSIONS, REG_MULTI_SZ, New,
                        (DWORD)((End - New + 1) * sizeof(WCHAR)));
        HeapFree(GetProcessHeap(), 0, New);
    }
    if (List)
        HeapFree(GetProcessHeap(), 0, List);
}

/* These are guesses of the engine or programs that some people want, so the user decides */
BOOL
GuardIsDoubtful(_In_ PCWSTR Threat)
{
    return !wcsncmp(Threat, L"PUA.", 4) || !wcsncmp(Threat, L"Heuristics.", 11) || !wcsncmp(Threat, L"RVW.", 4);
}

VOID
GuardRecord(_In_ PCWSTR Threat, _In_ PCWSTR Path, _In_ PCWSTR Kept)
{
    WCHAR Entry[2 * MAX_PATH + 200], File[MAX_PATH];
    SYSTEMTIME Time;
    DWORD Written;
    HANDLE Log;

    GetLocalTime(&Time);
    if (FAILED(StringCchPrintfW(Entry, ARRAYSIZE(Entry), L"%04u-%02u-%02u %02u:%02u\t%s\t%s\t%s\r\n", Time.wYear, Time.wMonth,
                                Time.wDay, Time.wHour, Time.wMinute, Threat, Path, Kept)) ||
        !PathCombineW(File, GuardQuarantine(), L"log.txt"))
        return;
    Log = CreateFileW(File, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (Log == INVALID_HANDLE_VALUE)
        return;
    if (GetLastError() != ERROR_ALREADY_EXISTS)
        WriteFile(Log, L"\xFEFF", sizeof(WCHAR), &Written, NULL);
    WriteFile(Log, Entry, (DWORD)(wcslen(Entry) * sizeof(WCHAR)), &Written, NULL);
    CloseHandle(Log);
}

static VOID
TakeField(_Inout_ PWSTR *Line, _Out_writes_(Size) PWSTR Text, _In_ SIZE_T Size)
{
    const SIZE_T Length = wcscspn(*Line, L"\t");

    StringCchCopyNW(Text, Size, *Line, Length);
    *Line += Length + ((*Line)[Length] == L'\t');
}

/* The newest first. A threat without a kept file is one the user decided to leave, or a scan that ended */
ULONG
GuardEvents(_Out_writes_(Count) PGUARD_EVENT Events, _In_ ULONG Count)
{
    WCHAR File[MAX_PATH];
    HANDLE Log = INVALID_HANDLE_VALUE;
    LARGE_INTEGER Size;
    PWSTR Text = NULL, End;
    ULONG Used = 0;
    DWORD Read = 0;

    if (PathCombineW(File, GuardQuarantine(), L"log.txt"))
        Log = CreateFileW(File, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (Log == INVALID_HANDLE_VALUE)
        return 0;
    if (GetFileSizeEx(Log, &Size))
    {
        /* Years of history fit in the last megabyte */
        if (Size.QuadPart > 0x100000)
        {
            Size.QuadPart = (Size.QuadPart - 0x100000) & ~1LL;
            SetFilePointerEx(Log, Size, NULL, FILE_BEGIN);
            Size.QuadPart = 0x100000;
        }
        Text = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size.LowPart + sizeof(WCHAR));
        if (Text)
            ReadFile(Log, Text, Size.LowPart, &Read, NULL);
    }
    CloseHandle(Log);
    if (!Text)
        return 0;
    End = Text + Read / sizeof(WCHAR);
    while (End > Text && Used < Count)
    {
        PWSTR Start, Line;

        while (End > Text && (End[-1] == L'\r' || End[-1] == L'\n'))
            *--End = UNICODE_NULL;
        Start = End;
        while (Start > Text && Start[-1] != L'\n')
            Start--;
        Line = *Start == 0xFEFF ? Start + 1 : Start;
        if (*Line)
        {
            TakeField(&Line, Events[Used].Time, ARRAYSIZE(Events[Used].Time));
            TakeField(&Line, Events[Used].Threat, ARRAYSIZE(Events[Used].Threat));
            TakeField(&Line, Events[Used].Path, ARRAYSIZE(Events[Used].Path));
            TakeField(&Line, Events[Used].Kept, ARRAYSIZE(Events[Used].Kept));
            Used++;
        }
        End = Start;
    }
    HeapFree(GetProcessHeap(), 0, Text);
    return Used;
}

/* Back to where it was. The guard leaves it alone from then on, or it would take it away again */
BOOL
GuardRestore(_In_ const GUARD_EVENT *Event)
{
    WCHAR Folder[MAX_PATH];

    StringCchCopyW(Folder, ARRAYSIZE(Folder), Event->Path);
    PathRemoveFileSpecW(Folder);
    SHCreateDirectoryExW(NULL, Folder, NULL);
    GuardExclude(Event->Path, TRUE);
    if (MoveFileExW(Event->Kept, Event->Path, MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH))
        return TRUE;
    GuardExclude(Event->Path, FALSE);
    return FALSE;
}

BOOL
GuardForget(_In_ const GUARD_EVENT *Event)
{
    return DeleteFileW(Event->Kept);
}

static VOID
AddKnown(_In_ REFKNOWNFOLDERID Id, _Inout_ PULONG Count, _Inout_updates_(MAX_AREA_PATHS) WCHAR (*Paths)[MAX_PATH])
{
    PWSTR Path;

    if (*Count >= MAX_AREA_PATHS || FAILED(SHGetKnownFolderPath(Id, 0, NULL, &Path)))
        return;
    if (PathIsDirectoryW(Path) && SUCCEEDED(StringCchCopyW(Paths[*Count], MAX_PATH, Path)))
        ++*Count;
    CoTaskMemFree(Path);
}

ULONG
GuardArea(_In_ GUARD_AREA Area, _Out_writes_(MAX_AREA_PATHS) WCHAR (*Paths)[MAX_PATH])
{
    ULONG Count = 0;

    if (Area == AreaFiles)
    {
        AddKnown(&FOLDERID_Profile, &Count, Paths);
        return Count;
    }
    if (Area == AreaComputer)
    {
        for (WCHAR Drive = L'A'; Drive <= L'Z'; Drive++)
        {
            const WCHAR Root[] = { Drive, L':', L'\\', UNICODE_NULL };

            if (GetDriveTypeW(Root) == DRIVE_FIXED && GetFileAttributesW(Root) != INVALID_FILE_ATTRIBUTES)
                StringCchCopyW(Paths[Count++], MAX_PATH, Root);
        }
        return Count;
    }
    /* Where a threat arrives, and where it stays to start again */
    AddKnown(&FOLDERID_Downloads, &Count, Paths);
    AddKnown(&FOLDERID_Desktop, &Count, Paths);
    AddKnown(&FOLDERID_PublicDesktop, &Count, Paths);
    AddKnown(&FOLDERID_Startup, &Count, Paths);
    AddKnown(&FOLDERID_CommonStartup, &Count, Paths);
    AddKnown(&FOLDERID_RoamingAppData, &Count, Paths);
    if (GetTempPathW(MAX_PATH, Paths[Count]) && PathIsDirectoryW(Paths[Count]))
        Count++;
    if (GetSystemWindowsDirectoryW(Paths[Count], MAX_PATH) && PathAppendW(Paths[Count], L"Temp") && PathIsDirectoryW(Paths[Count]))
        Count++;
    return Count;
}
