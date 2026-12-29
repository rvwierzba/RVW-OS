/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Run the ClamAV tools, read their findings and isolate infected files
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "rvwguard.h"
#include <msi.h>
#include <msiquery.h>

static WCHAR Builtin[MAX_PATH], Updated[MAX_PATH], Engine[MAX_PATH], Signatures[MAX_PATH], Quarantine[MAX_PATH];

static ULONG EngineNumber;

typedef VOID (*PLINE_ROUTINE)(PSTR Line, PVOID Context);

/* "1.5.4" becomes 1005004, so versions compare as numbers */
static ULONG
VersionNumber(_In_ PCWSTR Text)
{
    ULONG Number = 0;

    for (ULONG Part = 0; Part < 3; Part++)
    {
        const ULONG Value = wcstoul(Text, (PWSTR *)&Text, 10);

        Number = Number * 1000 + min(Value, 999);
        if (*Text == L'.')
            Text++;
    }
    return Number;
}

static ULONG
FileVersion(_In_ PCWSTR Folder)
{
    WCHAR Path[MAX_PATH], Text[32];
    DWORD Size = 0;
    HANDLE File;
    ULONG Number = 0;

    /* The folder of an engine names its version; the one of the system says it in a file */
    PathCombineW(Path, Folder, L"version.txt");
    File = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (File != INVALID_HANDLE_VALUE)
    {
        CHAR Bytes[32];

        if (ReadFile(File, Bytes, sizeof(Bytes) - 1, &Size, NULL))
        {
            Bytes[Size] = 0;
            StringCchPrintfW(Text, ARRAYSIZE(Text), L"%S", Bytes);
            Number = VersionNumber(Text);
        }
        CloseHandle(File);
    }
    return Number;
}

/* The newest of the engine of the system and the one that was downloaded and passed the test */
static VOID
ChooseEngine(VOID)
{
    WCHAR Path[MAX_PATH], Version[32];
    DWORD Size = sizeof(Version);

    StringCchCopyW(Engine, ARRAYSIZE(Engine), Builtin);
    EngineNumber = FileVersion(Builtin);
    if (RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_ENGINE, RRF_RT_REG_SZ, NULL, Version, &Size) != ERROR_SUCCESS ||
        VersionNumber(Version) <= EngineNumber || FAILED(StringCchPrintfW(Path, ARRAYSIZE(Path), L"%s\\%s", Updated, Version)))
        return;
    if (!PathCombineW(Path, Path, L"clamscan.exe") || !PathFileExistsW(Path))
        return;
    PathRemoveFileSpecW(Path);
    StringCchCopyW(Engine, ARRAYSIZE(Engine), Path);
    EngineNumber = VersionNumber(Version);
}

VOID
GuardEngineVersion(_Out_writes_(Size) PWSTR Text, _In_ SIZE_T Size)
{
    StringCchPrintfW(Text, Size, L"ClamAV %lu.%lu.%lu", EngineNumber / 1000000, EngineNumber / 1000 % 1000, EngineNumber % 1000);
}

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
    StringCchCopyW(Builtin, ARRAYSIZE(Builtin), Quarantine);
    PathCombineW(Updated, Data, L"Engine");
    PathCombineW(Quarantine, Data, L"Quarantine");
    SHCreateDirectoryExW(NULL, Signatures, NULL);
    SHCreateDirectoryExW(NULL, Quarantine, NULL);
    ChooseEngine();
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

typedef struct _HELP
{
    BOOL Certificates;
    BOOL FileSize;
    BOOL ScanSize;
    BOOL ExcludeDir;
    BOOL Unwanted;
} HELP;

static VOID
ReadHelp(PSTR Line, PVOID Context)
{
    HELP *Help = Context;

    Help->Certificates = Help->Certificates || strstr(Line, "--cvdcertsdir");
    Help->FileSize = Help->FileSize || strstr(Line, "--max-filesize");
    Help->ScanSize = Help->ScanSize || strstr(Line, "--max-scansize");
    Help->ExcludeDir = Help->ExcludeDir || strstr(Line, "--exclude-dir");
    Help->Unwanted = Help->Unwanted || strstr(Line, "--detect-pua");
}

/* A new engine may gain or lose options, so each one says which it knows before they are used */
static HELP
AskHelp(_In_ PCWSTR Tool)
{
    WCHAR Command[MAX_PATH + 64];
    HELP Help = { 0 };
    DWORD ExitCode;

    if (SUCCEEDED(StringCchPrintfW(Command, ARRAYSIZE(Command), L"\"%s\\%s\" --help", Engine, Tool)))
        RunTool(Command, NORMAL_PRIORITY_CLASS, NULL, ReadHelp, &Help, &ExitCode);
    return Help;
}

static PCWSTR
Certificates(_In_ PCWSTR Tool, _Out_writes_(Size) PWSTR Option, _In_ SIZE_T Size)
{
    Option[0] = 0;
    if (AskHelp(Tool).Certificates)
        StringCchPrintfW(Option, Size, L"--cvdcertsdir=\"%s\\certs\"", Engine);
    return Option;
}

BOOL
GuardUpdate(_In_opt_ HANDLE Cancel)
{
    WCHAR Command[5 * MAX_PATH], Option[MAX_PATH + 32];
    DWORD ExitCode;

    if (FAILED(StringCchPrintfW(Command, ARRAYSIZE(Command),
                                L"\"%s\\freshclam.exe\" --stdout --config-file=\"%s\\freshclam.conf\" "
                                L"%s --datadir=\"%s\"",
                                Engine, Builtin, Certificates(L"freshclam.exe", Option, ARRAYSIZE(Option)), Signatures)))
        return FALSE;
    if (!RunTool(Command, BELOW_NORMAL_PRIORITY_CLASS, Cancel, NULL, NULL, &ExitCode) || ExitCode ||
        !GuardHasSignatures())
        return FALSE;
    GuardWriteTime(VALUE_LAST_UPDATE, GuardNow());
    return TRUE;
}

/* The new name keeps the file from being opened by mistake; the log says where it came from */
BOOL
GuardIsolate(_In_ PCWSTR Path, _In_ PCWSTR Threat)
{
    WCHAR Target[MAX_PATH];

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
    GuardRecord(Threat, Path, Target);
    return TRUE;
}

typedef struct _READER
{
    PSCAN_RESULT Result;
    PSCAN_PROGRESS Progress;
    BOOL Isolate;
} READER, *PREADER;

/* clamscan writes "path: threat FOUND" for a threat, and "path: OK" or the like for each other file */
static VOID
ReadFinding(PSTR Line, PVOID Context)
{
    PREADER Reader = Context;
    PSCAN_RESULT Result = Reader->Result;
    WCHAR Path[MAX_PATH], Threat[128];
    PSTR Separator = NULL;
    SIZE_T Length = strlen(Line);
    const BOOL Found = Length >= 7 && !strcmp(Line + Length - 6, " FOUND");
    PFOUND_ITEM Item;

    if (!strncmp(Line, "Scanned files: ", 15))
        Result->Scanned = strtoul(Line + 15, NULL, 10);
    if (Found)
        Line[Length - 6] = 0;
    for (PSTR Next = strstr(Line, ": "); Next; Next = strstr(Next + 2, ": "))
        Separator = Next;
    if (!Separator)
        return;
    *Separator = 0;
    if (!strncmp(Line, "\\\\?\\", 4))
        Line += 4;
    /* The lines of the summary and of the messages have no path */
    if (Line[0] && Line[1] != ':' && strncmp(Line, "\\\\", 2))
        return;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Line, -1, Path, ARRAYSIZE(Path)) &&
        !MultiByteToWideChar(CP_ACP, 0, Line, -1, Path, ARRAYSIZE(Path)))
        return;
    /* A whole drive goes to the engine as D:\. because the quotes cannot follow a backslash */
    if (!wcsncmp(Path + 1, L":\\.\\", 4))
        memmove(Path + 3, Path + 5, (wcslen(Path + 5) + 1) * sizeof(WCHAR));
    if (Reader->Progress)
    {
        AcquireSRWLockExclusive(&Reader->Progress->Lock);
        Reader->Progress->Files++;
        StringCchCopyW(Reader->Progress->Current, ARRAYSIZE(Reader->Progress->Current), Path);
        ReleaseSRWLockExclusive(&Reader->Progress->Lock);
    }
    if (!Found || GuardIsExcluded(Path))
        return;
    MultiByteToWideChar(CP_UTF8, 0, Separator + 2, -1, Threat, ARRAYSIZE(Threat));
    if (Result->Found < MAX_FOUND)
    {
        Item = &Result->Items[Result->Found];
        StringCchCopyW(Item->Path, ARRAYSIZE(Item->Path), Path);
        StringCchCopyW(Item->Threat, ARRAYSIZE(Item->Threat), Threat);
        Item->Moved = Reader->Isolate && !GuardIsDoubtful(Threat) && GuardIsolate(Path, Threat);
        Result->Moved += Item->Moved;
    }
    else if (Reader->Isolate && !GuardIsDoubtful(Threat) && GuardIsolate(Path, Threat))
    {
        Result->Moved++;
    }
    Result->Found++;
    if (Reader->Progress)
    {
        AcquireSRWLockExclusive(&Reader->Progress->Lock);
        Reader->Progress->Found = Result->Found;
        ReleaseSRWLockExclusive(&Reader->Progress->Lock);
    }
}

/* clamscan takes regular expressions: whatever is not a plain letter or digit matches as any character */
static VOID
AddExcludedFolders(_Inout_ PWSTR *End, _Inout_ SIZE_T *Left)
{
    PWSTR List = GuardExclusions();

    for (PCWSTR Path = List; Path && *Path; Path += wcslen(Path) + 1)
    {
        if (!PathIsDirectoryW(Path) || FAILED(StringCchCatExW(*End, *Left, L" --exclude-dir=\"", End, Left, 0)))
            continue;
        for (PCWSTR Letter = Path; *Letter; Letter++)
        {
            const BOOL Plain = *Letter < 128 && (iswalnum(*Letter) || *Letter == L' ' || *Letter == L'-' || *Letter == L'_');
            WCHAR Text[8];

            StringCchPrintfW(Text, ARRAYSIZE(Text), Plain ? L"%c" : *Letter < 128 ? L"." : L".{1,4}", *Letter);
            if (Letter[1] || Plain)
                StringCchCatExW(*End, *Left, Text, End, Left, 0);
        }
        StringCchCatExW(*End, *Left, L"\"", End, Left, 0);
    }
    if (List)
        HeapFree(GetProcessHeap(), 0, List);
}

static BOOL
ScanWith(_In_ PCWSTR Database, _In_reads_(Count) PCWSTR const *Paths, _In_ ULONG Count, _In_ BOOL Background,
         _In_ BOOL AlwaysIsolate, _In_opt_ HANDLE Cancel, _Inout_opt_ PSCAN_PROGRESS Progress, _Out_ PSCAN_RESULT Result)
{
    static WCHAR Command[32000];
    READER Reader = { Result, Progress, AlwaysIsolate || !GuardOption(OPTION_ASK) };
    WCHAR Option[MAX_PATH + 32];
    HELP Help = AskHelp(L"clamscan.exe");
    PWSTR End;
    SIZE_T Left;
    DWORD ExitCode;

    ZeroMemory(Result, sizeof(*Result));
    StringCchPrintfW(Option, ARRAYSIZE(Option), Help.Certificates ? L"--cvdcertsdir=\"%s\\certs\"" : L"", Engine);
    if (FAILED(StringCchPrintfExW(Command, ARRAYSIZE(Command), &End, &Left, 0,
                                  L"\"%s\\clamscan.exe\" --stdout%s --recursive%s%s %s%s%s --database=\"%s\"", Engine,
                                  Progress ? L"" : L" --infected", Help.FileSize ? L" --max-filesize=200M" : L"",
                                  Help.ScanSize ? L" --max-scansize=500M" : L"", Option,
                                  Help.ExcludeDir ? L" --exclude-dir=\"Antivirus.Quarantine\"" : L"",
                                  Help.Unwanted && GuardOption(OPTION_UNWANTED) ? L" --detect-pua=yes" : L"", Database)))
        return FALSE;
    if (Help.ExcludeDir && !AlwaysIsolate)
        AddExcludedFolders(&End, &Left);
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
    if (!RunTool(Command, Background ? IDLE_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS, Cancel, ReadFinding, &Reader, &ExitCode))
        return FALSE;
    /* 0: nothing found, 1: something found, 2: an error, which one file in use is enough to cause */
    return ExitCode <= 1 || (ExitCode == 2 && Result->Scanned);
}

BOOL
GuardScan(_In_reads_(Count) PCWSTR const *Paths, _In_ ULONG Count, _In_ BOOL Background, _In_opt_ HANDLE Cancel,
          _Inout_opt_ PSCAN_PROGRESS Progress, _Out_ PSCAN_RESULT Result)
{
    static CRITICAL_SECTION Turn;
    static LONG Ready;
    BOOL Done;

    if (!InterlockedExchange(&Ready, 1))
        InitializeCriticalSection(&Turn);
    ZeroMemory(Result, sizeof(*Result));
    if (!GuardHasSignatures())
        return FALSE;
    EnterCriticalSection(&Turn);
    Done = ScanWith(Signatures, Paths, Count, Background, FALSE, Cancel, Progress, Result);
    LeaveCriticalSection(&Turn);
    return Done;
}

static BOOL
WriteText(_In_ PCWSTR Path, _In_ PCSTR Text)
{
    HANDLE File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD Written = 0;

    if (File == INVALID_HANDLE_VALUE)
        return FALSE;
    WriteFile(File, Text, (DWORD)strlen(Text), &Written, NULL);
    CloseHandle(File);
    return Written == strlen(Text);
}

/* The engine in Engine has to find a harmless marker, isolate it and leave a clean file alone, all through the same code
 * that protects the user. The signature is written here: "RVW OS antivirus test file". */
static BOOL
TestEngine(VOID)
{
    WCHAR Folder[MAX_PATH], Database[MAX_PATH], Marker[MAX_PATH], Clean[MAX_PATH], Kept[MAX_PATH];
    PCWSTR Paths[2] = { Marker, Clean };
    SCAN_RESULT Result;
    BOOL Passed;

    if (!GetTempPathW(ARRAYSIZE(Folder), Folder) || !PathAppendW(Folder, L"RVW OS engine test"))
        return FALSE;
    CreateDirectoryW(Folder, NULL);
    PathCombineW(Database, Folder, L"test.ndb");
    PathCombineW(Marker, Folder, L"marker.txt");
    PathCombineW(Clean, Folder, L"clean.txt");
    /* The marker is no threat to list in the quarantine of the user */
    StringCchCopyW(Kept, ARRAYSIZE(Kept), Quarantine);
    StringCchCopyW(Quarantine, ARRAYSIZE(Quarantine), Folder);
    Passed = WriteText(Database, "RVW.Test:0:*:525657204f5320616e7469766972757320746573742066696c65\n") &&
             WriteText(Marker, "RVW OS antivirus test file\r\n") && WriteText(Clean, "Nothing to see here\r\n") &&
             ScanWith(Database, Paths, ARRAYSIZE(Paths), FALSE, TRUE, NULL, NULL, &Result) && Result.Found == 1 && Result.Moved == 1 &&
             PathFileExistsW(Clean);
    StringCchCopyW(Quarantine, ARRAYSIZE(Quarantine), Kept);
    DeleteFileW(Database);
    DeleteFileW(Marker);
    DeleteFileW(Clean);
    StringCchCatW(Marker, ARRAYSIZE(Marker), L".0.quarantine");
    DeleteFileW(Marker);
    PathCombineW(Marker, Folder, L"log.txt");
    DeleteFileW(Marker);
    RemoveDirectoryW(Folder);
    return Passed;
}

/* The page of the latest release answers with the address of that release, which ends with its version */
static BOOL
LatestVersion(_In_ HINTERNET Session, _Out_writes_(Size) PWSTR Version, _In_ DWORD Size)
{
    HINTERNET Request = InternetOpenUrlW(Session, L"https://github.com/Cisco-Talos/clamav/releases/latest", NULL, 0,
                                         INTERNET_FLAG_NO_AUTO_REDIRECT | INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE, 0);
    WCHAR Location[512];
    DWORD Length = sizeof(Location);
    PCWSTR Found = NULL;

    if (Request && HttpQueryInfoW(Request, HTTP_QUERY_LOCATION, Location, &Length, NULL))
        Found = wcsstr(Location, L"/tag/clamav-");
    if (Request)
        InternetCloseHandle(Request);
    if (!Found)
        return FALSE;
    Found += 12;
    /* Only digits and dots: the version becomes a part of a path */
    return wcsspn(Found, L"0123456789.") == wcslen(Found) && SUCCEEDED(StringCchCopyW(Version, Size, Found));
}

static BOOL
Download(_In_ HINTERNET Session, _In_ PCWSTR Url, _In_ PCWSTR Path)
{
    HINTERNET Request = InternetOpenUrlW(Session, Url, NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE, 0);
    DWORD Status = 0, Length = sizeof(Status), Read, Written;
    static BYTE Block[65536];
    BOOL Done = FALSE;
    HANDLE File;

    if (!Request)
        return FALSE;
    File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (File != INVALID_HANDLE_VALUE)
    {
        if (HttpQueryInfoW(Request, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &Status, &Length, NULL) && Status == 200)
        {
            while (InternetReadFile(Request, Block, sizeof(Block), &Read))
            {
                Done = !Read;
                if (Done || !WriteFile(File, Block, Read, &Written, NULL) || Written != Read)
                    break;
            }
        }
        CloseHandle(File);
    }
    InternetCloseHandle(Request);
    return Done;
}

static VOID
DeleteTree(_In_ PCWSTR Folder)
{
    WCHAR From[MAX_PATH + 1] = { 0 };
    SHFILEOPSTRUCTW Operation = { NULL, FO_DELETE, From, NULL, FOF_NO_UI };

    if (SUCCEEDED(StringCchCopyW(From, MAX_PATH, Folder)) && PathIsDirectoryW(From))
        SHFileOperationW(&Operation);
}

static BOOL
RecordText(_In_ MSIHANDLE Record, _In_ UINT Field, _Out_writes_(MAX_PATH) PWSTR Text)
{
    DWORD Length = MAX_PATH;

    return MsiRecordGetStringW(Record, Field, Text, &Length) == ERROR_SUCCESS;
}

/* A name is "short|long" when the two are different */
static PCWSTR
LongName(_In_ PCWSTR Name)
{
    PCWSTR Bar = wcschr(Name, L'|');

    return Bar ? Bar + 1 : Name;
}

/* The files leave the package with its internal names; its tables have the real ones */
static BOOL
ArrangeFiles(_In_ PCWSTR Package, _In_ PCWSTR Folder)
{
    static const WCHAR Query[] =
        L"SELECT `File`.`File`, `File`.`FileName`, `Directory`.`Directory`, `Directory`.`DefaultDir` "
        L"FROM `File`, `Component`, `Directory` "
        L"WHERE `File`.`Component_` = `Component`.`Component` AND `Component`.`Directory_` = `Directory`.`Directory`";
    WCHAR Key[MAX_PATH], Name[MAX_PATH], Directory[MAX_PATH], Default[MAX_PATH], Source[MAX_PATH], Target[MAX_PATH];
    MSIHANDLE Database = 0, View = 0, Record;
    BOOL Done = FALSE;

    if (MsiOpenDatabaseW(Package, MSIDBOPEN_READONLY, &Database) != ERROR_SUCCESS)
        return FALSE;
    if (MsiDatabaseOpenViewW(Database, Query, &View) == ERROR_SUCCESS && MsiViewExecute(View, 0) == ERROR_SUCCESS)
    {
        while (MsiViewFetch(View, &Record) == ERROR_SUCCESS)
        {
            if (RecordText(Record, 1, Key) && RecordText(Record, 2, Name) && RecordText(Record, 3, Directory) &&
                RecordText(Record, 4, Default) && PathCombineW(Source, Folder, Key) && PathFileExistsW(Source) &&
                StringCchCopyW(Target, ARRAYSIZE(Target), Folder) == S_OK)
            {
                if (wcscmp(Directory, L"INSTALL_ROOT"))
                {
                    PathAppendW(Target, LongName(Default));
                    CreateDirectoryW(Target, NULL);
                }
                PathAppendW(Target, LongName(Name));
                Done = MoveFileW(Source, Target);
            }
            MsiCloseHandle(Record);
        }
    }
    if (View)
        MsiCloseHandle(View);
    MsiCloseHandle(Database);
    return Done;
}

/* Unpacks the package into its folder, tests it and only then makes it the engine in use */
BOOL
GuardAdoptEngine(_In_ PCWSTR Package, _In_ PCWSTR Version)
{
    WCHAR Command[4 * MAX_PATH], Folder[MAX_PATH], Unpacked[MAX_PATH], Previous[MAX_PATH], Path[MAX_PATH];
    ULONG PreviousNumber = EngineNumber;
    DWORD ExitCode = 1;

    if (FAILED(StringCchPrintfW(Path, ARRAYSIZE(Path), L"%s.sig", Package)) || !SignedByTalos(Package, Path))
        return FALSE;
    SHCreateDirectoryExW(NULL, Updated, NULL);
    if (FAILED(StringCchPrintfW(Folder, ARRAYSIZE(Folder), L"%s\\%s", Updated, Version)) ||
        FAILED(StringCchPrintfW(Unpacked, ARRAYSIZE(Unpacked), L"%s\\new", Updated)))
        return FALSE;
    DeleteTree(Unpacked);
    if (!ExpandEnvironmentStringsW(L"%SystemRoot%\\WinRVW\\7z.exe", Path, ARRAYSIZE(Path)) ||
        FAILED(StringCchPrintfW(Command, ARRAYSIZE(Command),
                                L"\"%s\" e -y -o\"%s\" \"%s\" CM_FP_*.exe CM_FP_*.dll CM_FP_*.crt CM_FP_COPYING*", Path, Unpacked,
                                Package)) ||
        !RunTool(Command, BELOW_NORMAL_PRIORITY_CLASS, NULL, NULL, NULL, &ExitCode) || ExitCode || !ArrangeFiles(Package, Unpacked))
        return FALSE;
    if (_wcsicmp(Folder, Engine))
        DeleteTree(Folder);
    if (!MoveFileW(Unpacked, Folder))
        return FALSE;

    StringCchCopyW(Previous, ARRAYSIZE(Previous), Engine);
    StringCchCopyW(Engine, ARRAYSIZE(Engine), Folder);
    if (!TestEngine())
    {
        StringCchCopyW(Engine, ARRAYSIZE(Engine), Previous);
        return FALSE;
    }
    EngineNumber = VersionNumber(Version);
    RegSetKeyValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_ENGINE, REG_SZ, Version,
                    (DWORD)((wcslen(Version) + 1) * sizeof(WCHAR)));
    return EngineNumber > PreviousNumber;
}

BOOL
GuardUpdateEngine(VOID)
{
    HINTERNET Session = InternetOpenW(L"RVW OS Antivirus", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    WCHAR Version[32], Url[256], Path[MAX_PATH] = L"", Signature[MAX_PATH] = L"";
    BOOL Done = FALSE;

    if (!Session)
        return FALSE;
    if (LatestVersion(Session, Version, ARRAYSIZE(Version)))
    {
        GuardWriteTime(VALUE_LAST_ENGINE, GuardNow());
        if (VersionNumber(Version) > EngineNumber && GetTempPathW(ARRAYSIZE(Path), Path) &&
            PathAppendW(Path, L"clamav.msi") &&
            SUCCEEDED(StringCchPrintfW(Url, ARRAYSIZE(Url),
                                       L"https://github.com/Cisco-Talos/clamav/releases/download/clamav-%s/clamav-%s.win.x64.msi",
                                       Version, Version)) &&
            SUCCEEDED(StringCchPrintfW(Signature, ARRAYSIZE(Signature), L"%s.sig", Path)) && Download(Session, Url, Path) &&
            SUCCEEDED(StringCchCatW(Url, ARRAYSIZE(Url), L".sig")) && Download(Session, Url, Signature))
        {
            Done = GuardAdoptEngine(Path, Version);
        }
        DeleteFileW(Path);
        DeleteFileW(Signature);
    }
    InternetCloseHandle(Session);
    return Done;
}
