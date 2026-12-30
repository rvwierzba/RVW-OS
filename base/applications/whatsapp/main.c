/*
 * PROJECT:     RVW OS WhatsApp window
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Show WhatsApp Web in a window of its own, drawn by the Firefox of the system
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include <stdarg.h>

#include <windef.h>
#include <winbase.h>
#include <winreg.h>
#include <winuser.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <wininet.h>
#include <libernt/webapp.h>

#include "resource.h"

#define WHATSAPP_URL    L"https://web.whatsapp.com/"
#define ICON_URL        WHATSAPP_URL L"favicon.ico"
#define ICON_MAX        (512 * 1024)
#define PREFS_MAX       (4 * 1024 * 1024)

static HINSTANCE Instance;

static VOID
ShowText(_In_ UINT Id)
{
    WCHAR Text[512];

    LoadStringW(Instance, Id, Text, ARRAYSIZE(Text));
    MessageBoxW(NULL, Text, L"WhatsApp", MB_OK | MB_ICONINFORMATION);
}

static BOOL CALLBACK
FindWhatsApp(_In_ HWND Window, _In_ LPARAM Parameter)
{
    WCHAR Class[64];
    DWORD ProcessId;
    HANDLE Process;
    BOOL Ours;

    if (!IsWindowVisible(Window) || !GetClassNameW(Window, Class, ARRAYSIZE(Class)) || lstrcmpW(Class, L"MozillaWindowClass") ||
        GetWindow(Window, GW_OWNER) || !GetWindowThreadProcessId(Window, &ProcessId))
        return TRUE;
    Process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, ProcessId);
    if (!Process)
        return TRUE;
    Ours = IsWhatsAppProcess(Process);
    CloseHandle(Process);
    if (!Ours)
        return TRUE;
    *(HWND *)Parameter = Window;
    return FALSE;
}

static BOOL
GetFirefox(_Out_writes_(Count) PWSTR Path, _In_ DWORD Count)
{
    static const HKEY Roots[] = { HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER };
    UINT i;

    for (i = 0; i < ARRAYSIZE(Roots); i++)
    {
        DWORD Size = Count * sizeof(WCHAR);

        if (RegGetValueW(Roots[i], L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\firefox.exe", NULL,
                         RRF_RT_REG_SZ, NULL, Path, &Size) == ERROR_SUCCESS)
        {
            PathUnquoteSpacesW(Path);
            if (PathFileExistsW(Path))
                return TRUE;
        }
    }
    return ExpandEnvironmentStringsW(L"%ProgramW6432%\\Mozilla Firefox\\firefox.exe", Path, Count) && PathFileExistsW(Path);
}

static BOOL
WriteBytes(_In_ HANDLE File, _In_ const VOID *Data, _In_ DWORD Size)
{
    DWORD Written;

    return WriteFile(File, Data, Size, &Written, NULL) && Written == Size;
}

static BOOL
WriteResource(_In_ HANDLE File, _In_ UINT Id)
{
    HRSRC Resource = FindResourceW(Instance, MAKEINTRESOURCEW(Id), RT_RCDATA);

    return Resource && WriteBytes(File, LockResource(LoadResource(Instance, Resource)), SizeofResource(Instance, Resource));
}

/* Who accepted the terms of Firefox in the browser is not asked again here, and who did not is asked by Firefox itself */
static VOID
CopyTerms(_In_ HANDLE Target)
{
    WCHAR Folder[MAX_PATH], Path[MAX_PATH];
    WIN32_FIND_DATAW Data;
    HANDLE Find, File;
    DWORD Size, Read;
    PSTR Text, Line, End;
    BOOL Done = FALSE;

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, Folder)) ||
        !PathAppendW(Folder, L"Mozilla\\Firefox\\Profiles") || !PathCombineW(Path, Folder, L"*"))
        return;
    Find = FindFirstFileW(Path, &Data);
    if (Find == INVALID_HANDLE_VALUE)
        return;
    do
    {
        if (Data.cFileName[0] == L'.' || !PathCombineW(Path, Folder, Data.cFileName) || !PathAppendW(Path, L"prefs.js"))
            continue;
        File = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (File == INVALID_HANDLE_VALUE)
            continue;
        Size = GetFileSize(File, NULL);
        Text = Size && Size < PREFS_MAX ? (PSTR)LocalAlloc(LPTR, Size + 1) : NULL;
        if (Text && ReadFile(File, Text, Size, &Read, NULL))
        {
            for (Line = Text; *Line; Line = End)
            {
                End = Line + strcspn(Line, "\n");
                if (*End)
                    End++;
                if (!strncmp(Line, "user_pref(\"termsofuse.accepted", 30))
                {
                    WriteBytes(Target, Line, (DWORD)(End - Line));
                    Done = TRUE;
                }
            }
        }
        if (Text)
            LocalFree(Text);
        CloseHandle(File);
    } while (!Done && FindNextFileW(Find, &Data));
    FindClose(Find);
}

static BOOL
WriteProfile(_In_ PCWSTR Profile)
{
    WCHAR Path[MAX_PATH];
    HANDLE File;
    BOOL Result;

    if (!PathCombineW(Path, Profile, L"chrome"))
        return FALSE;
    SHCreateDirectoryExW(NULL, Path, NULL);
    if (!PathAppendW(Path, L"userChrome.css"))
        return FALSE;
    File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return FALSE;
    Result = WriteResource(File, IDR_CHROME);
    CloseHandle(File);

    if (!Result || !PathCombineW(Path, Profile, L"user.js"))
        return FALSE;
    File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return FALSE;
    Result = WriteResource(File, IDR_PREFS);
    CopyTerms(File);
    CloseHandle(File);
    return Result;
}

/* As a browser that puts a site among the programs does, the icon comes from the site */
static BOOL
SaveIcon(VOID)
{
    WCHAR Path[MAX_PATH], Folder[MAX_PATH], New[MAX_PATH];
    HINTERNET Internet, Request = NULL;
    DWORD Status = 0, Size = sizeof(Status), Read, Total = 0, Timeout = 15000;
    HANDLE File;
    BYTE *Data;
    BOOL Done = FALSE;

    ExpandEnvironmentStringsW(WHATSAPP_ICON, Path, ARRAYSIZE(Path));
    if (PathFileExistsW(Path))
        return TRUE;
    Data = (BYTE *)LocalAlloc(LPTR, ICON_MAX);
    Internet = InternetOpenW(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64)", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (Internet)
    {
        InternetSetOptionW(Internet, INTERNET_OPTION_CONNECT_TIMEOUT, &Timeout, sizeof(Timeout));
        InternetSetOptionW(Internet, INTERNET_OPTION_RECEIVE_TIMEOUT, &Timeout, sizeof(Timeout));
        Request = InternetOpenUrlW(Internet, ICON_URL, NULL, 0, INTERNET_FLAG_SECURE | INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_NO_UI |
                                   INTERNET_FLAG_NO_CACHE_WRITE, 0);
    }
    if (Data && Request && HttpQueryInfoW(Request, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &Status, &Size, NULL) && Status == 200)
    {
        while (Total < ICON_MAX && InternetReadFile(Request, Data + Total, ICON_MAX - Total, &Read) && Read)
            Total += Read;
        /* The head of an icon file: 0, 1 and how many pictures it has */
        Done = Total > 22 && Total < ICON_MAX && !Data[0] && !Data[1] && Data[2] == 1 && !Data[3] && Data[4] && !Data[5];
    }
    if (Request)
        InternetCloseHandle(Request);
    if (Internet)
        InternetCloseHandle(Internet);
    if (Done)
    {
        Done = FALSE;
        StringCchCopyW(Folder, ARRAYSIZE(Folder), Path);
        PathRemoveFileSpecW(Folder);
        SHCreateDirectoryExW(NULL, Folder, NULL);
        if (SUCCEEDED(StringCchPrintfW(New, ARRAYSIZE(New), L"%s.new", Path)))
        {
            File = CreateFileW(New, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            if (File != INVALID_HANDLE_VALUE)
            {
                Done = WriteBytes(File, Data, Total);
                CloseHandle(File);
                Done = Done && MoveFileExW(New, Path, MOVEFILE_REPLACE_EXISTING);
            }
        }
    }
    if (Data)
        LocalFree(Data);
    return Done;
}

int WINAPI
wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPWSTR lpCmdLine, _In_ int nShowCmd)
{
    WCHAR Firefox[MAX_PATH], Profile[MAX_PATH], CommandLine[3 * MAX_PATH];
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;
    HWND Window = NULL;

    UNREFERENCED_PARAMETER(hPrevInstance);

    Instance = hInstance;
    if (!lstrcmpiW(lpCmdLine, L"/icon"))
        return SaveIcon() ? 0 : 1;
    EnumWindows(FindWhatsApp, (LPARAM)&Window);
    if (Window)
    {
        if (IsIconic(Window))
            ShowWindowAsync(Window, SW_RESTORE);
        SetForegroundWindow(Window);
        return 0;
    }
    if (!GetFirefox(Firefox, ARRAYSIZE(Firefox)))
    {
        ShowText(IDS_NO_FIREFOX);
        return 1;
    }
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, SHGFP_TYPE_CURRENT, Profile)) ||
        !PathAppendW(Profile, WHATSAPP_PROFILE) || !WriteProfile(Profile) ||
        FAILED(StringCchPrintfW(CommandLine, ARRAYSIZE(CommandLine), L"\"%s\" -profile \"%s\" " WHATSAPP_URL, Firefox, Profile)))
    {
        ShowText(IDS_FAILED);
        return 1;
    }
    Startup.dwFlags = STARTF_USESHOWWINDOW;
    Startup.wShowWindow = (WORD)nShowCmd;
    if (!CreateProcessW(Firefox, CommandLine, NULL, NULL, FALSE, 0, NULL, NULL, &Startup, &Process))
    {
        ShowText(IDS_FAILED);
        return 1;
    }
    AllowSetForegroundWindow(ASFW_ANY);
    WaitForInputIdle(Process.hProcess, 10000);
    CloseHandle(Process.hThread);
    CloseHandle(Process.hProcess);
    return 0;
}
