/*
 * PROJECT:     WinRVW
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Run 7z.exe of the 7-Zip project and read what it writes
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "winrvw.h"

const std::vector<PCWSTR> ArchiveTypes =
{
    L"7z", L"zip", L"rar", L"tar", L"gz", L"tgz", L"bz2", L"tbz2", L"xz", L"txz", L"zst", L"tzst", L"iso", L"cab",
    L"arj", L"lzh", L"lha", L"z", L"cpio", L"rpm", L"deb", L"wim", L"jar", L"apk", L"001",
};

static std::wstring
Extension(const std::wstring &Path)
{
    PCWSTR Dot = PathFindExtensionW(Path.c_str());

    return *Dot ? Dot + 1 : L"";
}

bool
IsArchive(const std::wstring &Path)
{
    const std::wstring Type = Extension(Path);

    for (PCWSTR Known : ArchiveTypes)
    {
        if (!lstrcmpiW(Type.c_str(), Known))
            return true;
    }
    return false;
}

/* 7-Zip writes only to these; the others are read */
bool
CanChange(const std::wstring &Path)
{
    static const PCWSTR Writable[] = { L"7z", L"zip", L"tar", L"jar", L"wim" };
    const std::wstring Type = Extension(Path);

    for (PCWSTR Known : Writable)
    {
        if (!lstrcmpiW(Type.c_str(), Known))
            return true;
    }
    return false;
}

std::wstring
Quote(const std::wstring &Text)
{
    std::wstring Result = Text;

    /* A closing backslash would escape the quote after it */
    if (!Result.empty() && Result.back() == L'\\')
        Result += L'\\';
    return L"\"" + Result + L"\"";
}

static std::wstring
Narrow(PCSTR Line)
{
    INT Length = MultiByteToWideChar(CP_UTF8, 0, Line, -1, NULL, 0);
    std::wstring Result(Length > 0 ? Length - 1 : 0, L'\0');

    if (Length > 1)
        MultiByteToWideChar(CP_UTF8, 0, Line, -1, &Result[0], Length);
    return Result;
}

std::wstring
TempFolder()
{
    static LONG Number;
    WCHAR Base[MAX_PATH], Path[MAX_PATH];

    if (!GetTempPathW(ARRAYSIZE(Base), Base) ||
        FAILED(StringCchPrintfW(Path, ARRAYSIZE(Path), L"%sWinRVW\\%lx.%lx", Base, GetCurrentProcessId(),
                                InterlockedIncrement(&Number))))
        return std::wstring();
    SHCreateDirectoryExW(NULL, Path, NULL);
    return Path;
}

/* The names go in a file: a command line has no room for a large selection */
std::wstring
WriteList(const std::vector<std::wstring> &Names)
{
    const std::wstring Path = TempFolder() + L"\\list.txt";
    HANDLE File = CreateFileW(Path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, NULL);

    if (File == INVALID_HANDLE_VALUE)
        return std::wstring();
    for (const std::wstring &Name : Names)
    {
        const std::wstring Line = Quote(Name) + L"\r\n";
        INT Length = WideCharToMultiByte(CP_UTF8, 0, Line.c_str(), (INT)Line.size(), NULL, 0, NULL, NULL);
        std::string Bytes(Length, '\0');
        DWORD Written;

        WideCharToMultiByte(CP_UTF8, 0, Line.c_str(), (INT)Line.size(), &Bytes[0], Length, NULL, NULL);
        WriteFile(File, Bytes.data(), (DWORD)Bytes.size(), &Written, NULL);
    }
    CloseHandle(File);
    return Path;
}

typedef void (*LINE_ROUTINE)(PSTR Line, PVOID Context);

/* 7z.exe ends its progress lines with a carriage return or rubs them out with backspaces */
static bool
RunTool(const std::wstring &Arguments, HANDLE Cancel, LINE_ROUTINE Routine, PVOID Context, DWORD &ExitCode)
{
    SECURITY_ATTRIBUTES Inherit = { sizeof(Inherit), NULL, TRUE };
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;
    WCHAR Folder[MAX_PATH];
    HANDLE Read, Write, Nothing;
    std::string Line;
    CHAR Buffer[4096];
    DWORD Count;
    bool Ended = false;

    if (!GetSystemWindowsDirectoryW(Folder, ARRAYSIZE(Folder)) || !CreatePipe(&Read, &Write, &Inherit, 0))
        return false;
    SetHandleInformation(Read, HANDLE_FLAG_INHERIT, 0);
    Nothing = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &Inherit, OPEN_EXISTING, 0, NULL);
    Startup.dwFlags = STARTF_USESTDHANDLES;
    Startup.hStdInput = Nothing;
    Startup.hStdOutput = Write;
    Startup.hStdError = Write;

    std::wstring Command = L"\"" + std::wstring(Folder) + L"\\WinRVW\\7z.exe\" " + Arguments;
    BOOL Started = CreateProcessW(NULL, &Command[0], NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &Startup, &Process);
    CloseHandle(Write);
    CloseHandle(Nothing);
    if (!Started)
    {
        CloseHandle(Read);
        return false;
    }
    CloseHandle(Process.hThread);

    for (;;)
    {
        DWORD Available = 0;

        if (Cancel && WaitForSingleObject(Cancel, 0) == WAIT_OBJECT_0)
            TerminateProcess(Process.hProcess, ERROR_CANCELLED);
        if (!PeekNamedPipe(Read, NULL, 0, NULL, &Available, NULL))
            break;
        if (!Available)
        {
            Sleep(20);
            continue;
        }
        if (!ReadFile(Read, Buffer, std::min<DWORD>(Available, sizeof(Buffer)), &Count, NULL) || !Count)
            break;
        for (DWORD i = 0; i < Count; i++)
        {
            if (Buffer[i] != '\n' && Buffer[i] != '\r' && Buffer[i] != '\b')
            {
                Line += Buffer[i];
                continue;
            }
            /* The line feed after a carriage return that ended a line is no empty line */
            if (!Line.empty() || (Buffer[i] == '\n' && !Ended))
                Routine(&Line[0], Context);
            Ended = Buffer[i] == '\r' && !Line.empty();
            Line.clear();
        }
    }
    if (!Line.empty())
        Routine(&Line[0], Context);
    CloseHandle(Read);
    WaitForSingleObject(Process.hProcess, INFINITE);
    GetExitCodeProcess(Process.hProcess, &ExitCode);
    CloseHandle(Process.hProcess);
    return true;
}

/* Reading without the password must fail with "Wrong password" instead of a question on a console that nobody sees.
 * Writing must not get that stand-in: 7-Zip would encrypt with it. */
static std::wstring
PasswordSwitch(const std::wstring &Password, bool Reading)
{
    if (Password.empty())
        return Reading ? L" -p?" : L"";
    return L" -p" + Quote(Password);
}

static void
ReadJobLine(PSTR Line, PVOID Context)
{
    JOB &Job = *(JOB *)Context;
    PSTR Start = Line, End;
    ULONG Percent;

    while (*Start == ' ')
        Start++;
    Percent = strtoul(Start, &End, 10);
    if (End != Start && *End == '%' && Percent <= 100)
    {
        PSTR Name = strstr(End, " - ");

        if (!Name)
            Name = strstr(End, " + ");
        InterlockedExchange(&Job.Percent, (LONG)Percent);
        if (Name)
        {
            std::wstring Current = Narrow(Name + 3);

            EnterCriticalSection(&Job.Lock);
            Job.Current = Current;
            LeaveCriticalSection(&Job.Lock);
        }
        return;
    }
    if (strstr(Line, "Wrong password"))
        Job.WrongPassword = true;
    if (!strncmp(Start, "ERROR", 5) || !strncmp(Start, "WARNING", 7))
    {
        PSTR Message = strchr(Start, ':');

        if (Message && Message[1] && Job.Errors.size() < 1500)
            Job.Errors += Narrow(Message + 1) + L"\n";
    }
}

bool
RunJob(JOB &Job)
{
    const std::wstring Arguments = Job.Arguments + PasswordSwitch(Job.Password, Job.Arguments[0] == L'x' || Job.Arguments[0] == L't') +
                                   L" -y -bso1 -bse1 -bsp1 -sccUTF-8 -scsUTF-8";

    Job.WrongPassword = false;
    Job.Errors.clear();
    /* 1 is a warning, such as a file in use that was left out */
    return RunTool(Arguments, Job.Cancel, ReadJobLine, &Job, Job.ExitCode) && Job.ExitCode <= 1;
}

struct LISTING
{
    ARCHIVE *Archive;
    ENTRY Entry;
    bool Files;
    bool WrongPassword;
};

static bool
Value(PSTR Line, PCSTR Name, PSTR &Result)
{
    const SIZE_T Length = strlen(Name);

    if (strncmp(Line, Name, Length) || strncmp(Line + Length, " = ", 3))
        return false;
    Result = Line + Length + 3;
    return true;
}

static void
ReadListLine(PSTR Line, PVOID Context)
{
    LISTING &List = *(LISTING *)Context;
    PSTR Text;

    if (strstr(Line, "Wrong password"))
        List.WrongPassword = true;
    if (!strcmp(Line, "----------"))
    {
        List.Files = true;
    }
    else if (!List.Files)
    {
        if (Value(Line, "Type", Text) && List.Archive->Type.empty())
            List.Archive->Type = Narrow(Text);
    }
    else if (!*Line)
    {
        if (!List.Entry.Path.empty())
            List.Archive->Entries.push_back(List.Entry);
        List.Entry = ENTRY();
    }
    else if (Value(Line, "Path", Text))
    {
        List.Entry.Path = Narrow(Text);
    }
    else if (Value(Line, "Size", Text))
    {
        List.Entry.Size = _strtoui64(Text, NULL, 10);
    }
    else if (Value(Line, "Packed Size", Text))
    {
        List.Entry.Packed = _strtoui64(Text, NULL, 10);
    }
    else if (Value(Line, "CRC", Text))
    {
        List.Entry.Crc = strtoul(Text, NULL, 16);
    }
    else if (Value(Line, "Encrypted", Text))
    {
        List.Entry.Encrypted = *Text == '+';
    }
    else if (Value(Line, "Folder", Text))
    {
        List.Entry.Folder = *Text == '+';
    }
    else if (Value(Line, "Attributes", Text))
    {
        List.Entry.Folder = List.Entry.Folder || *Text == 'D';
    }
    else if (Value(Line, "Modified", Text) && strlen(Text) >= 19)
    {
        SYSTEMTIME Time = {};
        FILETIME Local;

        Time.wYear = (WORD)strtoul(Text, NULL, 10);
        Time.wMonth = (WORD)strtoul(Text + 5, NULL, 10);
        Time.wDay = (WORD)strtoul(Text + 8, NULL, 10);
        Time.wHour = (WORD)strtoul(Text + 11, NULL, 10);
        Time.wMinute = (WORD)strtoul(Text + 14, NULL, 10);
        Time.wSecond = (WORD)strtoul(Text + 17, NULL, 10);
        if (SystemTimeToFileTime(&Time, &Local))
            LocalFileTimeToFileTime(&Local, &List.Entry.Time);
    }
}

bool
ReadArchive(ARCHIVE &Archive, bool &WrongPassword)
{
    LISTING List = { &Archive, ENTRY(), false, false };
    DWORD ExitCode = 2;

    Archive.Entries.clear();
    Archive.Type.clear();
    const bool Done = RunTool(L"l -slt -sccUTF-8" + PasswordSwitch(Archive.Password, true) + L" " + Quote(Archive.Path), NULL,
                              ReadListLine, &List, ExitCode);
    if (!List.Entry.Path.empty())
        Archive.Entries.push_back(List.Entry);
    WrongPassword = List.WrongPassword;
    return Done && !Archive.Type.empty() && !WrongPassword;
}

std::wstring
AddArguments(const ADD_OPTIONS &Options)
{
    static const PCWSTR Types[] = { L"zip", L"7z", L"tar" };
    static const PCWSTR Levels[] = { L"0", L"1", L"5", L"7", L"9" };
    std::wstring Result = L"a -t";

    Result += Types[Options.Format];
    if (Options.Format != 2)
        Result += std::wstring(L" -mx") + Levels[Options.Level];
    if (Options.Format == 0 && !Options.Password.empty())
        Result += L" -mem=AES256";
    if (Options.Format == 1 && !Options.Password.empty() && Options.HideNames)
        Result += L" -mhe=on";
    if (Options.Sfx)
        Result += L" -sfx7z.sfx";
    if (!Options.Volume.empty())
        Result += L" -v" + Options.Volume;
    if (Options.DeleteFiles)
        Result += L" -sdel";
    return Result + L" " + Quote(Options.Archive) + L" @" + Quote(WriteList(Options.Files));
}

std::wstring
ExtractArguments(const ARCHIVE &Archive, const EXTRACT_OPTIONS &Options, const std::vector<std::wstring> &Names)
{
    static const PCWSTR Overwrite[] = { L"-aoa", L"-aos", L"-aou" };
    std::wstring Result = std::wstring(L"x ") + Overwrite[Options.Overwrite] + L" -o" + Quote(Options.Folder) + L" " +
                          Quote(Archive.Path);

    if (!Names.empty())
        Result += L" -spd @" + Quote(WriteList(Names));
    return Result;
}
