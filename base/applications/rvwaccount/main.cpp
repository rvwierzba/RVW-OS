/*
 * PROJECT:     RVW OS account
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The window: connect, see and disconnect the account, and get what comes with it
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "account.h"

#define ACCOUNT_KEY L"Software\\RVW OS\\Account"

struct WORK
{
    HANDLE Cancel;
    HANDLE Thread;
    PCWSTR Package;
    PROFILE Profile;
    std::wstring Output;
    bool Succeeded;
    bool Cancelled;
};

static std::wstring
Text(UINT Id)
{
    PCWSTR Resource = NULL;
    const INT Length = LoadStringW(GetModuleHandleW(NULL), Id, (PWSTR)&Resource, 0);

    return Length > 0 ? std::wstring(Resource, Length) : std::wstring();
}

static std::wstring
Read(PCWSTR Name)
{
    WCHAR Value[512];
    DWORD Size = sizeof(Value);

    if (RegGetValueW(HKEY_CURRENT_USER, ACCOUNT_KEY, Name, RRF_RT_REG_SZ, NULL, Value, &Size) != ERROR_SUCCESS)
        return std::wstring();
    return Value;
}

static void
Write(PCWSTR Name, const std::wstring &Value)
{
    RegSetKeyValueW(HKEY_CURRENT_USER, ACCOUNT_KEY, Name, REG_SZ, Value.c_str(), (DWORD)((Value.size() + 1) * sizeof(WCHAR)));
}

static HRESULT CALLBACK
WorkCallback(HWND Window, UINT Message, WPARAM wParam, LPARAM, LONG_PTR Data)
{
    WORK *Work = (WORK *)Data;

    if (Message == TDN_CREATED)
    {
        SendMessageW(Window, TDM_SET_MARQUEE_PROGRESS_BAR, TRUE, 0);
        SendMessageW(Window, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
    }
    else if (Message == TDN_TIMER && WaitForSingleObject(Work->Thread, 0) == WAIT_OBJECT_0)
    {
        SendMessageW(Window, TDM_CLICK_BUTTON, IDOK, 0);
    }
    else if (Message == TDN_BUTTON_CLICKED && wParam != IDOK)
    {
        Work->Cancelled = true;
        SetEvent(Work->Cancel);
    }
    return S_OK;
}

static bool
Run(LPTHREAD_START_ROUTINE Routine, WORK &Work, UINT Heading, UINT Content)
{
    TASKDIALOGCONFIG Config = { sizeof(Config) };

    Work.Succeeded = false;
    Work.Cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    Work.Thread = CreateThread(NULL, 0, Routine, &Work, 0, NULL);
    if (!Work.Thread)
        return false;
    Config.hInstance = GetModuleHandleW(NULL);
    Config.dwFlags = TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_CALLBACK_TIMER | TDF_CAN_BE_MINIMIZED | TDF_ALLOW_DIALOG_CANCELLATION;
    Config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    Config.pszWindowTitle = MAKEINTRESOURCEW(IDS_TITLE);
    Config.pszMainIcon = MAKEINTRESOURCEW(IDI_ACCOUNT);
    Config.pszMainInstruction = MAKEINTRESOURCEW(Heading);
    Config.pszContent = MAKEINTRESOURCEW(Content);
    Config.pfCallback = WorkCallback;
    Config.lpCallbackData = (LONG_PTR)&Work;
    TaskDialogIndirect(&Config, NULL, NULL, NULL);
    WaitForSingleObject(Work.Thread, INFINITE);
    CloseHandle(Work.Thread);
    CloseHandle(Work.Cancel);
    return Work.Succeeded;
}

static void
Say(PCWSTR Icon, UINT Heading, UINT Content)
{
    TaskDialog(NULL, GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDS_TITLE), MAKEINTRESOURCEW(Heading), MAKEINTRESOURCEW(Content),
               TDCBF_OK_BUTTON, Icon, NULL);
}

static void
SayWhy(UINT Heading, UINT Content, const std::wstring &Details, bool Known)
{
    TASKDIALOGCONFIG Config = { sizeof(Config) };

    Config.hInstance = GetModuleHandleW(NULL);
    Config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    Config.dwCommonButtons = TDCBF_OK_BUTTON;
    Config.pszWindowTitle = MAKEINTRESOURCEW(IDS_TITLE);
    Config.pszMainIcon = TD_WARNING_ICON;
    Config.pszMainInstruction = MAKEINTRESOURCEW(Heading);
    /* A known reason is the message; what an installer said on its own goes under the details */
    Config.pszContent = Known && !Details.empty() ? Details.c_str() : MAKEINTRESOURCEW(Content);
    Config.pszExpandedInformation = Known || Details.empty() ? NULL : Details.c_str();
    TaskDialogIndirect(&Config, NULL, NULL, NULL);
}

/* The full name shows on the sign-in screen, in the menu and in Settings; the account itself stays local */
static void
SetFullName(const std::wstring &Name)
{
    WCHAR User[UNLEN + 1];
    DWORD Length = ARRAYSIZE(User);
    USER_INFO_1011 Info = { (PWSTR)Name.c_str() };

    if (GetUserNameW(User, &Length))
        NetUserSetInfo(NULL, User, 1011, (PBYTE)&Info, NULL);
}

static std::wstring
PicturePath()
{
    WCHAR Path[MAX_PATH];

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, Path)) || !PathAppendW(Path, L"RVW OS"))
        return std::wstring();
    SHCreateDirectoryExW(NULL, Path, NULL);
    PathAppendW(Path, L"account.bmp");
    return Path;
}

static DWORD WINAPI
SignInThread(PVOID Parameter)
{
    WORK *Work = (WORK *)Parameter;
    const std::wstring Path = PicturePath();
    std::string Address, Image;

    if (!SignIn(Work->Cancel, Work->Profile))
        return 0;
    /* The address ends with the size of the picture */
    Address = Work->Profile.Picture;
    const SIZE_T Size = Address.rfind("=s");
    if (Size != std::string::npos)
        Address = Address.substr(0, Size) + "=s256-c";
    if (!Address.empty() && !Path.empty() && Fetch(Address, "", Image) && SavePicture(Image, Path))
        Write(L"Picture", Path);
    Write(L"Id", Work->Profile.Id);
    Write(L"Name", Work->Profile.Name);
    Write(L"Email", Work->Profile.Email);
    if (!Work->Profile.Name.empty())
        SetFullName(Work->Profile.Name);
    Work->Succeeded = true;
    return 0;
}

/* The end of what the installer said, so that a failure can be understood */
static std::wstring
LastWords(const std::string &Output)
{
    std::wstring Result(Output.size(), UNICODE_NULL);
    INT Length = Output.empty() ? 0 : MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Output.data(), (INT)Output.size(),
                                                          &Result[0], (INT)Result.size());
    if (!Length && !Output.empty())
        Length = MultiByteToWideChar(CP_OEMCP, 0, Output.data(), (INT)Output.size(), &Result[0], (INT)Result.size());
    Result.resize(Length);
    Result.erase(std::remove(Result.begin(), Result.end(), L'\r'), Result.end());
    while (!Result.empty() && iswspace(Result.back()))
        Result.pop_back();
    if (Result.size() > 600)
        Result.erase(0, Result.size() - 600);
    return Result;
}

static DWORD WINAPI
InstallThread(PVOID Parameter)
{
    WORK *Work = (WORK *)Parameter;
    WCHAR System[MAX_PATH];
    SECURITY_ATTRIBUTES Inherit = { sizeof(Inherit), NULL, TRUE };
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;
    DWORD ExitCode = 1;
    HANDLE Reader, Writer;
    std::string Output;
    FILETIME Start;

    if (!GetSystemDirectoryW(System, ARRAYSIZE(System)) || !CreatePipe(&Reader, &Writer, &Inherit, 0))
        return 0;
    SetHandleInformation(Reader, HANDLE_FLAG_INHERIT, 0);
    GetSystemTimeAsFileTime(&Start);
    Startup.dwFlags = STARTF_USESTDHANDLES;
    Startup.hStdOutput = Startup.hStdError = Writer;
    std::wstring Command = L"\"" + std::wstring(System);
    if (Work->Package)
    {
        Command += L"\\lntget.exe\" install --id " + std::wstring(Work->Package) + L" -e --silent --accept-package-agreements";
    }
    else
    {
        /* Google Drive is one of the programs that Setup installs */
        Command += L"\\oobe\\oobe.exe\" /unattended /only:GoogleDrive.x64";
    }
    const BOOL Started = CreateProcessW(NULL, &Command[0], NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &Startup, &Process);
    CloseHandle(Writer);
    if (Started)
    {
        const HANDLE Handles[] = { Process.hProcess, Work->Cancel };
        DWORD Result, Available;

        do
        {
            CHAR Buffer[1024];

            Result = WaitForMultipleObjects(2, Handles, FALSE, 200);
            while (PeekNamedPipe(Reader, NULL, 0, NULL, &Available, NULL) && Available &&
                   ReadFile(Reader, Buffer, sizeof(Buffer), &Available, NULL))
            {
                Output.append(Buffer, Available);
            }
        } while (Result == WAIT_TIMEOUT);
        if (Result == WAIT_OBJECT_0)
            GetExitCodeProcess(Process.hProcess, &ExitCode);
        else
            TerminateProcess(Process.hProcess, ERROR_CANCELLED);
        CloseHandle(Process.hThread);
        CloseHandle(Process.hProcess);
    }
    CloseHandle(Reader);
    if (Work->Package)
    {
        Work->Output = LastWords(Output);
        Work->Succeeded = ExitCode == ERROR_SUCCESS || ExitCode == ERROR_SUCCESS_REBOOT_REQUIRED;
    }
    else
    {
        Work->Succeeded = IsDriveInstalled();
        if (!Work->Succeeded)
            Work->Output = DriveFailure(Start, ExitCode);
    }
    return 0;
}

static bool
Connect()
{
    WORK Work = {};

    if (Run(SignInThread, Work, IDS_WAITING, IDS_WAITING_TEXT))
        return true;
    Say(TD_WARNING_ICON, IDS_FAILED, IDS_FAILED_TEXT);
    return false;
}

static bool
Install(PCWSTR Package, UINT Heading)
{
    WORK Work = {};

    Work.Package = Package;
    if (Run(InstallThread, Work, Heading, IDS_INSTALLING_TEXT))
        return true;
    if (!Work.Cancelled)
        SayWhy(IDS_INSTALL_FAILED, IDS_INSTALL_FAILED_TEXT, Work.Output, !Package);
    return false;
}

static INT
Choose(const std::wstring &Heading, const std::wstring &Content, const TASKDIALOG_BUTTON *Buttons, UINT Count)
{
    TASKDIALOGCONFIG Config = { sizeof(Config) };
    INT Pressed = 0;

    Config.hInstance = GetModuleHandleW(NULL);
    Config.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_CAN_BE_MINIMIZED;
    Config.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    Config.pszWindowTitle = MAKEINTRESOURCEW(IDS_TITLE);
    Config.pszMainIcon = MAKEINTRESOURCEW(IDI_ACCOUNT);
    Config.pszMainInstruction = Heading.c_str();
    Config.pszContent = Content.c_str();
    Config.pButtons = Buttons;
    Config.cButtons = Count;
    return SUCCEEDED(TaskDialogIndirect(&Config, &Pressed, NULL, NULL)) ? Pressed : 0;
}

static bool
IsInstalled(PCWSTR Relative)
{
    WCHAR Path[MAX_PATH];

    return ExpandEnvironmentStringsW(Relative, Path, ARRAYSIZE(Path)) && PathFileExistsW(Path);
}

INT WINAPI
wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ PWSTR CommandLine, _In_ INT)
{
    /* The update agent asks for this, and so does what older versions left in the programs that start with the session */
    if (wcsstr(CommandLine, L"/drive"))
    {
        ForgetOldDrive();
        return 0;
    }

    INITCOMMONCONTROLSEX Controls = { sizeof(Controls), ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS };

    InitCommonControlsEx(&Controls);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (Read(L"Id").empty() && wcsstr(CommandLine, L"/connect") && !Connect())
        return 1;
    for (;;)
    {
        TASKDIALOG_BUTTON Buttons[7];
        UINT Count = 0;

        if (Read(L"Id").empty())
        {
            Buttons[Count++] = { ID_CONNECT, MAKEINTRESOURCEW(IDS_CONNECT) };
            if (Choose(Text(IDS_NOT_CONNECTED), Text(IDS_NOT_CONNECTED_TEXT), Buttons, Count) != ID_CONNECT)
                break;
            Connect();
            continue;
        }
        Buttons[Count++] = { ID_DRIVE_APP, MAKEINTRESOURCEW(IDS_DRIVE_APP) };
        Buttons[Count++] = { ID_DRIVE, MAKEINTRESOURCEW(IDS_DRIVE) };
        if (!IsInstalled(L"%LOCALAPPDATA%\\Programs\\Antigravity\\Antigravity.exe"))
            Buttons[Count++] = { ID_ANTIGRAVITY, MAKEINTRESOURCEW(IDS_ANTIGRAVITY) };
        if (!IsInstalled(L"%ProgramFiles%\\KDE Connect"))
            Buttons[Count++] = { ID_PHONE, MAKEINTRESOURCEW(IDS_PHONE) };
        Buttons[Count++] = { ID_DISCONNECT, MAKEINTRESOURCEW(IDS_DISCONNECT) };
        switch (Choose(Text(IDS_HELLO) + Read(L"Name"), Read(L"Email") + L"\n\n" + Text(IDS_CONNECTED_TEXT), Buttons, Count))
        {
            case ID_DRIVE:
                ShellExecuteW(NULL, L"open", L"https://drive.google.com/", NULL, NULL, SW_SHOWNORMAL);
                return 0;
            case ID_DRIVE_APP:
                if (!IsDriveInstalled() && !Install(NULL, IDS_INSTALLING_DRIVE))
                    continue;
                OpenDrive();
                return 0;
            case ID_ANTIGRAVITY:
                if (Install(L"Google.Antigravity", IDS_INSTALLING_ANTIGRAVITY))
                    Say(MAKEINTRESOURCEW(IDI_ACCOUNT), IDS_INSTALLED, IDS_INSTALLED_TEXT);
                continue;
            case ID_PHONE:
                if (Install(L"KDE.KDEConnect", IDS_INSTALLING_PHONE))
                    Say(MAKEINTRESOURCEW(IDI_ACCOUNT), IDS_INSTALLED, IDS_INSTALLED_TEXT);
                continue;
            case ID_DISCONNECT:
                DeleteFileW(PicturePath().c_str());
                RegDeleteTreeW(HKEY_CURRENT_USER, ACCOUNT_KEY);
                SetFullName(L"");
                continue;
        }
        break;
    }
    CoUninitialize();
    return 0;
}
