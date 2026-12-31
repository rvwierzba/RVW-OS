/*
 * PROJECT:     RVW OS text files
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Give the programs that call notepad.exe the text window of Orbit, and the ones without a file Logseq Note
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include <stdarg.h>

#include <windef.h>
#include <winbase.h>
#include <winuser.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <browseui_undoc.h>

/* The way of the old program to say a file: no quotation marks are needed, not even around spaces */
static BOOL
GetFile(_Out_writes_(Size) PWSTR File, _In_ SIZE_T Size)
{
    PCWSTR Text = PathGetArgsW(GetCommandLineW());
    SIZE_T Length;

    while (*Text == L' ' || *Text == L'\t')
        Text++;
    while (*Text == L'/' && Text[1] && (!Text[2] || Text[2] == L' ' || !StrCmpNIW(Text + 1, L"pt", 2)))
    {
        while (*Text && *Text != L' ')
            Text++;
        while (*Text == L' ')
            Text++;
    }
    if (*Text == L'"')
    {
        Text++;
        Length = wcscspn(Text, L"\"");
    }
    else
    {
        Length = wcslen(Text);
        while (Length && Text[Length - 1] == L' ')
            Length--;
    }
    return Length && SUCCEEDED(StringCchCopyNW(File, Size, Text, Length));
}

/* A program that waits for notepad.exe waits for the window */
static BOOL
Run(_In_ PCWSTR Program, _In_opt_ PCWSTR Option, _In_opt_ PCWSTR File, _In_ BOOL Wait)
{
    static WCHAR CommandLine[32768];
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;

    if (!PathFileExistsW(Program) ||
        FAILED(StringCchPrintfW(CommandLine, ARRAYSIZE(CommandLine), File ? L"\"%s\" %s \"%s\"" : L"\"%s\" %s", Program,
                                Option ? Option : L"", File)))
        return FALSE;
    GetStartupInfoW(&Startup);
    Startup.lpReserved = NULL;
    Startup.cbReserved2 = 0;
    Startup.lpReserved2 = NULL;
    Startup.dwFlags &= STARTF_USESHOWWINDOW;
    if (!CreateProcessW(Program, CommandLine, NULL, NULL, FALSE, 0, NULL, NULL, &Startup, &Process))
        return FALSE;
    AllowSetForegroundWindow(Process.dwProcessId);
    if (Wait)
        WaitForSingleObject(Process.hProcess, INFINITE);
    CloseHandle(Process.hThread);
    CloseHandle(Process.hProcess);
    return TRUE;
}

/* The one that shows the folders is ready already, and opens the window sooner than a new one */
static BOOL
ShowInRunning(_In_ PCWSTR Program, _In_opt_ PCWSTR File)
{
    static WCHAR CommandLine[32768], Path[32768];
    WCHAR Name[32];
    HANDLE Handles[2] = { NULL, NULL };
    BOOL Shown;

    if (File && !GetFullPathNameW(File, ARRAYSIZE(Path), Path, NULL))
        return FALSE;
    StringCchPrintfW(Name, ARRAYSIZE(Name), L"RvwNote-%lu", GetCurrentProcessId());
    if (FAILED(StringCchPrintfW(CommandLine, ARRAYSIZE(CommandLine), File ? L"\"%s\" --edit \"%s\" --done %s" : L"\"%s\" --edit%s --done %s",
                                Program, File ? Path : L"", Name)))
        return FALSE;
    Handles[0] = CreateEventW(NULL, TRUE, FALSE, Name);
    Shown = Handles[0] && SUCCEEDED(RvwShowFileManager(CommandLine, &Handles[1]));
    if (Shown)
        WaitForMultipleObjects(Handles[1] ? 2 : 1, Handles, FALSE, INFINITE);
    if (Handles[0])
        CloseHandle(Handles[0]);
    if (Handles[1])
        CloseHandle(Handles[1]);
    return Shown;
}

int WINAPI
wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPWSTR lpCmdLine, _In_ int nShowCmd)
{
    WCHAR Notes[MAX_PATH], Orbit[MAX_PATH], Message[512];
    static WCHAR File[32768];
    BOOL HasFile = GetFile(File, ARRAYSIZE(File));

    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(nShowCmd);

    if (!HasFile && SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, Notes)) &&
        PathAppendW(Notes, L"Programs\\Logseq\\Logseq.exe") && Run(Notes, NULL, NULL, FALSE))
        return 0;
    if (GetSystemWindowsDirectoryW(Orbit, ARRAYSIZE(Orbit)) && PathAppendW(Orbit, L"Orbit\\Orbit.exe") &&
        (ShowInRunning(Orbit, HasFile ? File : NULL) || Run(Orbit, L"--edit", HasFile ? File : NULL, TRUE)))
        return 0;
    LoadStringW(hInstance, 513, Message, ARRAYSIZE(Message));
    MessageBoxW(NULL, Message, NULL, MB_OK | MB_ICONERROR);
    return 1;
}
