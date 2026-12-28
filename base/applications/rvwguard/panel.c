/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Antivirus window, scans started by the user and warnings
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "rvwguard.h"

#define ID_SCAN_FILES   1001
#define ID_SCAN_FOLDER  1002
#define ID_UPDATE       1003
#define ID_SWITCH       1004
#define ID_QUARANTINE   1005

typedef struct _WORK
{
    PCWSTR Path;
    HANDLE Cancel;
    HANDLE Thread;
    BOOL UpdateOnly;
    BOOL Succeeded;
    SCAN_RESULT Result;
} WORK, *PWORK;

VOID
GuardText(_Out_writes_(Size) PWSTR Text, _In_ SIZE_T Size, _In_ UINT Id, ...)
{
    WCHAR Format[512];
    va_list Arguments;

    Text[0] = UNICODE_NULL;
    if (!LoadStringW(GetModuleHandleW(NULL), Id, Format, ARRAYSIZE(Format)))
        return;
    va_start(Arguments, Id);
    StringCchVPrintfW(Text, Size, Format, Arguments);
    va_end(Arguments);
}

static INT
ShowMessage(_In_opt_ HWND Owner, _In_ PCWSTR Icon, _In_ PCWSTR Heading, _In_opt_ PCWSTR Text, _In_ BOOL Quarantine)
{
    TASKDIALOGCONFIG Config = { sizeof(Config) };
    TASKDIALOG_BUTTON Button = { ID_QUARANTINE };
    WCHAR Label[128];
    INT Pressed = 0;

    Config.hwndParent = Owner;
    Config.hInstance = GetModuleHandleW(NULL);
    Config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    Config.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    Config.pszWindowTitle = MAKEINTRESOURCEW(IDS_TITLE);
    Config.pszMainIcon = Icon;
    Config.pszMainInstruction = Heading;
    Config.pszContent = Text;
    if (Quarantine)
    {
        GuardText(Label, ARRAYSIZE(Label), IDS_QUARANTINE);
        Button.pszButtonText = Label;
        Config.pButtons = &Button;
        Config.cButtons = 1;
    }
    TaskDialogIndirect(&Config, &Pressed, NULL, NULL);
    if (Pressed == ID_QUARANTINE)
        ShellExecuteW(NULL, L"open", GuardQuarantine(), NULL, NULL, SW_SHOWNORMAL);
    return Pressed;
}

VOID
ShowFound(_In_opt_ HWND Owner, _In_ const SCAN_RESULT *Result)
{
    WCHAR Heading[256], Text[1024];

    GuardText(Heading, ARRAYSIZE(Heading), Result->Moved == Result->Found ? IDS_FOUND : IDS_KEPT, Result->Found);
    GuardText(Text, ARRAYSIZE(Text), IDS_FOUND_TEXT, Result->First, Result->Threat);
    MessageBeep(MB_ICONWARNING);
    ShowMessage(Owner, TD_WARNING_ICON, Heading, Text, TRUE);
}

static DWORD WINAPI
WorkThread(_In_ PVOID Parameter)
{
    PWORK Work = Parameter;

    Work->Succeeded = !Work->UpdateOnly && GuardHasSignatures();
    if (!Work->Succeeded)
    {
        Work->Succeeded = GuardUpdate(Work->Cancel);
        if (Work->Succeeded && Work->UpdateOnly)
            GuardUpdateEngine();
    }
    if (Work->Succeeded && !Work->UpdateOnly)
        Work->Succeeded = GuardScan(&Work->Path, 1, FALSE, Work->Cancel, &Work->Result);
    return 0;
}

static HRESULT CALLBACK
WorkCallback(HWND Window, UINT Message, WPARAM wParam, LPARAM lParam, LONG_PTR Data)
{
    PWORK Work = (PWORK)Data;

    if (Message == TDN_CREATED)
        SendMessageW(Window, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
    if (Message == TDN_TIMER && WaitForSingleObject(Work->Thread, 0) == WAIT_OBJECT_0)
        SendMessageW(Window, TDM_CLICK_BUTTON, IDOK, 0);
    return S_OK;
}

/* Returns FALSE when the user cancelled */
static BOOL
DoWork(_In_opt_ HWND Owner, _Inout_ PWORK Work)
{
    TASKDIALOGCONFIG Config = { sizeof(Config) };
    WCHAR Text[512];
    BOOL Finished;

    Work->Cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    Work->Thread = CreateThread(NULL, 0, WorkThread, Work, 0, NULL);
    if (!Work->Thread)
        return FALSE;
    GuardText(Text, ARRAYSIZE(Text), Work->UpdateOnly || !GuardHasSignatures() ? IDS_UPDATING : IDS_SCANNING);
    Config.hwndParent = Owner;
    Config.hInstance = GetModuleHandleW(NULL);
    Config.dwFlags = TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_CALLBACK_TIMER | TDF_ALLOW_DIALOG_CANCELLATION | TDF_CAN_BE_MINIMIZED;
    Config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    Config.pszWindowTitle = MAKEINTRESOURCEW(IDS_TITLE);
    Config.pszMainIcon = MAKEINTRESOURCEW(IDI_GUARD);
    Config.pszMainInstruction = Text;
    Config.pszContent = Work->Path;
    Config.pfCallback = WorkCallback;
    Config.lpCallbackData = (LONG_PTR)Work;
    TaskDialogIndirect(&Config, NULL, NULL, NULL);
    Finished = WaitForSingleObject(Work->Thread, 0) == WAIT_OBJECT_0;
    SetEvent(Work->Cancel);
    WaitForSingleObject(Work->Thread, INFINITE);
    CloseHandle(Work->Thread);
    CloseHandle(Work->Cancel);
    return Finished;
}

/* Returns TRUE when the scan reached its end */
static BOOL
ScanWithWindow(_In_opt_ HWND Owner, _In_ PCWSTR Path)
{
    WORK Work = { Path };
    WCHAR Heading[256], Text[512];

    if (!DoWork(Owner, &Work) && !Work.Result.Found)
        return FALSE;
    if (Work.Result.Found)
    {
        ShowFound(Owner, &Work.Result);
        return Work.Succeeded;
    }
    GuardText(Heading, ARRAYSIZE(Heading), Work.Succeeded ? IDS_CLEAN : IDS_FAILED);
    GuardText(Text, ARRAYSIZE(Text), IDS_FAILED_TEXT);
    ShowMessage(Owner, Work.Succeeded ? MAKEINTRESOURCEW(IDI_GUARD) : TD_ERROR_ICON, Heading,
                Work.Succeeded ? Path : Text, FALSE);
    return Work.Succeeded;
}

INT
RunScan(_In_ PCWSTR Path)
{
    ScanWithWindow(NULL, Path);
    return 0;
}

static VOID
FormatDay(_In_ PCWSTR Name, _Out_writes_(Size) PWSTR Text, _In_ INT Size)
{
    ULARGE_INTEGER Value;
    FILETIME Time, Local;
    SYSTEMTIME System;
    WCHAR Hour[32];

    Value.QuadPart = GuardReadTime(Name);
    Time.dwLowDateTime = Value.LowPart;
    Time.dwHighDateTime = Value.HighPart;
    if (!Value.QuadPart || !FileTimeToLocalFileTime(&Time, &Local) || !FileTimeToSystemTime(&Local, &System) ||
        !GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &System, NULL, Text, Size))
    {
        GuardText(Text, Size, IDS_NEVER);
        return;
    }
    if (GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &System, NULL, Hour, ARRAYSIZE(Hour)))
    {
        StringCchCatW(Text, Size, L" ");
        StringCchCatW(Text, Size, Hour);
    }
}

INT
RunPanel(VOID)
{
    static const UINT Ids[] = { ID_SCAN_FILES, ID_SCAN_FOLDER, ID_UPDATE, ID_SWITCH, ID_QUARANTINE };
    static const UINT Labels[] = { IDS_SCAN_FILES, IDS_SCAN_FOLDER, IDS_UPDATE, 0, IDS_QUARANTINE };

    for (;;)
    {
        BOOL Enabled = GuardEnabled(), Ready = GuardHasSignatures();
        WCHAR Texts[ARRAYSIZE(Ids)][128], Status[512], Updated[64], Scanned[64], Version[64], Path[MAX_PATH];
        TASKDIALOGCONFIG Config = { sizeof(Config) };
        TASKDIALOG_BUTTON Buttons[ARRAYSIZE(Ids)];
        INT Pressed = 0;

        for (ULONG i = 0; i < ARRAYSIZE(Ids); i++)
        {
            GuardText(Texts[i], ARRAYSIZE(Texts[i]), Labels[i] ? Labels[i] : Enabled ? IDS_TURN_OFF : IDS_TURN_ON);
            Buttons[i].nButtonID = Ids[i];
            Buttons[i].pszButtonText = Texts[i];
        }
        GuardEngineVersion(Version, ARRAYSIZE(Version));
        FormatDay(VALUE_LAST_UPDATE, Updated, ARRAYSIZE(Updated));
        FormatDay(VALUE_LAST_SCAN, Scanned, ARRAYSIZE(Scanned));
        GuardText(Status, ARRAYSIZE(Status), Enabled && !Ready ? IDS_PREPARING_TEXT : IDS_STATUS, Updated, Scanned, Version);
        Config.hInstance = GetModuleHandleW(NULL);
        Config.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_CAN_BE_MINIMIZED;
        Config.dwCommonButtons = TDCBF_CLOSE_BUTTON;
        Config.pszWindowTitle = MAKEINTRESOURCEW(IDS_TITLE);
        Config.pszMainIcon = Enabled ? MAKEINTRESOURCEW(IDI_GUARD) : TD_WARNING_ICON;
        Config.pszMainInstruction = MAKEINTRESOURCEW(!Enabled ? IDS_DISABLED : Ready ? IDS_PROTECTED : IDS_PREPARING);
        Config.pszContent = Status;
        Config.pButtons = Buttons;
        Config.cButtons = ARRAYSIZE(Buttons);
        Config.nDefaultButton = ID_SCAN_FILES;
        if (FAILED(TaskDialogIndirect(&Config, &Pressed, NULL, NULL)))
            return 1;

        switch (Pressed)
        {
            case ID_SCAN_FILES:
                if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, Path)) &&
                    ScanWithWindow(NULL, Path))
                    GuardWriteTime(VALUE_LAST_SCAN, GuardNow());
                break;

            case ID_SCAN_FOLDER:
            {
                WCHAR Title[128];
                BROWSEINFOW Browse = { NULL, NULL, NULL, Title, BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE };
                PIDLIST_ABSOLUTE Folder;

                GuardText(Title, ARRAYSIZE(Title), IDS_CHOOSE_FOLDER);
                Folder = SHBrowseForFolderW(&Browse);
                if (Folder && SHGetPathFromIDListW(Folder, Path))
                    ScanWithWindow(NULL, Path);
                CoTaskMemFree(Folder);
                break;
            }

            case ID_UPDATE:
            {
                WORK Work = { NULL };
                WCHAR Heading[256];

                Work.UpdateOnly = TRUE;
                if (!DoWork(NULL, &Work))
                    break;
                GuardText(Heading, ARRAYSIZE(Heading), Work.Succeeded ? IDS_UPDATED : IDS_UPDATE_FAILED);
                ShowMessage(NULL, Work.Succeeded ? MAKEINTRESOURCEW(IDI_GUARD) : TD_WARNING_ICON, Heading, NULL, FALSE);
                break;
            }

            case ID_SWITCH:
                GuardEnable(!Enabled);
                break;

            case ID_QUARANTINE:
                ShellExecuteW(NULL, L"open", GuardQuarantine(), NULL, NULL, SW_SHOWNORMAL);
                return 0;

            default:
                return 0;
        }
    }
}

INT WINAPI
wWinMain(_In_ HINSTANCE Instance, _In_opt_ HINSTANCE Previous, _In_ PWSTR CommandLine, _In_ INT Show)
{
    INITCOMMONCONTROLSEX Controls = { sizeof(Controls), ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS };
    INT Count = 0, Result;
    PWSTR *Arguments = CommandLineToArgvW(GetCommandLineW(), &Count);

    if (!Arguments)
        return 1;
    if (Count > 1 && !lstrcmpiW(Arguments[1], L"/background"))
        return RunGuard();
    InitCommonControlsEx(&Controls);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (!GuardDirectories())
        return 1;
    /* Tests a downloaded engine by hand: rvwguard /engine clamav-1.5.5.win.x64.msi 1.5.5 */
    if (Count > 3 && !lstrcmpiW(Arguments[1], L"/engine"))
        return !GuardAdoptEngine(Arguments[2], Arguments[3]);
    Result = Count > 2 && !lstrcmpiW(Arguments[1], L"/scan") ? RunScan(Arguments[2]) : RunPanel();
    CoUninitialize();
    return Result;
}
