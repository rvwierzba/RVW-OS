/*
 * PROJECT:     RVW OS Explorer Frame
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Open the folders in the file manager
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "precomp.h"
#include <knownfolders.h>
#include <lmcons.h>
#include <atlconv.h>
#include <dwmapi.h>
#include <winternl.h>
#include "filemanager.h"

#define FILE_MANAGER    L"%SystemRoot%\\Orbit\\Orbit.exe"
#define MAX_LONG_PATH   0x7FFF
#define REPLY_MS        2000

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

/* The arguments as the BinaryReader of .NET reads them: their number, and each one after its length in 7 bit groups */
static BOOL
PackArguments(INT Count, PWSTR *Arguments, CSimpleArray<BYTE> &Packet)
{
    INT i;

    for (i = 0; i < (INT)sizeof(Count); i++)
    {
        BYTE Part = (BYTE)(Count >> (8 * i));
        if (!Packet.Add(Part))
            return FALSE;
    }
    for (i = 0; i < Count; i++)
    {
        CStringA Text(CW2A(Arguments[i], CP_UTF8));
        UINT Length = Text.GetLength();
        do
        {
            BYTE Part = (BYTE)((Length & 0x7F) | (Length > 0x7F ? 0x80 : 0));
            if (!Packet.Add(Part))
                return FALSE;
        } while (Length >>= 7);
        for (INT k = 0; k < Text.GetLength(); k++)
        {
            BYTE Part = (BYTE)Text[k];
            if (!Packet.Add(Part))
                return FALSE;
        }
    }
    return TRUE;
}

static BOOL
IsElevated(HANDLE Process)
{
    TOKEN_ELEVATION Elevation = {};
    DWORD Length = 0;
    HANDLE Token;

    if (!OpenProcessToken(Process, TOKEN_QUERY, &Token))
        return -1;
    if (!GetTokenInformation(Token, TokenElevation, &Elevation, sizeof(Elevation), &Length))
        Elevation.TokenIsElevated = -1;
    CloseHandle(Token);
    return Elevation.TokenIsElevated;
}

/* Hand the arguments to the file manager that is already running, without starting its program again */
static HRESULT
SendToRunning(INT Count, PWSTR *Arguments, HANDLE *Process, BOOL SameRights)
{
    WCHAR User[UNLEN + 1], Name[UNLEN + 64];
    DWORD Length = _countof(User), Session = 0, Server = 0, Done = 0;
    CSimpleArray<BYTE> Packet;
    OVERLAPPED Reading = {};
    BYTE Reply = 0;
    HRESULT hr = S_OK;
    CHandle Pipe, Event, Running;
    HANDLE File;

    if (!PackArguments(Count, Arguments, Packet))
        return E_OUTOFMEMORY;
    if (!GetUserNameW(User, &Length) || !ProcessIdToSessionId(GetCurrentProcessId(), &Session))
        return HRESULT_FROM_WIN32(GetLastError());
    hr = StringCchPrintfW(Name, _countof(Name), L"\\\\.\\pipe\\RvwFiles-%lu-%s", Session, User);
    if (FAILED(hr))
        return hr;
    for (INT Try = 0; ; Try++)
    {
        File = CreateFileW(Name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL);
        if (File != INVALID_HANDLE_VALUE)
            break;
        if (GetLastError() != ERROR_PIPE_BUSY || Try > 3 || !WaitNamedPipeW(Name, REPLY_MS))
            return HRESULT_FROM_WIN32(GetLastError());
    }
    Pipe.Attach(File);
    Event.Attach(CreateEventW(NULL, TRUE, FALSE, NULL));
    if (!Event)
        return HRESULT_FROM_WIN32(GetLastError());

    AllowSetForegroundWindow(ASFW_ANY);
    if (GetNamedPipeServerProcessId(Pipe, &Server))
        Running.Attach(OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, Server));
    /* A file that was opened as administrator is saved as one */
    if (SameRights && (!Running || IsElevated(Running) != IsElevated(GetCurrentProcess())))
        return E_ACCESSDENIED;

    Reading.hEvent = Event;
    if (!WriteFile(Pipe, Packet.GetData(), Packet.GetSize(), NULL, &Reading) && GetLastError() != ERROR_IO_PENDING)
        hr = HRESULT_FROM_WIN32(GetLastError());
    else if (!GetOverlappedResultEx(Pipe, &Reading, &Done, REPLY_MS, FALSE))
        hr = HRESULT_FROM_WIN32(GetLastError());
    if (SUCCEEDED(hr) && !ReadFile(Pipe, &Reply, sizeof(Reply), NULL, &Reading) && GetLastError() != ERROR_IO_PENDING)
        hr = HRESULT_FROM_WIN32(GetLastError());
    else if (SUCCEEDED(hr))
    {
        /* One that is still starting answers later, and opens the folder then */
        if (!GetOverlappedResultEx(Pipe, &Reading, &Done, REPLY_MS, FALSE))
            hr = GetLastError() == WAIT_TIMEOUT ? S_OK : HRESULT_FROM_WIN32(GetLastError());
        else
            hr = Done == sizeof(Reply) && Reply == 1 ? S_OK : E_FAIL;
    }
    if (CancelIoEx(Pipe, &Reading))
        GetOverlappedResult(Pipe, &Reading, &Done, TRUE);
    if (SUCCEEDED(hr) && Process)
        *Process = Running.Detach();
    return hr;
}

static BOOL CALLBACK
FindShownWindow(HWND Window, LPARAM Context)
{
    DWORD *Process = (DWORD *)Context, Owner;
    DWORD Cloaked = 0;
    RECT Rect;

    GetWindowThreadProcessId(Window, &Owner);
    if (Owner != *Process || !IsWindowVisible(Window) || !GetWindowRect(Window, &Rect) || IsRectEmpty(&Rect) ||
        (SUCCEEDED(DwmGetWindowAttribute(Window, DWMWA_CLOAKED, &Cloaked, sizeof(Cloaked))) && Cloaked))
    {
        return TRUE;
    }
    *Process = 0;
    return FALSE;
}

static ULONGLONG
GetProcessStart(DWORD Id, DWORD *Parent)
{
    CHandle Process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, Id));
    ULONG_PTR Basic[sizeof(PROCESS_BASIC_INFORMATION) / sizeof(ULONG_PTR)];
    FILETIME Start, Unused[3];

    if (!Process || !GetProcessTimes(Process, &Start, &Unused[0], &Unused[1], &Unused[2]))
        return 0;
    if (Parent)
    {
        if (!NT_SUCCESS(NtQueryInformationProcess(Process, ProcessBasicInformation, Basic, sizeof(Basic), NULL)))
            return 0;
        *Parent = (DWORD)Basic[_countof(Basic) - 1];
    }
    return ((ULONGLONG)Start.dwHighDateTime << 32) | Start.dwLowDateTime;
}

/* A program that starts with the system and shows no window of its own opens a folder that nobody asked for */
BOOL
FileManager_IsUnasked(VOID)
{
    const ULONGLONG Second = 10000000;
    DWORD Shell = 0, Id = GetCurrentProcessId(), Parent, Shown;
    ULONGLONG ShellStart, Start = 0, Now;
    WCHAR Program[MAX_PATH];

    GetWindowThreadProcessId(GetShellWindow(), &Shell);
    if (!Shell || Shell == Id)
        return FALSE;
    ShellStart = GetProcessStart(Shell, NULL);
    GetSystemTimeAsFileTime((FILETIME *)&Now);
    if (!ShellStart || Now < ShellStart || Now - ShellStart > 180 * Second)
        return FALSE;
    /* The one that asks may be a helper, such as explorer.exe with a folder, so the one that the shell started counts */
    for (INT Level = 0; Level < 16; Level++)
    {
        ULONGLONG Older = GetProcessStart(Id, &Parent);

        if (!Older || (Start && Older > Start))
            return FALSE;
        Start = Older;
        Shown = Id;
        EnumWindows(FindShownWindow, (LPARAM)&Shown);
        if (!Shown)
            return FALSE;
        if (Parent == Shell)
        {
            /* The shell itself opens the folders that the user clicks this way */
            if (!Level && GetModuleFileNameW(NULL, Program, _countof(Program)) && !_wcsicmp(PathFindFileNameW(Program), L"explorer.exe"))
                return FALSE;
            return Start > ShellStart && Start - ShellStart < 30 * Second;
        }
        Id = Parent;
    }
    return FALSE;
}

/*************************************************************************
 * RvwShowFileManager			[BROWSEUI.900]
 *
 * Hand a command line of the file manager to the one that is running. Fails when there is none.
 */
extern "C" HRESULT WINAPI
RvwShowFileManager(PCWSTR Command, HANDLE *Process)
{
    WCHAR Program[MAX_PATH];
    HRESULT hr = E_INVALIDARG;
    INT Count = 0;
    PWSTR *Arguments;

    if (Process)
        *Process = NULL;
    if (!ExpandEnvironmentStringsW(FILE_MANAGER, Program, _countof(Program)))
        return HRESULT_FROM_WIN32(GetLastError());
    Arguments = CommandLineToArgvW(Command, &Count);
    if (!Arguments)
        return HRESULT_FROM_WIN32(GetLastError());
    if (Count && !_wcsicmp(Arguments[0], Program))
    {
        BOOL Edit = Count > 1 && !_wcsicmp(Arguments[1], L"--edit");

        hr = !Edit && FileManager_IsUnasked() ? S_OK : SendToRunning(Count - 1, Arguments + 1, Process, Edit);
    }
    LocalFree(Arguments);
    return hr;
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

    if (SUCCEEDED(RvwShowFileManager(Command, NULL)))
        return S_OK;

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
