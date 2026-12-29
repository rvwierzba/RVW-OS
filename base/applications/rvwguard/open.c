/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Checks a program that came from the internet before Windows Shell opens it
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "rvwguard.h"
#include <softpub.h>
#include <wintrust.h>

/* Written next to a file that was checked, with its size and time: a file that changed is checked again */
#define MARK_STREAM L":RVW.Checked"
#define ZONE_STREAM L":Zone.Identifier"

typedef struct _CHECK
{
    PCWSTR Path;
    HANDLE Cancel;
    HANDLE Thread;
    BOOL Scanned;
    SCAN_RESULT Result;
} CHECK, *PCHECK;

static BOOL
HasExtension(_In_ PCWSTR Extension, _In_reads_(Count) PCWSTR const *List, _In_ ULONG Count)
{
    for (ULONG i = 0; i < Count; i++)
    {
        if (!_wcsicmp(Extension, List[i]))
            return TRUE;
    }
    return FALSE;
}

BOOL
GuardIsProgram(_In_ PCWSTR Path)
{
    static const PCWSTR Programs[] = { L".exe", L".msi", L".msp", L".scr", L".com", L".pif", L".bat", L".cmd", L".ps1", L".vbs",
                                       L".vbe", L".js", L".jse", L".wsf", L".hta", L".cpl", L".jar", L".reg" };

    return HasExtension(PathFindExtensionW(Path), Programs, ARRAYSIZE(Programs));
}

/* photo.jpg.exe, or a name that a hidden character writes backwards */
BOOL
GuardIsDisguised(_In_ PCWSTR Path)
{
    static const PCWSTR Documents[] = { L".jpg", L".jpeg", L".png", L".gif", L".bmp", L".webp", L".pdf", L".doc", L".docx",
                                        L".xls", L".xlsx", L".ppt", L".pptx", L".txt", L".rtf", L".mp3", L".mp4", L".avi",
                                        L".mkv", L".htm", L".html", L".csv", L".xml" };
    WCHAR Name[MAX_PATH];

    if (!GuardIsProgram(Path))
        return FALSE;
    StringCchCopyW(Name, ARRAYSIZE(Name), PathFindFileNameW(Path));
    if (wcschr(Name, 0x202E) || wcschr(Name, 0x202D) || wcschr(Name, 0x2067))
        return TRUE;
    PathRemoveExtensionW(Name);
    PathRemoveBlanksW(Name);
    return HasExtension(PathFindExtensionW(Name), Documents, ARRAYSIZE(Documents));
}

static BOOL
FileState(_In_ PCWSTR Path, _Out_writes_(Size) PSTR Text, _In_ SIZE_T Size)
{
    WIN32_FILE_ATTRIBUTE_DATA Data;

    /* The time the file was made too, because writing the mark can touch the other one */
    return GetFileAttributesExW(Path, GetFileExInfoStandard, &Data) &&
           SUCCEEDED(StringCchPrintfA(Text, Size, "%08lx%08lx %08lx%08lx", Data.nFileSizeHigh, Data.nFileSizeLow,
                                      Data.ftLastWriteTime.dwHighDateTime, Data.ftLastWriteTime.dwLowDateTime));
}

VOID
GuardMarkClean(_In_ PCWSTR Path)
{
    WCHAR Stream[MAX_PATH + 32];
    CHAR State[64];
    FILETIME Times[3];
    DWORD Written;
    HANDLE File, Mark;

    if (!GuardIsProgram(Path) || !FileState(Path, State, ARRAYSIZE(State)) ||
        FAILED(StringCchPrintfW(Stream, ARRAYSIZE(Stream), L"%s" MARK_STREAM, Path)))
        return;
    File = CreateFileW(Path, FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, 0, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return;
    GetFileTime(File, &Times[0], &Times[1], &Times[2]);
    Mark = CreateFileW(Stream, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (Mark != INVALID_HANDLE_VALUE)
    {
        WriteFile(Mark, State, (DWORD)strlen(State), &Written, NULL);
        CloseHandle(Mark);
        SetFileTime(File, &Times[0], &Times[1], &Times[2]);
    }
    CloseHandle(File);
}

BOOL
GuardIsMarkedClean(_In_ PCWSTR Path)
{
    WCHAR Stream[MAX_PATH + 32];
    CHAR State[64], Mark[64] = "";
    DWORD Read = 0;
    HANDLE File;

    if (!FileState(Path, State, ARRAYSIZE(State)) ||
        FAILED(StringCchPrintfW(Stream, ARRAYSIZE(Stream), L"%s" MARK_STREAM, Path)))
        return FALSE;
    File = CreateFileW(Stream, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return FALSE;
    ReadFile(File, Mark, sizeof(Mark) - 1, &Read, NULL);
    CloseHandle(File);
    return !strcmp(State, Mark);
}

static BOOL
IsSigned(_In_ PCWSTR Path)
{
    WINTRUST_FILE_INFO File = { sizeof(File), Path };
    WINTRUST_DATA Data = { sizeof(Data) };
    GUID Policy = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    LONG Status;

    Data.dwUIChoice = WTD_UI_NONE;
    Data.fdwRevocationChecks = WTD_REVOKE_NONE;
    Data.dwUnionChoice = WTD_CHOICE_FILE;
    Data.pFile = &File;
    Data.dwStateAction = WTD_STATEACTION_VERIFY;
    Data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
    Status = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &Policy, &Data);
    Data.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &Policy, &Data);
    return Status == ERROR_SUCCESS;
}

static DWORD WINAPI
CheckThread(_In_ PVOID Parameter)
{
    PCHECK Check = Parameter;

    Check->Scanned = GuardScan(&Check->Path, 1, FALSE, Check->Cancel, NULL, &Check->Result);
    return 0;
}

static HRESULT CALLBACK
CheckCallback(HWND Window, UINT Message, WPARAM wParam, LPARAM lParam, LONG_PTR Data)
{
    PCHECK Check = (PCHECK)Data;

    if (Message == TDN_CREATED)
        SendMessageW(Window, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
    if (Message == TDN_TIMER && WaitForSingleObject(Check->Thread, 0) == WAIT_OBJECT_0)
        SendMessageW(Window, TDM_CLICK_BUTTON, IDOK, 0);
    return S_OK;
}

/* FALSE when the user gave up waiting, and with that opening the program */
static BOOL
ScanBeforeOpen(_Inout_ PCHECK Check)
{
    TASKDIALOGCONFIG Config = { sizeof(Config) };
    BOOL Finished = TRUE;

    Check->Cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    Check->Thread = CreateThread(NULL, 0, CheckThread, Check, 0, NULL);
    if (!Check->Thread)
        return TRUE;
    if (WaitForSingleObject(Check->Thread, 700) == WAIT_TIMEOUT)
    {
        Config.hInstance = GetModuleHandleW(NULL);
        Config.dwFlags = TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_CALLBACK_TIMER | TDF_ALLOW_DIALOG_CANCELLATION;
        Config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        Config.pszWindowTitle = MAKEINTRESOURCEW(IDS_TITLE);
        Config.pszMainIcon = MAKEINTRESOURCEW(IDI_GUARD);
        Config.pszMainInstruction = MAKEINTRESOURCEW(IDS_OPEN_CHECKING);
        Config.pszContent = PathFindFileNameW(Check->Path);
        Config.pfCallback = CheckCallback;
        Config.lpCallbackData = (LONG_PTR)Check;
        TaskDialogIndirect(&Config, NULL, NULL, NULL);
        Finished = WaitForSingleObject(Check->Thread, 0) == WAIT_OBJECT_0;
        SetEvent(Check->Cancel);
        WaitForSingleObject(Check->Thread, INFINITE);
    }
    CloseHandle(Check->Thread);
    CloseHandle(Check->Cancel);
    return Finished;
}

/* Windows Shell opens the program when this ends with 0 */
INT
RunOpenCheck(_In_ PCWSTR Path)
{
    static CHECK Check;
    WCHAR Heading[256], Text[1024], Zone[MAX_PATH + 32];
    const BOOL Disguised = GuardIsDisguised(Path);
    BOOL Clean;

    if (!GuardOption(OPTION_BEFORE_OPEN) || !GuardEnabled() || GuardIsExcluded(Path) || !PathFileExistsW(Path))
        return 0;
    Clean = GuardIsMarkedClean(Path);
    if (!Clean && GuardHasSignatures())
    {
        Check.Path = Path;
        if (!ScanBeforeOpen(&Check))
            return 1;
        if (Check.Result.Found)
        {
            ShowFound(NULL, &Check.Result);
            if (!GuardIsExcluded(Path))
                return 1;
        }
        Clean = Check.Scanned;
    }

    if (Disguised || !IsSigned(Path))
    {
        const UINT Detail = Disguised ? IDS_OPEN_DISGUISED_TEXT : Clean ? IDS_OPEN_UNSIGNED_TEXT : IDS_OPEN_UNCHECKED_TEXT;

        GuardText(Heading, ARRAYSIZE(Heading), Disguised ? IDS_OPEN_DISGUISED : IDS_OPEN_UNSIGNED);
        GuardText(Text, ARRAYSIZE(Text), Detail, PathFindFileNameW(Path));
        if (ShowQuestion(NULL, Disguised ? TD_ERROR_ICON : TD_WARNING_ICON, Heading, Text, IDS_OPEN_ANYWAY, IDS_DONT_OPEN, IDNO) != IDYES)
            return 1;
    }
    /* Asked once: without this the file no longer counts as one that has just come from the internet */
    if (SUCCEEDED(StringCchPrintfW(Zone, ARRAYSIZE(Zone), L"%s" ZONE_STREAM, Path)))
        DeleteFileW(Zone);
    return 0;
}
