/*
 * PROJECT:     RVW OS Explorer
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Pin the programs that setup packages add to the Start menu to the Dock
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "precomp.h"
#include <libernt/webapp.h>
#include "taskbarpin.h"

#define AUTOPIN_KEY         L"Software\\LiberNT\\Explorer"
#define AUTOPIN_SWITCH      L"AutoPinPrograms"
#define AUTOPIN_KNOWN       L"AutoPinKnown"
#define AUTOPIN_MANAGER     L"FileManagerPinned"
#define AUTOPIN_WHATSAPP    L"WhatsAppPinned"
#define FIREFOX_PATH        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\firefox.exe"
#define AUTOPIN_MAX_DEPTH   4
#define AUTOPIN_SETTLE_MS   4000

#define FILE_MANAGER        L"%SystemRoot%\\Orbit\\Orbit.exe"
#define NOTES_NAME          L"Logseq Note"
#define NOTES_ICON          L"%SystemRoot%\\system32\\notepad.exe"
#define FILE_EXPLORER       L"%SystemRoot%\\explorer.exe"

struct AUTOPIN_LINK
{
    CStringW Path;
    CStringW Target;
    CStringW Product;
    INT Depth;
};

static BOOL
ContainsWord(PCWSTR Text, const PCWSTR *Words, SIZE_T Count)
{
    for (SIZE_T i = 0; i < Count; i++)
    {
        if (StrStrIW(Text, Words[i]))
            return TRUE;
    }
    return FALSE;
}

static BOOL
IsListed(const CSimpleArray<CStringW> &List, PCWSTR Text)
{
    for (INT i = 0; i < List.GetSize(); i++)
    {
        if (!lstrcmpiW(List[i], Text))
            return TRUE;
    }
    return FALSE;
}

/* The folder below Program Files, or the folder of the program when it is installed elsewhere */
static CStringW
ProductOf(PCWSTR Target)
{
    static const INT Roots[] = { CSIDL_PROGRAM_FILES, CSIDL_PROGRAM_FILESX86 };
    WCHAR Folder[MAX_PATH];

    for (UINT i = 0; i < _countof(Roots); i++)
    {
        INT Length;

        if (!SHGetSpecialFolderPathW(NULL, Folder, Roots[i], FALSE) || !PathAddBackslashW(Folder))
            continue;
        Length = lstrlenW(Folder);
        if (!StrCmpNIW(Target, Folder, Length))
        {
            PCWSTR End = wcschr(Target + Length, L'\\');

            return End ? CStringW(Target, (INT)(End - Target)) : CStringW(Target);
        }
    }
    StringCchCopyW(Folder, _countof(Folder), Target);
    PathRemoveFileSpecW(Folder);
    return Folder;
}

static BOOL
IsProgramLink(PCWSTR Path, CStringW &Target)
{
    static const PCWSTR LinkWords[] = { L"uninstall", L"desinstal", L"remove ", L"readme", L"help", L"ajuda", L"ayuda",
                                        L"manual", L"changelog", L"license", L"website", L"release notes" };
    static const PCWSTR FileWords[] = { L"unins", L"setup", L"install", L"update", L"repair", L"crash", L"helper",
                                        L"pwsh.exe" };
    WCHAR Windows[MAX_PATH];

    if (ContainsWord(PathFindFileNameW(Path), LinkWords, _countof(LinkWords)) ||
        !TaskbarPin_IsPinnable(Path, &Target) ||
        ContainsWord(PathFindFileNameW(Target), FileWords, _countof(FileWords)))
    {
        return FALSE;
    }
    return !GetWindowsDirectoryW(Windows, _countof(Windows)) || !PathIsPrefixW(Windows, Target);
}

static VOID
CollectLinks(PCWSTR Folder, INT Depth, CSimpleArray<CStringW> &Paths)
{
    WCHAR Path[MAX_PATH], Startup[MAX_PATH];
    WIN32_FIND_DATAW Data;
    HANDLE Find;

    if (Depth > AUTOPIN_MAX_DEPTH || !PathCombineW(Path, Folder, L"*"))
        return;
    if ((SHGetSpecialFolderPathW(NULL, Startup, CSIDL_STARTUP, FALSE) && !lstrcmpiW(Startup, Folder)) ||
        (SHGetSpecialFolderPathW(NULL, Startup, CSIDL_COMMON_STARTUP, FALSE) && !lstrcmpiW(Startup, Folder)))
    {
        return;
    }
    Find = FindFirstFileW(Path, &Data);
    if (Find == INVALID_HANDLE_VALUE)
        return;
    do
    {
        if (!wcscmp(Data.cFileName, L".") || !wcscmp(Data.cFileName, L"..") || !PathCombineW(Path, Folder, Data.cFileName))
            continue;
        if (Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            CollectLinks(Path, Depth + 1, Paths);
        else if (!lstrcmpiW(PathFindExtensionW(Data.cFileName), L".lnk"))
            Paths.Add(Path);
    } while (FindNextFileW(Find, &Data));
    FindClose(Find);
}

static BOOL
LoadKnown(CSimpleArray<CStringW> &Known)
{
    DWORD Size = 0;
    PWSTR Text;

    if (RegGetValueW(HKEY_CURRENT_USER, AUTOPIN_KEY, AUTOPIN_KNOWN, RRF_RT_REG_MULTI_SZ, NULL, NULL, &Size) != ERROR_SUCCESS)
        return FALSE;
    Text = (PWSTR)LocalAlloc(LPTR, Size + 2 * sizeof(WCHAR));
    if (!Text)
        return FALSE;
    if (RegGetValueW(HKEY_CURRENT_USER, AUTOPIN_KEY, AUTOPIN_KNOWN, RRF_RT_REG_MULTI_SZ, NULL, Text, &Size) == ERROR_SUCCESS)
    {
        for (PCWSTR Entry = Text; *Entry; Entry += lstrlenW(Entry) + 1)
            Known.Add(Entry);
    }
    LocalFree(Text);
    return TRUE;
}

static VOID
SaveKnown(const CSimpleArray<CStringW> &Known)
{
    CSimpleArray<WCHAR> Text;

    for (INT i = 0; i < Known.GetSize(); i++)
    {
        for (PCWSTR p = Known[i]; *p; p++)
            Text.Add(*p);
        Text.Add(UNICODE_NULL);
    }
    Text.Add(UNICODE_NULL);
    RegSetKeyValueW(HKEY_CURRENT_USER, AUTOPIN_KEY, AUTOPIN_KNOWN, REG_MULTI_SZ, Text.GetData(),
                    Text.GetSize() * sizeof(WCHAR));
}

static BOOL
PinSystemPrograms(VOID)
{
    static const PCWSTR Programs[] = { FILE_MANAGER, L"%SystemRoot%\\system32\\terminal.exe",
                                       L"%SystemRoot%\\ImmersiveControlPanel\\SystemSettings.exe" };
    WCHAR Path[MAX_PATH];
    BOOL Pinned = FALSE;

    for (UINT i = 0; i < _countof(Programs); i++)
    {
        ExpandEnvironmentStringsW(Programs[i], Path, _countof(Path));
        if (!i && GetFileAttributesW(Path) == INVALID_FILE_ATTRIBUTES)
            ExpandEnvironmentStringsW(FILE_EXPLORER, Path, _countof(Path));
        if (SUCCEEDED(TaskbarPin_Create(Path)))
            Pinned = TRUE;
    }
    return Pinned;
}

/* Once, the file manager takes the place that the file explorer had in the Dock */
static BOOL
ReplaceExplorerPin(VOID)
{
    WCHAR Manager[MAX_PATH], Explorer[MAX_PATH];
    CAtlArray<TASKBAR_PIN_ORDER> Order;
    DWORD Done = TRUE, Size = sizeof(Done);

    ExpandEnvironmentStringsW(FILE_MANAGER, Manager, _countof(Manager));
    ExpandEnvironmentStringsW(FILE_EXPLORER, Explorer, _countof(Explorer));
    if (GetFileAttributesW(Manager) == INVALID_FILE_ATTRIBUTES ||
        RegGetValueW(HKEY_CURRENT_USER, AUTOPIN_KEY, AUTOPIN_MANAGER, RRF_RT_REG_DWORD, NULL, &Done, &Size) == ERROR_SUCCESS ||
        RegSetKeyValueW(HKEY_CURRENT_USER, AUTOPIN_KEY, AUTOPIN_MANAGER, REG_DWORD, &Done, sizeof(Done)) != ERROR_SUCCESS ||
        TaskbarPin_Find(Explorer) != S_OK || FAILED(TaskbarPin_Create(Manager)))
    {
        return FALSE;
    }
    if (SUCCEEDED(TaskbarPin_LoadOrder(Order)))
    {
        for (SIZE_T i = 0; i < Order.GetCount(); i++)
        {
            if (!lstrcmpiW(Order[i].szTarget, Explorer))
                StringCchCopyW(Order[i].szTarget, _countof(Order[i].szTarget), Manager);
        }
        TaskbarPin_SaveOrder(Order);
    }
    TaskbarPin_Remove(Explorer);
    return TRUE;
}

/* The notes program keeps its own files, so its name and its icon here are the ones of its shortcut. Its setup and its own
   updates write the shortcut again */
static VOID
NameNotes(VOID)
{
    WCHAR From[MAX_PATH], To[MAX_PATH];
    CComPtr<IShellLinkW> Link;
    CComPtr<IPersistFile> File;

    if (!SHGetSpecialFolderPathW(NULL, From, CSIDL_PROGRAMS, FALSE) || !PathCombineW(To, From, NOTES_NAME L".lnk") ||
        !PathAppendW(From, L"Logseq.lnk") || GetFileAttributesW(From) == INVALID_FILE_ATTRIBUTES ||
        FAILED(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARG(IShellLinkW, &Link))) ||
        FAILED(Link->QueryInterface(IID_PPV_ARG(IPersistFile, &File))) || FAILED(File->Load(From, STGM_READWRITE)))
    {
        return;
    }
    Link->SetIconLocation(NOTES_ICON, 0);
    Link->SetDescription(NOTES_NAME);
    if (FAILED(File->Save(To, TRUE)))
        return;
    DeleteFileW(From);
    if (SHGetSpecialFolderPathW(NULL, From, CSIDL_DESKTOPDIRECTORY, FALSE) && PathAppendW(From, L"Logseq.lnk"))
        DeleteFileW(From);
}

BOOL
ShellIsWhatsApp(IN PCWSTR Program)
{
    return !lstrcmpiW(PathFindFileNameW(Program), L"whatsapp.exe");
}

/* What the windows of two programs show in the Dock, in the list of windows and in their own title bar */
VOID
ShellDressWindow(IN HWND hWnd, IN PCWSTR Program)
{
    static HICON Icons[2][2];
    const BOOL WhatsApp = ShellIsWhatsApp(Program);
    HICON *Icon = Icons[WhatsApp];
    WCHAR Path[MAX_PATH];

    if (!WhatsApp && lstrcmpiW(PathFindFileNameW(Program), L"Logseq.exe"))
        return;
    if (!Icon[ICON_BIG])
    {
        ExpandEnvironmentStringsW(WhatsApp ? WHATSAPP_ICON : NOTES_ICON, Path, _countof(Path));
        PrivateExtractIconsW(Path, 0, 256, 256, &Icon[ICON_BIG], NULL, 1, 0);
        PrivateExtractIconsW(Path, 0, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), &Icon[ICON_SMALL], NULL, 1, 0);
    }
    for (UINT i = ICON_SMALL; i <= ICON_BIG; i++)
    {
        if (Icon[i])
            PostMessageW(hWnd, WM_SETICON, i, (LPARAM)Icon[i]);
    }
}

/* The shortcut and the button of WhatsApp are made once, and once more when the icon of the site arrives. The user can
   remove both */
static BOOL
PinWhatsApp(VOID)
{
    WCHAR Program[MAX_PATH], Icon[MAX_PATH], Path[MAX_PATH];
    DWORD Stage = 0, Next, Size = sizeof(Stage);
    CComPtr<IShellLinkW> Link;
    CComPtr<IPersistFile> File;
    BOOL Pinned;

    ExpandEnvironmentStringsW(WHATSAPP_PROGRAM, Program, _countof(Program));
    ExpandEnvironmentStringsW(WHATSAPP_ICON, Icon, _countof(Icon));
    RegGetValueW(HKEY_CURRENT_USER, AUTOPIN_KEY, AUTOPIN_WHATSAPP, RRF_RT_REG_DWORD, NULL, &Stage, &Size);
    /* Firefox draws its page, so it waits for Firefox */
    if (Stage >= 2 || GetFileAttributesW(Program) == INVALID_FILE_ATTRIBUTES ||
        RegGetValueW(HKEY_LOCAL_MACHINE, FIREFOX_PATH, NULL, RRF_RT_REG_SZ, NULL, NULL, NULL) != ERROR_SUCCESS)
        return FALSE;
    if (GetFileAttributesW(Icon) == INVALID_FILE_ATTRIBUTES)
    {
        SHELLEXECUTEINFOW Info = { sizeof(Info), SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI, NULL, NULL, Program, L"/icon" };

        Info.nShow = SW_HIDE;
        if (ShellExecuteExW(&Info) && Info.hProcess)
        {
            WaitForSingleObject(Info.hProcess, 40000);
            CloseHandle(Info.hProcess);
        }
    }
    Next = GetFileAttributesW(Icon) == INVALID_FILE_ATTRIBUTES ? 1 : 2;
    if (Next == Stage || !SHGetSpecialFolderPathW(NULL, Path, CSIDL_PROGRAMS, TRUE) || !PathAppendW(Path, L"WhatsApp.lnk"))
        return FALSE;
    Pinned = !Stage || TaskbarPin_Find(Program) == S_OK;
    if ((!Stage || GetFileAttributesW(Path) != INVALID_FILE_ATTRIBUTES) &&
        SUCCEEDED(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARG(IShellLinkW, &Link))) &&
        SUCCEEDED(Link->QueryInterface(IID_PPV_ARG(IPersistFile, &File))))
    {
        Link->SetPath(Program);
        Link->SetDescription(L"WhatsApp");
        Link->SetIconLocation(Next == 2 ? Icon : Program, 0);
        File->Save(Path, TRUE);
    }
    RegSetKeyValueW(HKEY_CURRENT_USER, AUTOPIN_KEY, AUTOPIN_WHATSAPP, REG_DWORD, &Next, sizeof(Next));
    if (!Pinned)
        return FALSE;
    if (Stage)
        TaskbarPin_Remove(Program);
    return SUCCEEDED(TaskbarPin_Create(GetFileAttributesW(Path) != INVALID_FILE_ATTRIBUTES ? Path : Program));
}

static VOID
PinNewPrograms(VOID)
{
    static const INT Roots[] = { CSIDL_COMMON_PROGRAMS, CSIDL_PROGRAMS };
    CSimpleArray<CStringW> Known, Paths;
    CSimpleArray<AUTOPIN_LINK> Links;
    WCHAR Folder[MAX_PATH];
    BOOL Changed = FALSE, Pinned = FALSE;

    NameNotes();
    if (!LoadKnown(Known))
    {
        Pinned = PinSystemPrograms();
        Changed = TRUE;
    }
    if (ReplaceExplorerPin())
        Pinned = TRUE;
    if (PinWhatsApp())
        Pinned = TRUE;
    for (UINT i = 0; i < _countof(Roots); i++)
    {
        if (SHGetSpecialFolderPathW(NULL, Folder, Roots[i], FALSE))
            CollectLinks(Folder, 0, Paths);
    }

    /* An uninstalled program leaves the list, so installing it again pins it again */
    for (INT i = Known.GetSize() - 1; i >= 0; i--)
    {
        if (GetFileAttributesW(Known[i]) == INVALID_FILE_ATTRIBUTES)
        {
            Known.RemoveAt(i);
            Changed = TRUE;
        }
    }

    for (INT i = 0; i < Paths.GetSize(); i++)
    {
        AUTOPIN_LINK Link;
        INT Same;

        if (IsListed(Known, Paths[i]) || !IsProgramLink(Paths[i], Link.Target))
            continue;
        Known.Add(Paths[i]);
        Changed = TRUE;
        Link.Path = Paths[i];
        Link.Product = ProductOf(Link.Target);
        if (IsListed(Known, Link.Product))
            continue;
        Link.Depth = 0;
        for (PCWSTR p = Link.Path; *p; p++)
            Link.Depth += *p == L'\\';
        for (Same = 0; Same < Links.GetSize() && Links[Same].Product.CompareNoCase(Link.Product); Same++)
            ;
        if (Same == Links.GetSize())
            Links.Add(Link);
        else if (Link.Depth < Links[Same].Depth || (Link.Depth == Links[Same].Depth &&
                 Link.Path.GetLength() < Links[Same].Path.GetLength()))
            Links[Same] = Link;
    }

    for (INT i = 0; i < Links.GetSize(); i++)
    {
        Known.Add(Links[i].Product);
        if (SUCCEEDED(TaskbarPin_Create(Links[i].Path)))
            Pinned = TRUE;
    }
    if (Changed)
        SaveKnown(Known);
    if (Pinned)
        TaskbarPin_NotifyTaskbars(NULL);
}

static DWORD WINAPI
AutoPinThread(LPVOID Parameter)
{
    static const INT Roots[] = { CSIDL_COMMON_PROGRAMS, CSIDL_PROGRAMS };
    HANDLE Changes[_countof(Roots)];
    WCHAR Folder[MAX_PATH];
    DWORD Count = 0;

    UNREFERENCED_PARAMETER(Parameter);
    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)))
        return 1;
    for (UINT i = 0; i < _countof(Roots); i++)
    {
        if (!SHGetSpecialFolderPathW(NULL, Folder, Roots[i], TRUE))
            continue;
        Changes[Count] = FindFirstChangeNotificationW(Folder, TRUE,
                                                      FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME);
        if (Changes[Count] != INVALID_HANDLE_VALUE)
            Count++;
    }

    PinNewPrograms();
    while (Count)
    {
        DWORD Wait = MsgWaitForMultipleObjects(Count, Changes, FALSE, INFINITE, QS_ALLINPUT);
        MSG Message;

        if (Wait == WAIT_FAILED)
            break;
        while (PeekMessageW(&Message, NULL, 0, 0, PM_REMOVE))
            DispatchMessageW(&Message);
        if (Wait >= WAIT_OBJECT_0 + Count)
            continue;

        /* A setup program writes its shortcuts one by one and fills them after creating them */
        do
        {
            if (!FindNextChangeNotification(Changes[Wait - WAIT_OBJECT_0]))
                break;
            Wait = WaitForMultipleObjects(Count, Changes, FALSE, AUTOPIN_SETTLE_MS);
        } while (Wait < WAIT_OBJECT_0 + Count);
        PinNewPrograms();
    }

    for (DWORD i = 0; i < Count; i++)
        FindCloseChangeNotification(Changes[i]);
    CoUninitialize();
    return 0;
}

VOID
ShellStartAutoPin(VOID)
{
    DWORD Enabled = TRUE, Size = sizeof(Enabled);
    HANDLE Thread;

    RegGetValueW(HKEY_CURRENT_USER, AUTOPIN_KEY, AUTOPIN_SWITCH, RRF_RT_REG_DWORD, NULL, &Enabled, &Size);
    if (!Enabled || TaskbarPin_IsDisabled())
        return;
    Thread = CreateThread(NULL, 0, AutoPinThread, NULL, 0, NULL);
    if (Thread)
        CloseHandle(Thread);
}
