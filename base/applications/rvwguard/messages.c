/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Texts, warnings, and what each command line starts
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "rvwguard.h"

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

INT
ShowQuestion(_In_opt_ HWND Owner, _In_ PCWSTR Icon, _In_ PCWSTR Heading, _In_opt_ PCWSTR Text, _In_ UINT Yes, _In_ UINT No,
             _In_ INT Default)
{
    TASKDIALOGCONFIG Config = { sizeof(Config) };
    TASKDIALOG_BUTTON Buttons[2] = { { IDYES }, { IDNO } };
    WCHAR Labels[2][128];
    INT Pressed = IDCANCEL;

    GuardText(Labels[0], ARRAYSIZE(Labels[0]), Yes);
    GuardText(Labels[1], ARRAYSIZE(Labels[1]), No);
    Buttons[0].pszButtonText = Labels[0];
    Buttons[1].pszButtonText = Labels[1];
    Config.hwndParent = Owner;
    Config.hInstance = GetModuleHandleW(NULL);
    Config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    Config.pszWindowTitle = MAKEINTRESOURCEW(IDS_TITLE);
    Config.pszMainIcon = Icon;
    Config.pszMainInstruction = Heading;
    Config.pszContent = Text;
    Config.pButtons = Buttons;
    Config.cButtons = ARRAYSIZE(Buttons);
    Config.nDefaultButton = Default;
    if (FAILED(TaskDialogIndirect(&Config, &Pressed, NULL, NULL)))
        return IDCANCEL;
    return Pressed;
}

/* What the engine took away is only told; what it left there is for the user to decide */
VOID
ShowFound(_In_opt_ HWND Owner, _Inout_ PSCAN_RESULT Result)
{
    const BOOL Decide = Result->Moved < Result->Found;
    WCHAR Heading[256], Text[1536];
    PFOUND_ITEM Item = &Result->Items[0];
    INT Answer;

    for (ULONG i = 0; Decide && i < min(Result->Found, MAX_FOUND); i++)
    {
        if (!Result->Items[i].Moved)
        {
            Item = &Result->Items[i];
            break;
        }
    }
    GuardText(Heading, ARRAYSIZE(Heading), Decide ? IDS_DECIDE : IDS_FOUND, Decide ? Result->Found - Result->Moved : Result->Found);
    GuardText(Text, ARRAYSIZE(Text), !Decide ? IDS_FOUND_TEXT : !wcscmp(Item->Threat, THREAT_DISGUISED) ? IDS_DISGUISED_TEXT
              : GuardIsDoubtful(Item->Threat) ? IDS_DOUBTFUL_TEXT : IDS_DECIDE_TEXT, Item->Path, Item->Threat);
    MessageBeep(MB_ICONWARNING);
    if (!Decide)
    {
        if (ShowQuestion(Owner, TD_WARNING_ICON, Heading, Text, IDS_SHOW_QUARANTINE, IDS_CLOSE, IDNO) == IDYES)
        {
            WCHAR Program[MAX_PATH];

            if (GetModuleFileNameW(NULL, Program, ARRAYSIZE(Program)))
                ShellExecuteW(NULL, L"open", Program, L"/quarantine", NULL, SW_SHOWNORMAL);
        }
        return;
    }
    Answer = ShowQuestion(Owner, TD_WARNING_ICON, Heading, Text, IDS_ISOLATE, IDS_KEEP, IDYES);
    if (Answer == IDNO)
    {
        for (ULONG i = 0; i < min(Result->Found, MAX_FOUND); i++)
        {
            if (!Result->Items[i].Moved)
                GuardExclude(Result->Items[i].Path, TRUE);
        }
    }
    /* A window that was only closed decides nothing */
    if (Answer != IDYES)
        return;
    for (ULONG i = 0; i < min(Result->Found, MAX_FOUND); i++)
    {
        if (!Result->Items[i].Moved && GuardIsolate(Result->Items[i].Path, Result->Items[i].Threat))
        {
            Result->Items[i].Moved = TRUE;
            Result->Moved++;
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
    {
        InitCommonControlsEx(&Controls);
        return RunGuard();
    }
    InitCommonControlsEx(&Controls);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (!GuardDirectories())
        return 1;
    /* Tests a downloaded engine by hand: rvwguard /engine clamav-1.5.5.win.x64.msi 1.5.5 */
    if (Count > 3 && !lstrcmpiW(Arguments[1], L"/engine"))
        return !GuardAdoptEngine(Arguments[2], Arguments[3]);
    if (Count > 2 && !lstrcmpiW(Arguments[1], L"/open"))
        Result = RunOpenCheck(Arguments[2]);
    else
        Result = RunPanel(Count > 2 && !lstrcmpiW(Arguments[1], L"/scan") ? Arguments[2] : Count > 1 ? Arguments[1] : NULL);
    CoUninitialize();
    return Result;
}
