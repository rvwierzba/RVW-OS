/*
 * PROJECT:     WinRVW
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Questions to the user, the progress window and the jobs behind both
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "winrvw.h"

std::wstring
Text(UINT Id)
{
    PCWSTR Resource = NULL;
    INT Length = LoadStringW(GetModuleHandleW(NULL), Id, (PWSTR)&Resource, 0);

    return Length > 0 ? std::wstring(Resource, Length) : std::wstring();
}

std::wstring
Format(UINT Id, ...)
{
    WCHAR Buffer[2048];
    va_list Arguments;

    va_start(Arguments, Id);
    StringCchVPrintfW(Buffer, ARRAYSIZE(Buffer), Text(Id).c_str(), Arguments);
    va_end(Arguments);
    return Buffer;
}

std::wstring
SizeText(ULONGLONG Size)
{
    WCHAR Buffer[64];

    StrFormatByteSizeW(Size, Buffer, ARRAYSIZE(Buffer));
    return Buffer;
}

static INT
Message(HWND Owner, PCWSTR Icon, UINT Heading, const std::wstring &Content, TASKDIALOG_COMMON_BUTTON_FLAGS Buttons)
{
    INT Pressed = 0;

    TaskDialog(Owner, GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDS_APP), MAKEINTRESOURCEW(Heading), Content.c_str(),
               Buttons, Icon, &Pressed);
    return Pressed;
}

void
Say(HWND Owner, PCWSTR Icon, UINT Heading, const std::wstring &Content)
{
    Message(Owner, Icon, Heading, Content, TDCBF_OK_BUTTON);
}

bool
Confirm(HWND Owner, UINT Heading, const std::wstring &Content)
{
    return Message(Owner, TD_WARNING_ICON, Heading, Content, TDCBF_YES_BUTTON | TDCBF_NO_BUTTON) == IDYES;
}

static std::wstring
WindowText(HWND Window, INT Id)
{
    HWND Control = GetDlgItem(Window, Id);
    std::wstring Result(GetWindowTextLengthW(Control), L'\0');

    if (!Result.empty())
        GetWindowTextW(Control, &Result[0], (INT)Result.size() + 1);
    return Result;
}

struct QUESTION
{
    UINT Title;
    std::wstring Label;
    std::wstring Value;
    bool Secret;
};

static void
ShowPassword(HWND Dialog, INT Id, bool Show)
{
    HWND Edit = GetDlgItem(Dialog, Id);

    SendMessageW(Edit, EM_SETPASSWORDCHAR, Show ? 0 : 0x25CF, 0);
    InvalidateRect(Edit, NULL, TRUE);
}

static void
Common(HWND Dialog, UINT Title)
{
    HICON Icon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_WINRVW));

    SetWindowTextW(Dialog, Text(Title).c_str());
    SetDlgItemTextW(Dialog, IDOK, Text(IDS_OK).c_str());
    SetDlgItemTextW(Dialog, IDCANCEL, Text(IDS_CANCEL).c_str());
    SendMessageW(Dialog, WM_SETICON, ICON_SMALL, (LPARAM)Icon);
}

static INT_PTR CALLBACK
AskProc(HWND Dialog, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    QUESTION *Question = (QUESTION *)GetWindowLongPtrW(Dialog, DWLP_USER);

    switch (Msg)
    {
        case WM_INITDIALOG:
            Question = (QUESTION *)lParam;
            SetWindowLongPtrW(Dialog, DWLP_USER, lParam);
            Common(Dialog, Question->Title);
            SetDlgItemTextW(Dialog, IDC_LABEL1, Question->Label.c_str());
            SetDlgItemTextW(Dialog, IDC_NAME, Question->Value.c_str());
            SetDlgItemTextW(Dialog, IDC_SHOW, Text(IDS_ADD_SHOW).c_str());
            ShowWindow(GetDlgItem(Dialog, IDC_SHOW), Question->Secret ? SW_SHOW : SW_HIDE);
            if (Question->Secret)
                ShowPassword(Dialog, IDC_NAME, false);
            SendDlgItemMessageW(Dialog, IDC_NAME, EM_SETSEL, 0, -1);
            SetFocus(GetDlgItem(Dialog, IDC_NAME));
            return FALSE;

        case WM_COMMAND:
            if (LOWORD(wParam) == IDC_SHOW)
                ShowPassword(Dialog, IDC_NAME, IsDlgButtonChecked(Dialog, IDC_SHOW) == BST_CHECKED);
            if (LOWORD(wParam) == IDOK)
                Question->Value = WindowText(Dialog, IDC_NAME);
            if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
                EndDialog(Dialog, LOWORD(wParam) == IDOK);
            return TRUE;
    }
    return FALSE;
}

static bool
Ask(HWND Owner, QUESTION &Question)
{
    return DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDD_ASK), Owner, AskProc, (LPARAM)&Question) == 1 &&
           !Question.Value.empty();
}

/* 7z.exe has no way to escape a quote on its command line */
static bool
GoodPassword(HWND Owner, const std::wstring &Password)
{
    if (Password.find(L'"') == std::wstring::npos)
        return true;
    Say(Owner, TD_WARNING_ICON, IDS_PASSWORD_TITLE, Text(IDS_BAD_PASSWORD));
    return false;
}

bool
AskPassword(HWND Owner, const std::wstring &Archive, std::wstring &Password)
{
    QUESTION Question = { IDS_PASSWORD_TITLE, Format(IDS_PASSWORD_LABEL, PathFindFileNameW(Archive.c_str())), L"", true };

    if (!Ask(Owner, Question) || !GoodPassword(Owner, Question.Value))
        return false;
    Password = Question.Value;
    return true;
}

bool
AskText(HWND Owner, UINT Title, UINT Label, std::wstring &Value)
{
    QUESTION Question = { Title, Text(Label), Value, false };

    if (!Ask(Owner, Question))
        return false;
    Value = Question.Value;
    return true;
}

static const PCWSTR FormatExtensions[] = { L".zip", L".7z", L".tar" };

static void
UpdateAddDialog(HWND Dialog, bool Rename)
{
    const INT Type = (INT)SendDlgItemMessageW(Dialog, IDC_FORMAT, CB_GETCURSEL, 0, 0);
    const bool Sfx = Type == 1 && IsDlgButtonChecked(Dialog, IDC_SFX) == BST_CHECKED;

    EnableWindow(GetDlgItem(Dialog, IDC_LEVEL), Type != 2);
    EnableWindow(GetDlgItem(Dialog, IDC_PASSWORD), Type != 2);
    EnableWindow(GetDlgItem(Dialog, IDC_SHOW), Type != 2);
    EnableWindow(GetDlgItem(Dialog, IDC_HIDENAMES), Type == 1);
    EnableWindow(GetDlgItem(Dialog, IDC_SFX), Type == 1);
    EnableWindow(GetDlgItem(Dialog, IDC_VOLUME), !Sfx);
    if (Rename)
    {
        WCHAR Name[MAX_PATH];
        PCWSTR Extension;

        StringCchCopyW(Name, ARRAYSIZE(Name), WindowText(Dialog, IDC_NAME).c_str());
        Extension = PathFindExtensionW(Name);
        for (PCWSTR Known : { L".zip", L".7z", L".tar", L".exe" })
        {
            if (!lstrcmpiW(Extension, Known))
            {
                PathRemoveExtensionW(Name);
                break;
            }
        }
        StringCchCatW(Name, ARRAYSIZE(Name), Sfx ? L".exe" : FormatExtensions[Type]);
        SetDlgItemTextW(Dialog, IDC_NAME, Name);
    }
}

static INT_PTR CALLBACK
AddProc(HWND Dialog, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    static const PCWSTR Volumes[] = { L"10m", L"25m", L"100m", L"700m", L"1g", L"4480m" };
    static const struct { INT Control; UINT Name; } Labels[] =
    {
        { IDC_LABEL1, IDS_ADD_NAME }, { IDC_LABEL2, IDS_ADD_FORMAT }, { IDC_LABEL3, IDS_ADD_LEVEL },
        { IDC_LABEL4, IDS_ADD_VOLUME }, { IDC_LABEL5, IDS_ADD_PASSWORD }, { IDC_SHOW, IDS_ADD_SHOW },
        { IDC_HIDENAMES, IDS_ADD_HIDENAMES }, { IDC_SFX, IDS_ADD_SFX }, { IDC_DELETE, IDS_ADD_DELETE },
        { IDC_BROWSE, IDS_BROWSE },
    };
    ADD_OPTIONS *Options = (ADD_OPTIONS *)GetWindowLongPtrW(Dialog, DWLP_USER);

    switch (Msg)
    {
        case WM_INITDIALOG:
            Options = (ADD_OPTIONS *)lParam;
            SetWindowLongPtrW(Dialog, DWLP_USER, lParam);
            Common(Dialog, IDS_ADD_TITLE);
            for (const auto &Label : Labels)
                SetDlgItemTextW(Dialog, Label.Control, Text(Label.Name).c_str());
            SetDlgItemTextW(Dialog, IDC_COUNT, Format(IDS_ADD_COUNT, (ULONG)Options->Files.size()).c_str());
            for (PCWSTR Name : { L"ZIP", L"7Z", L"TAR" })
                SendDlgItemMessageW(Dialog, IDC_FORMAT, CB_ADDSTRING, 0, (LPARAM)Name);
            for (UINT i = 0; i < 5; i++)
                SendDlgItemMessageW(Dialog, IDC_LEVEL, CB_ADDSTRING, 0, (LPARAM)Text(IDS_LEVEL_FIRST + i).c_str());
            SendDlgItemMessageW(Dialog, IDC_VOLUME, CB_ADDSTRING, 0, (LPARAM)Text(IDS_VOLUME_NONE).c_str());
            for (PCWSTR Volume : Volumes)
                SendDlgItemMessageW(Dialog, IDC_VOLUME, CB_ADDSTRING, 0, (LPARAM)Volume);
            SendDlgItemMessageW(Dialog, IDC_FORMAT, CB_SETCURSEL, Options->Format, 0);
            SendDlgItemMessageW(Dialog, IDC_LEVEL, CB_SETCURSEL, Options->Level, 0);
            SendDlgItemMessageW(Dialog, IDC_VOLUME, CB_SETCURSEL, 0, 0);
            SetDlgItemTextW(Dialog, IDC_NAME, Options->Archive.c_str());
            ShowPassword(Dialog, IDC_PASSWORD, false);
            UpdateAddDialog(Dialog, false);
            return TRUE;

        case WM_COMMAND:
            switch (LOWORD(wParam))
            {
                case IDC_FORMAT:
                    if (HIWORD(wParam) == CBN_SELCHANGE)
                        UpdateAddDialog(Dialog, true);
                    return TRUE;

                case IDC_SFX:
                    UpdateAddDialog(Dialog, true);
                    return TRUE;

                case IDC_SHOW:
                    ShowPassword(Dialog, IDC_PASSWORD, IsDlgButtonChecked(Dialog, IDC_SHOW) == BST_CHECKED);
                    return TRUE;

                case IDC_BROWSE:
                {
                    WCHAR Name[MAX_PATH];
                    OPENFILENAMEW File = { sizeof(File) };

                    StringCchCopyW(Name, ARRAYSIZE(Name), WindowText(Dialog, IDC_NAME).c_str());
                    File.hwndOwner = Dialog;
                    File.lpstrFile = Name;
                    File.nMaxFile = ARRAYSIZE(Name);
                    File.Flags = OFN_EXPLORER | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST;
                    if (GetSaveFileNameW(&File))
                        SetDlgItemTextW(Dialog, IDC_NAME, Name);
                    return TRUE;
                }

                case IDOK:
                    Options->Format = (INT)SendDlgItemMessageW(Dialog, IDC_FORMAT, CB_GETCURSEL, 0, 0);
                    Options->Level = (INT)SendDlgItemMessageW(Dialog, IDC_LEVEL, CB_GETCURSEL, 0, 0);
                    Options->Sfx = Options->Format == 1 && IsDlgButtonChecked(Dialog, IDC_SFX) == BST_CHECKED;
                    Options->Password = Options->Format != 2 ? WindowText(Dialog, IDC_PASSWORD) : L"";
                    if (!GoodPassword(Dialog, Options->Password))
                        return TRUE;
                    Options->HideNames = IsDlgButtonChecked(Dialog, IDC_HIDENAMES) == BST_CHECKED;
                    Options->DeleteFiles = IsDlgButtonChecked(Dialog, IDC_DELETE) == BST_CHECKED;
                    Options->Archive = WindowText(Dialog, IDC_NAME);
                    Options->Volume.clear();
                    if (!Options->Sfx && SendDlgItemMessageW(Dialog, IDC_VOLUME, CB_GETCURSEL, 0, 0) != 0)
                    {
                        /* Typed sizes are megabytes unless they say otherwise */
                        for (WCHAR Character : WindowText(Dialog, IDC_VOLUME))
                        {
                            if (iswdigit(Character) || wcschr(L"bkmgBKMG", Character))
                                Options->Volume += (WCHAR)towlower(Character);
                        }
                        if (!iswdigit(Options->Volume.empty() ? L'x' : Options->Volume[0]))
                            Options->Volume.clear();
                        else if (iswdigit(Options->Volume.back()))
                            Options->Volume += L'm';
                        else if (Options->Volume.size() > 2 && Options->Volume.back() == L'b' &&
                                 !iswdigit(Options->Volume[Options->Volume.size() - 2]))
                            Options->Volume.pop_back();
                    }
                    if (Options->Archive.empty())
                        return TRUE;
                    EndDialog(Dialog, 1);
                    return TRUE;

                case IDCANCEL:
                    EndDialog(Dialog, 0);
                    return TRUE;
            }
            break;
    }
    return FALSE;
}

bool
AskAdd(HWND Owner, ADD_OPTIONS &Options)
{
    return DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDD_ADD), Owner, AddProc, (LPARAM)&Options) == 1;
}

static INT CALLBACK
BrowseCallback(HWND Window, UINT Msg, LPARAM lParam, LPARAM Data)
{
    if (Msg == BFFM_INITIALIZED)
        SendMessageW(Window, BFFM_SETSELECTIONW, TRUE, Data);
    return 0;
}

static INT_PTR CALLBACK
ExtractProc(HWND Dialog, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    EXTRACT_OPTIONS *Options = (EXTRACT_OPTIONS *)GetWindowLongPtrW(Dialog, DWLP_USER);

    switch (Msg)
    {
        case WM_INITDIALOG:
            Options = (EXTRACT_OPTIONS *)lParam;
            SetWindowLongPtrW(Dialog, DWLP_USER, lParam);
            Common(Dialog, IDS_EXTRACT_TITLE);
            SetDlgItemTextW(Dialog, IDC_LABEL1, Text(IDS_EXTRACT_FOLDER).c_str());
            SetDlgItemTextW(Dialog, IDC_LABEL2, Text(IDS_EXTRACT_EXISTING).c_str());
            SetDlgItemTextW(Dialog, IDC_BROWSE, Text(IDS_BROWSE).c_str());
            SetDlgItemTextW(Dialog, IDC_OPENFOLDER, Text(IDS_EXTRACT_OPEN).c_str());
            SetDlgItemTextW(Dialog, IDC_NAME, Options->Folder.c_str());
            for (UINT i = 0; i < 3; i++)
                SendDlgItemMessageW(Dialog, IDC_OVERWRITE, CB_ADDSTRING, 0, (LPARAM)Text(IDS_OVERWRITE_FIRST + i).c_str());
            SendDlgItemMessageW(Dialog, IDC_OVERWRITE, CB_SETCURSEL, 0, 0);
            CheckDlgButton(Dialog, IDC_OPENFOLDER, BST_CHECKED);
            return TRUE;

        case WM_COMMAND:
            switch (LOWORD(wParam))
            {
                case IDC_BROWSE:
                {
                    const std::wstring Title = Text(IDS_CHOOSE_FOLDER), Start = WindowText(Dialog, IDC_NAME);
                    WCHAR Path[MAX_PATH];
                    BROWSEINFOW Browse = { Dialog, NULL, NULL, Title.c_str(), BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE,
                                           BrowseCallback, (LPARAM)Start.c_str() };
                    PIDLIST_ABSOLUTE Folder = SHBrowseForFolderW(&Browse);

                    if (Folder && SHGetPathFromIDListW(Folder, Path))
                        SetDlgItemTextW(Dialog, IDC_NAME, Path);
                    CoTaskMemFree(Folder);
                    return TRUE;
                }

                case IDOK:
                    Options->Folder = WindowText(Dialog, IDC_NAME);
                    Options->Overwrite = (INT)SendDlgItemMessageW(Dialog, IDC_OVERWRITE, CB_GETCURSEL, 0, 0);
                    Options->OpenFolder = IsDlgButtonChecked(Dialog, IDC_OPENFOLDER) == BST_CHECKED;
                    if (!Options->Folder.empty())
                        EndDialog(Dialog, 1);
                    return TRUE;

                case IDCANCEL:
                    EndDialog(Dialog, 0);
                    return TRUE;
            }
            break;
    }
    return FALSE;
}

bool
AskExtract(HWND Owner, EXTRACT_OPTIONS &Options)
{
    return DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDD_EXTRACT), Owner, ExtractProc,
                           (LPARAM)&Options) == 1;
}

struct PROGRESS
{
    JOB *Job;
    HANDLE Thread;
    bool Succeeded;
};

static DWORD WINAPI
JobThread(PVOID Parameter)
{
    PROGRESS *Progress = (PROGRESS *)Parameter;

    Progress->Succeeded = RunJob(*Progress->Job);
    return 0;
}

static HRESULT CALLBACK
ProgressCallback(HWND Window, UINT Msg, WPARAM wParam, LPARAM lParam, LONG_PTR Data)
{
    PROGRESS *Progress = (PROGRESS *)Data;

    switch (Msg)
    {
        case TDN_TIMER:
        {
            std::wstring Current;

            if (WaitForSingleObject(Progress->Thread, 0) == WAIT_OBJECT_0)
            {
                SendMessageW(Window, TDM_CLICK_BUTTON, IDOK, 0);
                return S_OK;
            }
            EnterCriticalSection(&Progress->Job->Lock);
            Current = Progress->Job->Current;
            LeaveCriticalSection(&Progress->Job->Lock);
            SendMessageW(Window, TDM_SET_PROGRESS_BAR_POS, Progress->Job->Percent, 0);
            if (!Current.empty())
                SendMessageW(Window, TDM_SET_ELEMENT_TEXT, TDE_CONTENT, (LPARAM)Current.c_str());
            return S_OK;
        }

        case TDN_BUTTON_CLICKED:
            if (wParam != IDOK)
                SetEvent(Progress->Job->Cancel);
            return S_OK;
    }
    return S_OK;
}

/* Shows the progress window only when the job takes a moment */
bool
Perform(HWND Owner, JOB &Job)
{
    PROGRESS Progress = { &Job, NULL, false };
    HCURSOR Cursor = SetCursor(LoadCursorW(NULL, (PCWSTR)IDC_WAIT));

    InitializeCriticalSection(&Job.Lock);
    Job.Cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    Job.Percent = 0;
    Job.Current.clear();
    Progress.Thread = CreateThread(NULL, 0, JobThread, &Progress, 0, NULL);
    if (Progress.Thread && WaitForSingleObject(Progress.Thread, 400) == WAIT_TIMEOUT)
    {
        TASKDIALOGCONFIG Config = { sizeof(Config) };

        Config.hwndParent = Owner;
        Config.hInstance = GetModuleHandleW(NULL);
        Config.dwFlags = TDF_SHOW_PROGRESS_BAR | TDF_CALLBACK_TIMER | TDF_CAN_BE_MINIMIZED | TDF_ALLOW_DIALOG_CANCELLATION;
        Config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        Config.pszWindowTitle = MAKEINTRESOURCEW(IDS_APP);
        Config.pszMainIcon = MAKEINTRESOURCEW(IDI_WINRVW);
        Config.pszMainInstruction = MAKEINTRESOURCEW(Job.Title);
        Config.pszContent = L" \n ";
        Config.pfCallback = ProgressCallback;
        Config.lpCallbackData = (LONG_PTR)&Progress;
        Config.cxWidth = 240;
        TaskDialogIndirect(&Config, NULL, NULL, NULL);
    }
    SetCursor(Cursor);
    if (Progress.Thread)
    {
        WaitForSingleObject(Progress.Thread, INFINITE);
        CloseHandle(Progress.Thread);
    }
    CloseHandle(Job.Cancel);
    Job.Cancel = NULL;
    DeleteCriticalSection(&Job.Lock);
    return Progress.Succeeded;
}

bool
OpenArchive(HWND Owner, ARCHIVE &Archive)
{
    for (;;)
    {
        bool WrongPassword;
        HCURSOR Cursor = SetCursor(LoadCursorW(NULL, (PCWSTR)IDC_WAIT));
        const bool Opened = ReadArchive(Archive, WrongPassword);

        SetCursor(Cursor);
        if (Opened)
            return true;
        if (!WrongPassword)
        {
            Say(Owner, TD_ERROR_ICON, IDS_CANNOT_OPEN, Archive.Path);
            return false;
        }
        if (!AskPassword(Owner, Archive.Path, Archive.Password))
            return false;
    }
}

bool
AddFiles(HWND Owner, const std::vector<std::wstring> &Files, std::wstring &Created)
{
    ADD_OPTIONS Options;
    WCHAR Folder[MAX_PATH], Name[MAX_PATH];
    JOB Job;

    if (Files.empty())
        return false;
    StringCchCopyW(Folder, ARRAYSIZE(Folder), Files[0].c_str());
    PathRemoveBackslashW(Folder);
    StringCchCopyW(Name, ARRAYSIZE(Name), PathFindFileNameW(Folder));
    if (!PathIsDirectoryW(Folder))
        PathRemoveExtensionW(Name);
    PathRemoveFileSpecW(Folder);
    if (Files.size() > 1 && !PathIsRootW(Folder))
        StringCchCopyW(Name, ARRAYSIZE(Name), PathFindFileNameW(Folder));
    PathAppendW(Folder, Name);
    Options.Archive = std::wstring(Folder) + L".zip";
    Options.Files = Files;
    if (!AskAdd(Owner, Options))
        return false;
    if (PathIsRelativeW(Options.Archive.c_str()))
    {
        PathRemoveFileSpecW(Folder);
        PathAppendW(Folder, Options.Archive.c_str());
        Options.Archive = Folder;
    }
    Job.Title = IDS_WORK_ADD;
    Job.Password = Options.Password;
    Job.Arguments = AddArguments(Options);
    if (!Perform(Owner, Job))
    {
        if (Job.ExitCode != ERROR_CANCELLED)
            Say(Owner, TD_ERROR_ICON, IDS_FAILED, Job.Errors.empty() ? Text(IDS_FAILED_TEXT) : Job.Errors);
        return false;
    }
    if (!Job.Errors.empty())
        Say(Owner, TD_WARNING_ICON, IDS_FAILED, Job.Errors);
    Created = Options.Archive;
    return true;
}

static bool
RunExtraction(HWND Owner, ARCHIVE &Archive, const EXTRACT_OPTIONS &Options, const std::vector<std::wstring> &Names)
{
    JOB Job;

    for (;;)
    {
        Job.Title = IDS_WORK_EXTRACT;
        Job.Password = Archive.Password;
        Job.Arguments = ExtractArguments(Archive, Options, Names);
        if (Perform(Owner, Job))
            return true;
        if (Job.ExitCode == ERROR_CANCELLED)
            return false;
        if (!Job.WrongPassword)
            break;
        if (!AskPassword(Owner, Archive.Path, Archive.Password))
            return false;
    }
    Say(Owner, TD_ERROR_ICON, IDS_FAILED, Job.Errors.empty() ? Text(IDS_FAILED_TEXT) : Job.Errors);
    return false;
}

/* A .tar.gz is an archive in an archive, but people expect its files */
bool
ExtractArchive(HWND Owner, ARCHIVE &Archive, const EXTRACT_OPTIONS &Options, const std::vector<std::wstring> &Names)
{
    if (Names.empty() && Archive.Entries.size() == 1 && !Archive.Entries[0].Folder &&
        !lstrcmpiW(PathFindExtensionW(Archive.Entries[0].Path.c_str()), L".tar") && lstrcmpiW(Archive.Type.c_str(), L"zip") &&
        lstrcmpiW(Archive.Type.c_str(), L"7z"))
    {
        EXTRACT_OPTIONS Inner = Options;
        ARCHIVE Tar;

        Inner.Folder = TempFolder();
        if (!RunExtraction(Owner, Archive, Inner, Names))
            return false;
        Tar.Path = Inner.Folder + L"\\" + Archive.Entries[0].Path;
        const bool Done = RunExtraction(Owner, Tar, Options, Names);
        DeleteFileW(Tar.Path.c_str());
        return Done;
    }
    return RunExtraction(Owner, Archive, Options, Names);
}
