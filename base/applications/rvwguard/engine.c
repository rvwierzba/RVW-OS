/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Run the ClamAV tools, read their findings and isolate infected files
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "rvwguard.h"

static WCHAR Engine[MAX_PATH], Signatures[MAX_PATH], Quarantine[MAX_PATH];

typedef VOID (*PLINE_ROUTINE)(PSTR Line, PVOID Context);

BOOL
GuardDirectories(VOID)
{
    WCHAR Data[MAX_PATH];

    if (Engine[0])
        return TRUE;
    if (!GetSystemWindowsDirectoryW(Data, ARRAYSIZE(Data)) || !PathCombineW(Quarantine, Data, L"ClamAV") ||
        FAILED(SHGetFolderPathW(NULL, CSIDL_COMMON_APPDATA, NULL, SHGFP_TYPE_CURRENT, Data)) ||
        !PathAppendW(Data, L"RVW OS\\Antivirus") || !PathCombineW(Signatures, Data, L"Signatures"))
        return FALSE;
    StringCchCopyW(Engine, ARRAYSIZE(Engine), Quarantine);
    PathCombineW(Quarantine, Data, L"Quarantine");
    SHCreateDirectoryExW(NULL, Signatures, NULL);
    SHCreateDirectoryExW(NULL, Quarantine, NULL);
    return PathIsDirectoryW(Signatures) && PathIsDirectoryW(Quarantine);
}

PCWSTR
GuardQuarantine(VOID)
{
    return Quarantine;
}

BOOL
GuardHasSignatures(VOID)
{
    static const PCWSTR Names[] = { L"main.cvd", L"main.cld", L"main.cud" };
    WCHAR Path[MAX_PATH];

    for (ULONG i = 0; i < ARRAYSIZE(Names); i++)
    {
        if (PathCombineW(Path, Signatures, Names[i]) && PathFileExistsW(Path))
            return TRUE;
    }
    return FALSE;
}

ULONGLONG
GuardNow(VOID)
{
    ULARGE_INTEGER Now;
    FILETIME Time;

    GetSystemTimeAsFileTime(&Time);
    Now.LowPart = Time.dwLowDateTime;
    Now.HighPart = Time.dwHighDateTime;
    return Now.QuadPart;
}

ULONGLONG
GuardReadTime(_In_ PCWSTR Name)
{
    ULONGLONG Time = 0;
    DWORD Size = sizeof(Time);

    if (RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, Name, RRF_RT_REG_QWORD, NULL, &Time, &Size) != ERROR_SUCCESS)
        return 0;
    return Time;
}

VOID
GuardWriteTime(_In_ PCWSTR Name, _In_ ULONGLONG Time)
{
    RegSetKeyValueW(HKEY_CURRENT_USER, GUARD_KEY, Name, REG_QWORD, &Time, sizeof(Time));
}

BOOL
GuardEnabled(VOID)
{
    DWORD Enabled = TRUE, Size = sizeof(Enabled);

    RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_ENABLED, RRF_RT_REG_DWORD, NULL, &Enabled, &Size);
    return Enabled != 0;
}

VOID
GuardEnable(_In_ BOOL Enable)
{
    DWORD Value = Enable;

    RegSetKeyValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_ENABLED, REG_DWORD, &Value, sizeof(Value));
}

/* Runs a tool without a window and hands over its output line by line; a set Cancel event ends the tool */
static BOOL
RunTool(_Inout_ PWSTR Command, _In_ DWORD Priority, _In_opt_ HANDLE Cancel, _In_opt_ PLINE_ROUTINE Routine,
        _In_opt_ PVOID Context, _Out_ PDWORD ExitCode)
{
    SECURITY_ATTRIBUTES Inherit = { sizeof(Inherit), NULL, TRUE };
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;
    HANDLE Read, Write;
    CHAR Line[2048];
    DWORD Used = 0;
    BOOL Done = FALSE;

    if (!CreatePipe(&Read, &Write, &Inherit, 0))
        return FALSE;
    SetHandleInformation(Read, HANDLE_FLAG_INHERIT, 0);
    Startup.dwFlags = STARTF_USESTDHANDLES;
    Startup.hStdOutput = Write;
    Startup.hStdError = Write;
    if (!CreateProcessW(NULL, Command, NULL, NULL, TRUE, CREATE_NO_WINDOW | Priority, NULL, Engine, &Startup, &Process))
    {
        CloseHandle(Read);
        CloseHandle(Write);
        return FALSE;
    }
    CloseHandle(Write);
    CloseHandle(Process.hThread);

    while (!Done)
    {
        DWORD Available = 0, Count = 0;

        if (Cancel && WaitForSingleObject(Cancel, 0) == WAIT_OBJECT_0)
            TerminateProcess(Process.hProcess, ERROR_CANCELLED);
        if (!PeekNamedPipe(Read, NULL, 0, NULL, &Available, NULL))
            break;
        if (!Available)
        {
            Sleep(50);
            continue;
        }
        if (!ReadFile(Read, Line + Used, min(Available, sizeof(Line) - 1 - Used), &Count, NULL) || !Count)
            break;
        Used += Count;
        for (;;)
        {
            PCHAR End;

            Line[Used] = 0;
            End = strchr(Line, '\n');
            if (!End)
                break;
            *End = 0;
            if (End > Line && End[-1] == '\r')
                End[-1] = 0;
            if (Routine)
                Routine(Line, Context);
            Used -= (DWORD)(End + 1 - Line);
            MoveMemory(Line, End + 1, Used);
        }
        if (Used == sizeof(Line) - 1)
            Used = 0;
    }
    CloseHandle(Read);
    WaitForSingleObject(Process.hProcess, INFINITE);
    Done = GetExitCodeProcess(Process.hProcess, ExitCode);
    CloseHandle(Process.hProcess);
    return Done;
}

BOOL
GuardUpdate(_In_opt_ HANDLE Cancel)
{
    WCHAR Command[4 * MAX_PATH];
    DWORD ExitCode;

    if (FAILED(StringCchPrintfW(Command, ARRAYSIZE(Command),
                                L"\"%s\\freshclam.exe\" --stdout --config-file=\"%s\\freshclam.conf\" "
                                L"--cvdcertsdir=\"%s\\certs\" --datadir=\"%s\"",
                                Engine, Engine, Engine, Signatures)))
        return FALSE;
    if (!RunTool(Command, BELOW_NORMAL_PRIORITY_CLASS, Cancel, NULL, NULL, &ExitCode) || ExitCode ||
        !GuardHasSignatures())
        return FALSE;
    GuardWriteTime(VALUE_LAST_UPDATE, GuardNow());
    return TRUE;
}

/* The new name keeps the file from being opened by mistake; the log says where it came from */
static BOOL
Isolate(_In_ PCWSTR Path, _In_ PCWSTR Threat)
{
    WCHAR Target[MAX_PATH], Entry[2 * MAX_PATH + 160];
    SYSTEMTIME Time;
    HANDLE Log;
    DWORD Written;

    GetLocalTime(&Time);
    for (ULONG Number = 0;; Number++)
    {
        if (FAILED(StringCchPrintfW(Target, ARRAYSIZE(Target), L"%s\\%s.%lu.quarantine", Quarantine,
                                    PathFindFileNameW(Path), Number)))
            return FALSE;
        SetFileAttributesW(Path, FILE_ATTRIBUTE_NORMAL);
        if (MoveFileExW(Path, Target, MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH))
            break;
        if (GetLastError() != ERROR_ALREADY_EXISTS && GetLastError() != ERROR_FILE_EXISTS)
            return FALSE;
    }
    if (FAILED(StringCchPrintfW(Entry, ARRAYSIZE(Entry), L"%04u-%02u-%02u %02u:%02u\t%s\t%s\t%s\r\n", Time.wYear,
                                Time.wMonth, Time.wDay, Time.wHour, Time.wMinute, Threat, Path, Target)) ||
        !PathCombineW(Target, Quarantine, L"log.txt"))
        return TRUE;
    Log = CreateFileW(Target, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (Log != INVALID_HANDLE_VALUE)
    {
        if (GetLastError() != ERROR_ALREADY_EXISTS)
            WriteFile(Log, L"\xFEFF", sizeof(WCHAR), &Written, NULL);
        WriteFile(Log, Entry, (DWORD)(wcslen(Entry) * sizeof(WCHAR)), &Written, NULL);
        CloseHandle(Log);
    }
    return TRUE;
}

/* clamscan writes "path: threat FOUND" */
static VOID
ReadFinding(PSTR Line, PVOID Context)
{
    PSCAN_RESULT Result = Context;
    WCHAR Path[MAX_PATH], Threat[128];
    PSTR Separator = NULL;
    SIZE_T Length = strlen(Line);

    if (!strncmp(Line, "Scanned files: ", 15))
        Result->Scanned = strtoul(Line + 15, NULL, 10);
    if (Length < 7 || strcmp(Line + Length - 6, " FOUND"))
        return;
    Line[Length - 6] = 0;
    for (PSTR Next = strstr(Line, ": "); Next; Next = strstr(Next + 2, ": "))
        Separator = Next;
    if (!Separator)
        return;
    *Separator = 0;
    if (!strncmp(Line, "\\\\?\\", 4))
        Line += 4;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Line, -1, Path, ARRAYSIZE(Path)) &&
        !MultiByteToWideChar(CP_ACP, 0, Line, -1, Path, ARRAYSIZE(Path)))
        return;
    MultiByteToWideChar(CP_UTF8, 0, Separator + 2, -1, Threat, ARRAYSIZE(Threat));
    if (!Result->Found++)
    {
        StringCchCopyW(Result->First, ARRAYSIZE(Result->First), Path);
        StringCchCopyW(Result->Threat, ARRAYSIZE(Result->Threat), Threat);
    }
    if (Isolate(Path, Threat))
        Result->Moved++;
}

BOOL
GuardScan(_In_reads_(Count) PCWSTR const *Paths, _In_ ULONG Count, _In_ BOOL Background, _In_opt_ HANDLE Cancel,
          _Out_ PSCAN_RESULT Result)
{
    WCHAR Command[32000];
    PWSTR End;
    SIZE_T Left;
    DWORD ExitCode;

    ZeroMemory(Result, sizeof(*Result));
    if (!GuardHasSignatures() ||
        FAILED(StringCchPrintfExW(Command, ARRAYSIZE(Command), &End, &Left, 0,
                                  L"\"%s\\clamscan.exe\" --stdout --infected --recursive "
                                  L"--max-filesize=200M --max-scansize=500M --cvdcertsdir=\"%s\\certs\" "
                                  L"--exclude-dir=\"Antivirus.Quarantine\" --database=\"%s\"",
                                  Engine, Engine, Signatures)))
        return FALSE;
    for (ULONG i = 0; i < Count; i++)
    {
        WCHAR Path[MAX_PATH];

        /* A closing backslash would escape the quote after it */
        StringCchCopyW(Path, ARRAYSIZE(Path), Paths[i]);
        if (PathIsRootW(Path))
            StringCchCatW(Path, ARRAYSIZE(Path), L".");
        else
            PathRemoveBackslashW(Path);
        if (FAILED(StringCchPrintfExW(End, Left, &End, &Left, 0, L" \"%s\"", Path)))
            break;
    }
    if (!RunTool(Command, Background ? IDLE_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS, Cancel, ReadFinding, Result, &ExitCode))
        return FALSE;
    /* 0: nothing found, 1: something found, 2: an error, which one file in use is enough to cause */
    return ExitCode <= 1 || (ExitCode == 2 && Result->Scanned);
}
