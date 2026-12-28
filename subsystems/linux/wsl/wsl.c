/*
 * PROJECT:     RVW OS Linux subsystem
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     wsl.exe: the command that people and programs know from Windows, over lxterm.exe and lxrun.exe
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windef.h>
#include <winbase.h>
#include <shlobj.h>

#include "../include/lxlaunch.h"

#define DISTRIBUTION L"Ubuntu"
#define DOCKER_SCRIPT L"%SystemRoot%\\LinuxTools\\docker.sh"

static WCHAR Root[MAX_PATH];

static
int
Usage(
    _In_ FILE *Stream)
{
    fwprintf(Stream,
             L"Usage: wsl [options] [command line]\n"
             L"\n"
             L"  wsl                         Open Linux\n"
             L"  wsl command                 Run a command with the shell of Linux\n"
             L"  wsl --exec command          Run a command without the shell\n"
             L"  wsl --install               Install Linux (Ubuntu)\n"
             L"  wsl --install docker        Install Docker, and Linux before it when it is missing\n"
             L"  wsl --user name, -u name    Run as this user\n"
             L"  wsl --cd directory          Start in this Linux directory\n"
             L"  wsl --list, -l              Show the installed system\n"
             L"  wsl --status                Show whether Linux is running\n"
             L"  wsl --shutdown              Stop Linux and everything that runs in it\n");
    return (Stream == stdout) ? 0 : 1;
}

static
BOOL
IsInstalled(VOID)
{
    return LxRootHasFile(Root, L"\\etc\\passwd");
}

/* lxterm.exe downloads and unpacks the system, creates the user and opens the shell */
static
int
OpenTerminal(
    _In_ PCWSTR Arguments)
{
    WCHAR CommandLine[64];
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;
    DWORD ExitCode = 1;

    _snwprintf(CommandLine, ARRAYSIZE(CommandLine), L"lxterm.exe %ls", Arguments);
    if (!CreateProcessW(NULL, CommandLine, NULL, NULL, TRUE, 0, NULL, NULL, &Startup, &Process))
    {
        fwprintf(stderr, L"wsl: lxterm.exe did not start (error %lu)\n", GetLastError());
        return 1;
    }
    WaitForSingleObject(Process.hProcess, INFINITE);
    GetExitCodeProcess(Process.hProcess, &ExitCode);
    CloseHandle(Process.hThread);
    CloseHandle(Process.hProcess);
    return (int)ExitCode;
}

static
BOOL
Append(
    _Inout_ PCHAR *Text,
    _In_ PCSTR More)
{
    PCHAR Longer = realloc(*Text, ((*Text != NULL) ? strlen(*Text) : 0) + strlen(More) + 1);

    if (Longer == NULL)
        return FALSE;
    if (*Text == NULL)
        Longer[0] = '\0';
    strcat(Longer, More);
    *Text = Longer;
    return TRUE;
}

/* Without --exec the words make one line for the shell of the user, as in Windows */
static
int
RunCommand(
    _In_opt_ PCSTR User,
    _In_opt_ PCSTR Directory,
    _In_ BOOL Direct,
    _In_ int Count,
    _In_reads_(Count) PWSTR *Words)
{
    CHAR Default[64];
    LX_ACCOUNT Account;
    LX_LAUNCH Launch;
    PCHAR Line = NULL;
    int Index;

    ZeroMemory(&Launch, sizeof(Launch));
    Launch.Name = L"lxterm";
    Launch.Root = Root;
    Launch.Terminal = LxIsConsole(STD_INPUT_HANDLE) && LxIsConsole(STD_OUTPUT_HANDLE);
    LxKeepResolvConf(Root);
    LxBootRoot(Launch.Name, Root);

    if ((User == NULL) && LxRootDefaultUser(Root, Default, sizeof(Default)))
        User = Default;
    if (!LxRootAccount(Root, User, 0, &Account))
    {
        fwprintf(stderr, L"wsl: Linux has no user %S\n", (User != NULL) ? User : "root");
        return 1;
    }
    if (!LxEnvSet(&Launch.Env, Launch.Terminal ? "TERM=xterm-256color" : "TERM=dumb") ||
        !LxSetSession(&Launch, Root, &Account))
    {
        return 1;
    }
    if (Directory != NULL)
        Launch.Cwd = Directory;

    if (Direct)
    {
        for (Index = 0; Index < Count; Index++)
        {
            PCHAR Word = LxToUtf8(Words[Index]);

            if ((Word == NULL) || !LxStringsAdd(&Launch.Args, Word))
                return 1;
            if (Index == 0)
                Launch.FileName = Word;
            else
                free(Word);
        }
        Launch.SearchPath = TRUE;
        return LxLaunch(&Launch);
    }

    for (Index = 0; Index < Count; Index++)
    {
        PCHAR Word = LxToUtf8(Words[Index]);

        if ((Word == NULL) || ((Index != 0) && !Append(&Line, " ")) || !Append(&Line, Word))
            return 1;
        free(Word);
    }
    Launch.FileName = Account.Shell;
    if (!LxStringsAdd(&Launch.Args, Account.Shell) || !LxStringsAdd(&Launch.Args, "-lc") ||
        !LxStringsAdd(&Launch.Args, Line))
    {
        return 1;
    }
    return LxLaunch(&Launch);
}

static
int
InstallDocker(VOID)
{
    static WCHAR Source[MAX_PATH], Target[2 * MAX_PATH];
    PWSTR Command[] = { L"/bin/sh", L"/root/docker-setup.sh" };
    int Result;

    ExpandEnvironmentStringsW(DOCKER_SCRIPT, Source, ARRAYSIZE(Source));
    _snwprintf(Target, ARRAYSIZE(Target), L"%ls\\root\\docker-setup.sh", Root);
    if (!CopyFileW(Source, Target, FALSE))
    {
        fwprintf(stderr, L"wsl: %ls could not be copied (error %lu)\n", Source, GetLastError());
        return 1;
    }
    Result = RunCommand("root", "/root", TRUE, ARRAYSIZE(Command), Command);
    DeleteFileW(Target);
    return Result;
}

int
wmain(
    int argc,
    WCHAR *argv[])
{
    PCHAR User = NULL, Directory = NULL;
    BOOL Direct = FALSE;
    int Index;

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, Root)) ||
        (wcslen(Root) + ARRAYSIZE(L"\\LiberNT\\Ubuntu") > ARRAYSIZE(Root)))
    {
        return 1;
    }
    wcscat(Root, L"\\LiberNT\\Ubuntu");

    for (Index = 1; Index < argc; Index++)
    {
        PCWSTR Option = argv[Index];
        BOOL HasValue = Index + 1 < argc;

        if (!wcscmp(Option, L"--help") || !wcscmp(Option, L"/?"))
        {
            return Usage(stdout);
        }
        else if (!wcscmp(Option, L"--install"))
        {
            BOOL Docker = FALSE;
            int Result = 0;

            while (++Index < argc)
                Docker = Docker || !_wcsicmp(argv[Index], L"docker");
            if (!IsInstalled())
            {
                if (Docker)
                    wprintf(L"Linux comes first. When its shell opens, type exit to go on with Docker.\n\n");
                Result = OpenTerminal(L"-y");
                if (!IsInstalled())
                    return (Result != 0) ? Result : 1;
            }
            else if (!Docker)
            {
                wprintf(L"%ls is already installed. Type wsl to open it.\n", DISTRIBUTION);
            }
            return Docker ? InstallDocker() : Result;
        }
        else if (!wcscmp(Option, L"--list") || !wcscmp(Option, L"-l") || !wcscmp(Option, L"--status") ||
                 !wcscmp(Option, L"-v") || !wcscmp(Option, L"--version"))
        {
            if (!IsInstalled())
            {
                wprintf(L"No Linux system is installed. Type wsl --install to install Ubuntu.\n");
                return 1;
            }
            if (HasValue && (!wcscmp(argv[Index + 1], L"-q") || !wcscmp(argv[Index + 1], L"--quiet")))
                wprintf(L"%ls\n", DISTRIBUTION);
            else
                wprintf(L"  NAME      STATE\n* %ls    %ls\n", DISTRIBUTION,
                        LxInstanceBooted(L"lxterm", Root) ? L"Running" : L"Stopped");
            return 0;
        }
        else if (!wcscmp(Option, L"--shutdown") || !wcscmp(Option, L"--terminate") || !wcscmp(Option, L"-t"))
        {
            PWSTR Command[] = { L"systemctl", L"poweroff" };

            return LxInstanceBooted(L"lxterm", Root) ? RunCommand("root", "/", TRUE, ARRAYSIZE(Command), Command) : 0;
        }
        else if ((!wcscmp(Option, L"--user") || !wcscmp(Option, L"-u")) && HasValue)
        {
            User = LxToUtf8(argv[++Index]);
        }
        else if (!wcscmp(Option, L"--cd") && HasValue)
        {
            Index++;
            Directory = LxToUtf8(!wcscmp(argv[Index], L"~") ? L"/root" : argv[Index]);
        }
        else if ((!wcscmp(Option, L"--distribution") || !wcscmp(Option, L"-d")) && HasValue)
        {
            Index++;
        }
        else if (!wcscmp(Option, L"--exec") || !wcscmp(Option, L"-e"))
        {
            Direct = TRUE;
            Index++;
            break;
        }
        else if (!wcscmp(Option, L"--"))
        {
            Index++;
            break;
        }
        else if (Option[0] == L'-')
        {
            fwprintf(stderr, L"wsl: %ls is not known here.\n\n", Option);
            return Usage(stderr);
        }
        else
        {
            break;
        }
    }

    if (!IsInstalled())
    {
        fwprintf(stderr, L"No Linux system is installed. Type wsl --install to install Ubuntu.\n");
        return 1;
    }
    if (Index < argc)
        return RunCommand(User, Directory, Direct, argc - Index, argv + Index);
    if ((User != NULL) || (Directory != NULL))
    {
        PWSTR Shell[] = { L"/bin/bash", L"-l" };

        return RunCommand(User, Directory, TRUE, ARRAYSIZE(Shell), Shell);
    }
    return OpenTerminal(L"");
}
