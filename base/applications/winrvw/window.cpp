/*
 * PROJECT:     WinRVW
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The window: folders and archives in one list, with the tool bar above
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "winrvw.h"

#define CLASS_NAME L"WinRVW"

struct ROW
{
    std::wstring Name;
    std::wstring Path; /* On the disk, or in the archive */
    std::wstring Type;
    ULONGLONG Size = 0;
    ULONGLONG Packed = 0;
    FILETIME Time = {};
    DWORD Crc = 0;
    INT Icon = 0;
    bool Folder = false;
    bool Up = false;
};

static struct
{
    HWND Window, Bar, Up, Address, List, Status;
    HFONT Font;
    std::wstring Folder;
    std::wstring Inner; /* The open folder of the archive, without a closing backslash */
    ARCHIVE Archive;
    bool InArchive;
    bool Results;
    std::vector<ROW> Rows;
    INT SortColumn;
    bool Descending;
} Main;

static void Refresh();

static INT
Scale(INT Value)
{
    return MulDiv(Value, GetDpiForWindow(Main.Window), USER_DEFAULT_SCREEN_DPI);
}

static void
TypeOf(ROW &Row, bool OnDisk)
{
    SHFILEINFOW Info = {};
    const std::wstring &Name = OnDisk ? Row.Path : Row.Name;

    SHGetFileInfoW(Name.c_str(), Row.Folder ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &Info, sizeof(Info),
                   SHGFI_TYPENAME | SHGFI_SYSICONINDEX | SHGFI_SMALLICON | (OnDisk ? 0 : SHGFI_USEFILEATTRIBUTES));
    Row.Icon = Info.iIcon;
    Row.Type = Row.Folder && !Info.szTypeName[0] ? Text(IDS_FOLDER) : Info.szTypeName;
}

static bool
Before(const ROW &First, const ROW &Second)
{
    LONG Order = 0;

    if (First.Up != Second.Up)
        return First.Up;
    if (First.Folder != Second.Folder)
        return First.Folder;
    switch (Main.SortColumn)
    {
        case 1: Order = First.Size < Second.Size ? -1 : First.Size > Second.Size; break;
        case 2: Order = First.Packed < Second.Packed ? -1 : First.Packed > Second.Packed; break;
        case 3: Order = StrCmpLogicalW(First.Type.c_str(), Second.Type.c_str()); break;
        case 4: Order = CompareFileTime(&First.Time, &Second.Time); break;
        case 5: Order = First.Crc < Second.Crc ? -1 : First.Crc > Second.Crc; break;
    }
    if (!Order)
        Order = StrCmpLogicalW(First.Name.c_str(), Second.Name.c_str());
    return Main.Descending ? Order > 0 : Order < 0;
}

static void
ShowStatus()
{
    ULONGLONG Size = 0, Chosen = 0;
    ULONG Files = 0, Folders = 0, Selected = 0;

    for (SIZE_T i = 0; i < Main.Rows.size(); i++)
    {
        if (Main.Rows[i].Up)
            continue;
        (Main.Rows[i].Folder ? Folders : Files)++;
        Size += Main.Rows[i].Size;
        if (ListView_GetItemState(Main.List, (INT)i, LVIS_SELECTED))
        {
            Selected++;
            Chosen += Main.Rows[i].Size;
        }
    }
    SendMessageW(Main.Status, SB_SETTEXTW, 0,
                 (LPARAM)(Selected ? Format(IDS_STATUS_SELECTED, Selected, SizeText(Chosen).c_str()) : L"").c_str());
    SendMessageW(Main.Status, SB_SETTEXTW, 1,
                 (LPARAM)Format(IDS_STATUS, Folders, Files, SizeText(Size).c_str()).c_str());
}

static void
ShowRows()
{
    std::wstring Place = Main.InArchive ? Main.Archive.Path : Main.Folder;
    HDITEMW Item = {};
    HWND Header = ListView_GetHeader(Main.List);

    if (Main.InArchive && !Main.Inner.empty())
        Place += L"\\" + Main.Inner;
    std::stable_sort(Main.Rows.begin(), Main.Rows.end(), Before);
    ListView_SetItemState(Main.List, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemCountEx(Main.List, (INT)Main.Rows.size(), 0);
    if (!Main.Rows.empty())
        ListView_SetItemState(Main.List, 0, LVIS_FOCUSED, LVIS_FOCUSED);
    InvalidateRect(Main.List, NULL, TRUE);
    for (INT i = 0; i < Header_GetItemCount(Header); i++)
    {
        Item.mask = HDI_FORMAT;
        Header_GetItem(Header, i, &Item);
        Item.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
        if (i == Main.SortColumn)
            Item.fmt |= Main.Descending ? HDF_SORTDOWN : HDF_SORTUP;
        Header_SetItem(Header, i, &Item);
    }
    SetWindowTextW(Main.Address, Place.c_str());
    SetWindowTextW(Main.Window, (std::wstring(PathFindFileNameW((Main.InArchive ? Main.Archive.Path : Place).c_str())) +
                                 L" - WinRVW").c_str());
    ShowStatus();
}

static ROW
UpRow()
{
    ROW Row;

    Row.Name = L"..";
    Row.Folder = Row.Up = true;
    TypeOf(Row, false);
    return Row;
}

static void
ListFolder()
{
    WIN32_FIND_DATAW Data;
    HANDLE Find;

    Main.Rows.clear();
    if (Main.Folder.empty())
    {
        WCHAR Root[] = L"?:\\";
        const DWORD Drives = GetLogicalDrives();

        for (INT i = 0; i < 26; i++)
        {
            ROW Row;

            if (!(Drives & (1u << i)))
                continue;
            Root[0] = (WCHAR)(L'A' + i);
            Row.Name = Row.Path = Root;
            Row.Folder = true;
            TypeOf(Row, true);
            Main.Rows.push_back(Row);
        }
        return;
    }
    Main.Rows.push_back(UpRow());
    Find = FindFirstFileW((Main.Folder + (Main.Folder.back() == L'\\' ? L"*" : L"\\*")).c_str(), &Data);
    if (Find == INVALID_HANDLE_VALUE)
        return;
    do
    {
        ROW Row;

        if (!wcscmp(Data.cFileName, L".") || !wcscmp(Data.cFileName, L"..") ||
            (Data.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN))
            continue;
        Row.Name = Data.cFileName;
        Row.Path = Main.Folder + (Main.Folder.back() == L'\\' ? L"" : L"\\") + Data.cFileName;
        Row.Folder = (Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        Row.Size = Row.Folder ? 0 : ((ULONGLONG)Data.nFileSizeHigh << 32) | Data.nFileSizeLow;
        Row.Time = Data.ftLastWriteTime;
        TypeOf(Row, true);
        Main.Rows.push_back(Row);
    } while (FindNextFileW(Find, &Data));
    FindClose(Find);
}

static void
ListArchive()
{
    const std::wstring Prefix = Main.Inner.empty() ? L"" : Main.Inner + L"\\";

    Main.Rows.clear();
    Main.Rows.push_back(UpRow());
    for (const ENTRY &Entry : Main.Archive.Entries)
    {
        ROW *Known = NULL;
        ROW Row;
        SIZE_T End;

        if (Entry.Path.size() <= Prefix.size() || Entry.Path.compare(0, Prefix.size(), Prefix))
            continue;
        End = Entry.Path.find(L'\\', Prefix.size());
        Row.Path = Entry.Path.substr(0, End);
        Row.Name = Row.Path.substr(Prefix.size());
        Row.Folder = Entry.Folder || End != std::wstring::npos;
        if (Row.Folder)
        {
            /* Many archives name only the files, so a folder can show up through any of them */
            for (ROW &Other : Main.Rows)
            {
                if (Other.Folder && !Other.Up && Other.Name == Row.Name)
                    Known = &Other;
            }
        }
        if (!Known)
        {
            TypeOf(Row, false);
            Main.Rows.push_back(Row);
            Known = &Main.Rows.back();
        }
        Known->Size += Entry.Size;
        Known->Packed += Entry.Packed;
        if (End == std::wstring::npos)
        {
            Known->Time = Entry.Time;
            Known->Crc = Entry.Crc;
            if (Entry.Encrypted)
                Known->Name += L" *";
        }
    }
}

static void
Refresh()
{
    Main.Results = false;
    if (Main.InArchive)
        ListArchive();
    else
        ListFolder();
    ShowRows();
}

static void
Leave()
{
    Main.InArchive = false;
    Main.Inner.clear();
    Main.Archive = ARCHIVE();
}

static bool
EnterArchive(const std::wstring &Path)
{
    ARCHIVE Archive;
    WCHAR Folder[MAX_PATH];

    Archive.Path = Path;
    if (!OpenArchive(Main.Window, Archive))
        return false;
    StringCchCopyW(Folder, ARRAYSIZE(Folder), Path.c_str());
    PathRemoveFileSpecW(Folder);
    Main.Folder = Folder;
    Main.Archive = Archive;
    Main.Inner.clear();
    Main.InArchive = true;
    Refresh();
    return true;
}

static void
GoTo(std::wstring Path)
{
    const DWORD Attributes = GetFileAttributesW(Path.c_str());

    if (Attributes == INVALID_FILE_ATTRIBUTES)
        return Refresh();
    if (!(Attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        if (!EnterArchive(Path))
            Refresh();
        return;
    }
    while (Path.size() > 3 && Path.back() == L'\\')
        Path.pop_back();
    Leave();
    Main.Folder = Path;
    Refresh();
}

static void
GoUp()
{
    std::wstring From;
    SIZE_T Separator;

    if (Main.Results)
        return Refresh();
    if (Main.InArchive && !Main.Inner.empty())
    {
        Separator = Main.Inner.rfind(L'\\');
        From = Main.Inner.substr(Separator == std::wstring::npos ? 0 : Separator + 1);
        Main.Inner = Separator == std::wstring::npos ? L"" : Main.Inner.substr(0, Separator);
    }
    else if (Main.InArchive)
    {
        From = PathFindFileNameW(Main.Archive.Path.c_str());
        Leave();
    }
    else if (PathIsRootW(Main.Folder.c_str()))
    {
        From = Main.Folder;
        Main.Folder.clear();
    }
    else if (!Main.Folder.empty())
    {
        WCHAR Folder[MAX_PATH];

        From = PathFindFileNameW(Main.Folder.c_str());
        StringCchCopyW(Folder, ARRAYSIZE(Folder), Main.Folder.c_str());
        PathRemoveFileSpecW(Folder);
        Main.Folder = Folder;
    }
    Refresh();
    for (SIZE_T i = 0; i < Main.Rows.size(); i++)
    {
        if (Main.Rows[i].Name == From)
        {
            ListView_SetItemState(Main.List, (INT)i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(Main.List, (INT)i, FALSE);
        }
    }
}

static std::vector<std::wstring>
Selection()
{
    std::vector<std::wstring> Paths;

    for (INT i = -1; (i = ListView_GetNextItem(Main.List, i, LVNI_SELECTED)) >= 0;)
    {
        if ((SIZE_T)i < Main.Rows.size() && !Main.Rows[i].Up)
            Paths.push_back(Main.Rows[i].Path);
    }
    return Paths;
}

static bool
NeedSelection(const std::vector<std::wstring> &Names)
{
    if (Names.empty())
        Say(Main.Window, TD_INFORMATION_ICON, IDS_APP, Text(IDS_NO_SELECTION));
    return !Names.empty();
}

/* The archive a command works on: the open one or the selected file */
static bool
CurrentArchive(ARCHIVE &Archive)
{
    if (Main.InArchive)
    {
        Archive = Main.Archive;
        return true;
    }
    const std::vector<std::wstring> Names = Selection();
    if (!NeedSelection(Names))
        return false;
    Archive.Path = Names[0];
    return OpenArchive(Main.Window, Archive);
}

static bool
Changeable()
{
    if (CanChange(Main.Archive.Path))
        return true;
    Say(Main.Window, TD_INFORMATION_ICON, IDS_READ_ONLY, Text(IDS_READ_ONLY_TEXT));
    return false;
}

/* Runs a job that changes the open archive and shows the result */
static void
ChangeArchive(UINT Title, const std::wstring &Arguments)
{
    const std::wstring Inner = Main.Inner;
    JOB Job;

    Job.Title = Title;
    Job.Password = Main.Archive.Password;
    Job.Arguments = Arguments;
    if (!Perform(Main.Window, Job) && Job.ExitCode != ERROR_CANCELLED)
        Say(Main.Window, TD_ERROR_ICON, IDS_FAILED, Job.Errors.empty() ? Text(IDS_FAILED_TEXT) : Job.Errors);
    if (EnterArchive(Main.Archive.Path))
        Main.Inner = Inner;
    Refresh();
}

static void
Add(const std::vector<std::wstring> &Files)
{
    std::wstring Created;

    if (!Main.InArchive)
    {
        if (NeedSelection(Files) && AddFiles(Main.Window, Files, Created))
            Refresh();
        return;
    }
    if (Files.empty() || !Changeable())
        return;
    ChangeArchive(IDS_WORK_ADD, L"a " + Quote(Main.Archive.Path) + L" @" + Quote(WriteList(Files)));
}

static std::vector<std::wstring>
ChooseFiles()
{
    std::vector<WCHAR> Names(32768);
    std::vector<std::wstring> Files;
    OPENFILENAMEW File = { sizeof(File) };

    File.hwndOwner = Main.Window;
    File.lpstrFile = Names.data();
    File.nMaxFile = (DWORD)Names.size();
    File.Flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&File))
        return Files;
    PCWSTR Next = Names.data() + wcslen(Names.data()) + 1;
    if (!*Next)
        Files.push_back(Names.data());
    for (; *Next; Next += wcslen(Next) + 1)
        Files.push_back(std::wstring(Names.data()) + L"\\" + Next);
    return Files;
}

static void
Extract(bool Here)
{
    EXTRACT_OPTIONS Options;
    ARCHIVE Archive;
    WCHAR Folder[MAX_PATH];
    const std::vector<std::wstring> Names = Main.InArchive ? Selection() : std::vector<std::wstring>();

    if (!CurrentArchive(Archive))
        return;
    StringCchCopyW(Folder, ARRAYSIZE(Folder), Archive.Path.c_str());
    if (Here)
        PathRemoveFileSpecW(Folder);
    else
        PathRemoveExtensionW(Folder);
    Options.Folder = Folder;
    if (!Here && !AskExtract(Main.Window, Options))
        return;
    if (ExtractArchive(Main.Window, Archive, Options, Names) && Options.OpenFolder)
        ShellExecuteW(Main.Window, L"open", Options.Folder.c_str(), NULL, NULL, SW_SHOWNORMAL);
    if (Main.InArchive)
        Main.Archive.Password = Archive.Password;
    else
        Refresh();
}

static void
Test()
{
    ARCHIVE Archive;
    JOB Job;

    if (!CurrentArchive(Archive))
        return;
    for (;;)
    {
        Job.Title = IDS_WORK_TEST;
        Job.Password = Archive.Password;
        Job.Arguments = L"t " + Quote(Archive.Path);
        if (Perform(Main.Window, Job))
            return Say(Main.Window, MAKEINTRESOURCEW(IDI_WINRVW), IDS_TEST_OK, Text(IDS_TEST_OK_TEXT));
        if (Job.ExitCode == ERROR_CANCELLED)
            return;
        if (!Job.WrongPassword)
            break;
        if (!AskPassword(Main.Window, Archive.Path, Archive.Password))
            return;
    }
    Say(Main.Window, TD_ERROR_ICON, IDS_FAILED, Job.Errors.empty() ? Text(IDS_FAILED_TEXT) : Job.Errors);
}

static void
Launch(const std::wstring &Path)
{
    WCHAR Self[MAX_PATH];

    if (IsArchive(Path) && GetModuleFileNameW(NULL, Self, ARRAYSIZE(Self)))
        ShellExecuteW(Main.Window, NULL, Self, Quote(Path).c_str(), NULL, SW_SHOWNORMAL);
    else
        ShellExecuteW(Main.Window, NULL, Path.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

static void
View(const ROW &Row)
{
    EXTRACT_OPTIONS Options;

    if (!Main.InArchive)
        return Launch(Row.Path);
    Options.Folder = TempFolder();
    if (ExtractArchive(Main.Window, Main.Archive, Options, { Row.Path }))
        Launch(Options.Folder + L"\\" + Row.Path);
}

static void
Open(INT Index)
{
    if (Index < 0 || (SIZE_T)Index >= Main.Rows.size())
        return;
    const ROW Row = Main.Rows[Index];

    if (Row.Up)
        return GoUp();
    if (Row.Folder && Main.InArchive)
    {
        Main.Inner = Row.Path;
        return Refresh();
    }
    if (Row.Folder)
        return GoTo(Row.Path);
    if (!Main.InArchive && IsArchive(Row.Path))
    {
        EnterArchive(Row.Path);
        return;
    }
    View(Row);
}

static void
Delete()
{
    const std::vector<std::wstring> Names = Selection();

    if (!NeedSelection(Names) || (Main.InArchive && !Changeable()) ||
        !Confirm(Main.Window, IDS_DELETE_ASK, Format(IDS_DELETE_TEXT, (ULONG)Names.size(), Names[0].c_str())))
        return;
    if (Main.InArchive)
        return ChangeArchive(IDS_WORK_DELETE, L"d -spd " + Quote(Main.Archive.Path) + L" @" + Quote(WriteList(Names)));

    std::wstring List;
    SHFILEOPSTRUCTW Operation = { Main.Window, FO_DELETE };
    for (const std::wstring &Name : Names)
        List += Name + L'\0';
    Operation.pFrom = List.c_str();
    Operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION;
    SHFileOperationW(&Operation);
    Refresh();
}

static void
Rename()
{
    const std::vector<std::wstring> Names = Selection();
    std::wstring Name, Folder;
    SIZE_T Separator;

    if (!NeedSelection(Names) || (Main.InArchive && !Changeable()))
        return;
    Separator = Names[0].rfind(L'\\');
    Folder = Separator == std::wstring::npos ? L"" : Names[0].substr(0, Separator + 1);
    Name = Names[0].substr(Folder.size());
    const std::wstring Old = Name;
    if (!AskText(Main.Window, IDS_RENAME_TITLE, IDS_RENAME_LABEL, Name) || Name == Old ||
        Name.find_first_of(L"\\/:*?\"<>|") != std::wstring::npos)
        return;
    if (Main.InArchive)
        return ChangeArchive(IDS_WORK_RENAME, L"rn -spd " + Quote(Main.Archive.Path) + L" " + Quote(Names[0]) + L" " +
                             Quote(Folder + Name));
    if (!MoveFileW(Names[0].c_str(), (Folder + Name).c_str()))
        Say(Main.Window, TD_ERROR_ICON, IDS_FAILED, Text(IDS_FAILED_TEXT));
    Refresh();
}

static void
NewFolder()
{
    std::wstring Name;

    if (Main.InArchive || Main.Folder.empty() || !AskText(Main.Window, IDS_MENU_NEW_FOLDER, IDS_FOLDER_LABEL, Name))
        return;
    CreateDirectoryW((Main.Folder + L"\\" + Name).c_str(), NULL);
    Refresh();
}

static void
FindOnDisk(const std::wstring &Folder, PCWSTR Pattern, INT Depth)
{
    WIN32_FIND_DATAW Data;
    HANDLE Find = FindFirstFileW((Folder + L"\\*").c_str(), &Data);

    if (Find == INVALID_HANDLE_VALUE)
        return;
    do
    {
        const std::wstring Path = Folder + L"\\" + Data.cFileName;

        if (!wcscmp(Data.cFileName, L".") || !wcscmp(Data.cFileName, L".."))
            continue;
        if (PathMatchSpecW(Data.cFileName, Pattern) && Main.Rows.size() < 10000)
        {
            ROW Row;

            Row.Name = Path.substr(Main.Folder.size() + (Main.Folder.back() == L'\\' ? 0 : 1));
            Row.Path = Path;
            Row.Folder = (Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            Row.Size = ((ULONGLONG)Data.nFileSizeHigh << 32) | Data.nFileSizeLow;
            Row.Time = Data.ftLastWriteTime;
            TypeOf(Row, true);
            Main.Rows.push_back(Row);
        }
        if ((Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            !(Data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && Depth < 32)
            FindOnDisk(Path, Pattern, Depth + 1);
    } while (FindNextFileW(Find, &Data));
    FindClose(Find);
}

static void
Search()
{
    std::wstring Pattern;

    if (!Main.InArchive && Main.Folder.empty())
        return;
    if (!AskText(Main.Window, IDS_FIND_TITLE, IDS_FIND_LABEL, Pattern))
        return;
    if (Pattern.find_first_of(L"*?") == std::wstring::npos)
        Pattern = L"*" + Pattern + L"*";
    SetCursor(LoadCursorW(NULL, (PCWSTR)IDC_WAIT));
    Main.Rows.clear();
    Main.Rows.push_back(UpRow());
    if (Main.InArchive)
    {
        for (const ENTRY &Entry : Main.Archive.Entries)
        {
            ROW Row;

            if (!PathMatchSpecW(PathFindFileNameW(Entry.Path.c_str()), Pattern.c_str()))
                continue;
            Row.Name = Row.Path = Entry.Path;
            Row.Folder = Entry.Folder;
            Row.Size = Entry.Size;
            Row.Packed = Entry.Packed;
            Row.Time = Entry.Time;
            Row.Crc = Entry.Crc;
            TypeOf(Row, false);
            Main.Rows.push_back(Row);
        }
    }
    else
    {
        FindOnDisk(Main.Folder.back() == L'\\' ? Main.Folder.substr(0, Main.Folder.size() - 1) : Main.Folder,
                   Pattern.c_str(), 0);
    }
    if (Main.Rows.size() == 1)
    {
        Refresh();
        return Say(Main.Window, TD_INFORMATION_ICON, IDS_NOTHING_FOUND, Pattern);
    }
    ShowRows();
    Main.Results = true;
    SendMessageW(Main.Status, SB_SETTEXTW, 0, (LPARAM)Format(IDS_FOUND, (ULONG)Main.Rows.size() - 1).c_str());
}

static void
Information()
{
    ARCHIVE Archive;
    WIN32_FILE_ATTRIBUTE_DATA Data = {};
    ULONGLONG Size = 0, Whole;
    ULONG Files = 0, Folders = 0;
    bool Encrypted = false;

    if (!CurrentArchive(Archive))
        return;
    for (const ENTRY &Entry : Archive.Entries)
    {
        (Entry.Folder ? Folders : Files)++;
        Size += Entry.Size;
        Encrypted = Encrypted || Entry.Encrypted;
    }
    GetFileAttributesExW(Archive.Path.c_str(), GetFileExInfoStandard, &Data);
    Whole = ((ULONGLONG)Data.nFileSizeHigh << 32) | Data.nFileSizeLow;
    TaskDialog(Main.Window, NULL, Text(IDS_APP).c_str(), PathFindFileNameW(Archive.Path.c_str()),
               Format(IDS_INFO_TEXT, Archive.Type.c_str(), Files, Folders, SizeText(Size).c_str(), SizeText(Whole).c_str(),
                      Size ? (ULONG)(Whole * 100 / Size) : 100,
                      Text(Encrypted || !Archive.Password.empty() ? IDS_YES : IDS_NO).c_str()).c_str(),
               TDCBF_OK_BUTTON, MAKEINTRESOURCEW(IDI_WINRVW), NULL);
}

static HMENU
CreateBar()
{
    static const struct { UINT Command, Name; PCWSTR Key; } Items[] =
    {
        { 0, IDS_MENU_FILE, NULL },
        { ID_OPEN, IDS_MENU_OPEN, L"Ctrl+O" }, { ID_NEW_FOLDER, IDS_MENU_NEW_FOLDER, L"F7" },
        { ID_PASSWORD, IDS_MENU_PASSWORD, L"Ctrl+P" }, { ID_SELECT_ALL, IDS_MENU_SELECT_ALL, L"Ctrl+A" },
        { ID_REFRESH, IDS_MENU_REFRESH, L"F5" }, { ID_EXIT, IDS_MENU_EXIT, L"Alt+F4" },
        { 0, IDS_MENU_COMMANDS, NULL },
        { ID_ADD, IDS_MENU_ADD, L"Alt+A" }, { ID_EXTRACT, IDS_MENU_EXTRACT, L"Alt+E" },
        { ID_EXTRACT_HERE, IDS_MENU_HERE, L"Alt+W" }, { ID_TEST, IDS_MENU_TEST, L"Alt+T" },
        { ID_VIEW, IDS_MENU_VIEW, L"Alt+V" }, { ID_DELETE, IDS_MENU_DELETE, L"Del" },
        { ID_RENAME, IDS_MENU_RENAME, L"F2" }, { ID_FIND, IDS_MENU_FIND, L"F3" }, { ID_INFO, IDS_MENU_INFO, L"Alt+I" },
        { 0, IDS_MENU_HELP, NULL }, { ID_ABOUT, IDS_MENU_ABOUT, L"F1" },
    };
    HMENU Bar = CreateMenu(), Menu = NULL;

    for (const auto &Item : Items)
    {
        if (!Item.Command)
        {
            Menu = CreatePopupMenu();
            AppendMenuW(Bar, MF_POPUP, (UINT_PTR)Menu, Text(Item.Name).c_str());
        }
        else
        {
            AppendMenuW(Menu, MF_STRING, Item.Command, (Text(Item.Name) + L"\t" + Item.Key).c_str());
        }
    }
    return Bar;
}

static void
ShowContextMenu(INT X, INT Y)
{
    HMENU Menu = CreatePopupMenu();

    for (UINT Item : { ID_VIEW, ID_EXTRACT, ID_EXTRACT_HERE, ID_ADD, ID_TEST, 0, ID_RENAME, ID_DELETE, 0, ID_INFO })
    {
        WCHAR Name[128];

        if (!Item)
            AppendMenuW(Menu, MF_SEPARATOR, 0, NULL);
        else if (GetMenuStringW(GetMenu(Main.Window), Item, Name, ARRAYSIZE(Name), MF_BYCOMMAND))
            AppendMenuW(Menu, MF_STRING, Item, Name);
    }
    if (X == -1 && Y == -1)
    {
        POINT Point = { Scale(40), Scale(40) };

        ClientToScreen(Main.List, &Point);
        X = Point.x;
        Y = Point.y;
    }
    TrackPopupMenu(Menu, TPM_RIGHTBUTTON, X, Y, 0, Main.Window, NULL);
    DestroyMenu(Menu);
}

static LRESULT CALLBACK
AddressProc(HWND Window, UINT Msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
    if (Msg == WM_KEYDOWN && wParam == VK_RETURN)
    {
        PostMessageW(Main.Window, WM_COMMAND, ID_GO, 0);
        return 0;
    }
    if (Msg == WM_CHAR && wParam == VK_RETURN)
        return 0;
    return DefSubclassProc(Window, Msg, wParam, lParam);
}

static void
CreateControls(HWND Window)
{
    static const struct { UINT Name; INT Width, Format; } Columns[] =
    {
        { IDS_COL_NAME, 260, LVCFMT_LEFT }, { IDS_COL_SIZE, 90, LVCFMT_RIGHT }, { IDS_COL_PACKED, 90, LVCFMT_RIGHT },
        { IDS_COL_TYPE, 150, LVCFMT_LEFT }, { IDS_COL_TIME, 130, LVCFMT_LEFT }, { IDS_COL_CRC, 80, LVCFMT_LEFT },
    };
    HINSTANCE Instance = GetModuleHandleW(NULL);
    NONCLIENTMETRICSW Metrics = { sizeof(Metrics) };
    SHFILEINFOW Info;
    HIMAGELIST Images;
    HBITMAP Strip;
    TBBUTTON Buttons[8] = {};

    Main.Window = Window;
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, GetDpiForWindow(Window));
    Main.Font = CreateFontIndirectW(&Metrics.lfMessageFont);

    Main.Bar = CreateWindowExW(0, TOOLBARCLASSNAMEW, NULL, WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS |
                               CCS_NODIVIDER | CCS_NOPARENTALIGN | CCS_NORESIZE, 0, 0, 0, 0, Window, NULL, Instance, NULL);
    SendMessageW(Main.Bar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    SendMessageW(Main.Bar, WM_SETFONT, (WPARAM)Main.Font, 0);
    Images = ImageList_Create(32, 32, ILC_COLOR32, 7, 0);
    Strip = (HBITMAP)LoadImageW(Instance, MAKEINTRESOURCEW(IDB_TOOLBAR), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    ImageList_Add(Images, Strip, NULL);
    DeleteObject(Strip);
    SendMessageW(Main.Bar, TB_SETIMAGELIST, 0, (LPARAM)Images);
    SendMessageW(Main.Bar, TB_SETBITMAPSIZE, 0, MAKELPARAM(32, 32));
    std::wstring Names[7];
    for (INT i = 0; i < 7; i++)
    {
        Names[i] = Text(IDS_TOOL_FIRST + i);
        Buttons[i].iBitmap = i;
        Buttons[i].idCommand = ID_ADD + i;
        Buttons[i].fsState = TBSTATE_ENABLED;
        Buttons[i].fsStyle = BTNS_BUTTON;
        Buttons[i].iString = (INT_PTR)Names[i].c_str();
    }
    SendMessageW(Main.Bar, TB_ADDBUTTONSW, 7, (LPARAM)Buttons);
    SendMessageW(Main.Bar, TB_SETBUTTONSIZE, 0, MAKELPARAM(Scale(84), Scale(60)));

    Main.Up = CreateWindowExW(0, WC_BUTTONW, L"\x2191", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 0, 0, Window,
                              (HMENU)ID_UP, Instance, NULL);
    Main.Address = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, NULL, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                   0, 0, 0, 0, Window, NULL, Instance, NULL);
    SetWindowSubclass(Main.Address, AddressProc, 0, 0);
    SHAutoComplete(Main.Address, SHACF_FILESYSTEM);
    Main.List = CreateWindowExW(0, WC_LISTVIEWW, NULL, WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_OWNERDATA |
                                LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS, 0, 0, 0, 0, Window, NULL, Instance, NULL);
    ListView_SetExtendedListViewStyle(Main.List, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    SetWindowTheme(Main.List, L"Explorer", NULL);
    ListView_SetImageList(Main.List, (HIMAGELIST)SHGetFileInfoW(L"x", FILE_ATTRIBUTE_NORMAL, &Info, sizeof(Info),
                                                                SHGFI_SYSICONINDEX | SHGFI_SMALLICON |
                                                                SHGFI_USEFILEATTRIBUTES), LVSIL_SMALL);
    for (INT i = 0; i < ARRAYSIZE(Columns); i++)
    {
        const std::wstring Name = Text(Columns[i].Name);
        LVCOLUMNW Column = { LVCF_TEXT | LVCF_WIDTH | LVCF_FMT, Columns[i].Format, Scale(Columns[i].Width),
                             (PWSTR)Name.c_str() };

        ListView_InsertColumn(Main.List, i, &Column);
    }
    Main.Status = CreateWindowExW(0, STATUSCLASSNAMEW, NULL, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, Window,
                                  NULL, Instance, NULL);
    for (HWND Control : { Main.Up, Main.Address, Main.List, Main.Status })
        SendMessageW(Control, WM_SETFONT, (WPARAM)Main.Font, 0);
    DragAcceptFiles(Window, TRUE);
}

static void
Arrange()
{
    const INT Gap = Scale(6), Line = Scale(26), Top = Scale(66);
    RECT Client, Status;
    INT Parts[2];

    GetClientRect(Main.Window, &Client);
    SendMessageW(Main.Status, WM_SIZE, 0, 0);
    GetWindowRect(Main.Status, &Status);
    Parts[0] = Client.right / 2;
    Parts[1] = -1;
    SendMessageW(Main.Status, SB_SETPARTS, 2, (LPARAM)Parts);
    MoveWindow(Main.Bar, Gap, Scale(2), Client.right - 2 * Gap, Top - Scale(2), TRUE);
    MoveWindow(Main.Up, Gap, Top + Scale(2), Scale(32), Line, TRUE);
    MoveWindow(Main.Address, Gap + Scale(36), Top + Scale(2), Client.right - 2 * Gap - Scale(36), Line, TRUE);
    MoveWindow(Main.List, 0, Top + Line + Gap, Client.right,
               std::max<LONG>(0, Client.bottom - (Status.bottom - Status.top) - Top - Line - Gap), TRUE);
}

static void
FillItem(LVITEMW &Item)
{
    static WCHAR Buffer[MAX_PATH];

    if (Item.iItem < 0 || (SIZE_T)Item.iItem >= Main.Rows.size())
        return;
    const ROW &Row = Main.Rows[Item.iItem];

    if (Item.mask & LVIF_IMAGE)
        Item.iImage = Row.Icon;
    if (!(Item.mask & LVIF_TEXT))
        return;
    Buffer[0] = 0;
    switch (Item.iSubItem)
    {
        case 0:
            StringCchCopyW(Buffer, ARRAYSIZE(Buffer), Row.Name.c_str());
            break;
        case 1:
            if (!Row.Up && (!Row.Folder || Row.Size))
                StringCchCopyW(Buffer, ARRAYSIZE(Buffer), SizeText(Row.Size).c_str());
            break;
        case 2:
            if (Main.InArchive && Row.Packed)
                StringCchCopyW(Buffer, ARRAYSIZE(Buffer), SizeText(Row.Packed).c_str());
            break;
        case 3:
            StringCchCopyW(Buffer, ARRAYSIZE(Buffer), Row.Type.c_str());
            break;
        case 4:
            if (Row.Time.dwHighDateTime)
            {
                FILETIME Local;
                SYSTEMTIME Time;
                WCHAR Hour[32] = L"";

                if (!FileTimeToLocalFileTime(&Row.Time, &Local) || !FileTimeToSystemTime(&Local, &Time))
                    break;
                GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &Time, NULL, Buffer, ARRAYSIZE(Buffer));
                GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &Time, NULL, Hour, ARRAYSIZE(Hour));
                StringCchCatW(Buffer, ARRAYSIZE(Buffer), L" ");
                StringCchCatW(Buffer, ARRAYSIZE(Buffer), Hour);
            }
            break;
        case 5:
            if (Main.InArchive && Row.Crc)
                StringCchPrintfW(Buffer, ARRAYSIZE(Buffer), L"%08lX", Row.Crc);
            break;
    }
    StringCchCopyW(Item.pszText, Item.cchTextMax, Buffer);
}

static void
Command(UINT Id)
{
    switch (Id)
    {
        case ID_ADD: Add(Main.InArchive ? ChooseFiles() : Selection()); break;
        case ID_EXTRACT: Extract(false); break;
        case ID_EXTRACT_HERE: Extract(true); break;
        case ID_TEST: Test(); break;
        case ID_DELETE: Delete(); break;
        case ID_FIND: Search(); break;
        case ID_INFO: Information(); break;
        case ID_UP: GoUp(); break;
        case ID_RENAME: Rename(); break;
        case ID_NEW_FOLDER: NewFolder(); break;
        case ID_SELECT_ALL: ListView_SetItemState(Main.List, -1, LVIS_SELECTED, LVIS_SELECTED); break;
        case ID_REFRESH: Refresh(); break;
        case ID_EXIT: DestroyWindow(Main.Window); break;

        case ID_VIEW:
        {
            const INT Index = ListView_GetNextItem(Main.List, -1, LVNI_SELECTED);

            if (Index >= 0)
                Open(Index);
            else
                NeedSelection({});
            break;
        }

        case ID_GO:
        {
            WCHAR Path[MAX_PATH];

            GetWindowTextW(Main.Address, Path, ARRAYSIZE(Path));
            GoTo(Path);
            break;
        }

        case ID_OPEN:
        {
            WCHAR Name[MAX_PATH] = L"";
            std::wstring Filter = Text(IDS_FILTER) + L'\0';
            OPENFILENAMEW File = { sizeof(File) };

            for (PCWSTR Type : ArchiveTypes)
                Filter += std::wstring(L"*.") + Type + L";";
            Filter += std::wstring(L"\0*.*\0*.*\0", 10);
            File.hwndOwner = Main.Window;
            File.lpstrFilter = Filter.c_str();
            File.lpstrFile = Name;
            File.nMaxFile = ARRAYSIZE(Name);
            File.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
            if (GetOpenFileNameW(&File))
                GoTo(Name);
            break;
        }

        case ID_PASSWORD:
            if (Main.InArchive)
                AskPassword(Main.Window, Main.Archive.Path, Main.Archive.Password);
            break;

        case ID_ABOUT:
            Say(Main.Window, MAKEINTRESOURCEW(IDI_WINRVW), IDS_ABOUT, Text(IDS_ABOUT_TEXT));
            break;
    }
}

static LRESULT CALLBACK
WindowProc(HWND Window, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    switch (Msg)
    {
        case WM_CREATE:
            CreateControls(Window);
            return 0;

        case WM_SIZE:
            Arrange();
            return 0;

        case WM_SETFOCUS:
            SetFocus(Main.List);
            return 0;

        case WM_GETMINMAXINFO:
            ((MINMAXINFO *)lParam)->ptMinTrackSize.x = 480;
            ((MINMAXINFO *)lParam)->ptMinTrackSize.y = 320;
            return 0;

        case WM_COMMAND:
            Command(LOWORD(wParam));
            return 0;

        case WM_CONTEXTMENU:
            if ((HWND)wParam == Main.List)
                ShowContextMenu(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;

        case WM_DROPFILES:
        {
            HDROP Drop = (HDROP)wParam;
            std::vector<std::wstring> Files;

            for (UINT i = 0, Count = DragQueryFileW(Drop, (UINT)-1, NULL, 0); i < Count; i++)
            {
                WCHAR Path[MAX_PATH];

                if (DragQueryFileW(Drop, i, Path, ARRAYSIZE(Path)))
                    Files.push_back(Path);
            }
            DragFinish(Drop);
            if (!Main.InArchive && Files.size() == 1 && IsArchive(Files[0]))
                EnterArchive(Files[0]);
            else
                Add(Files);
            return 0;
        }

        case WM_NOTIFY:
        {
            NMHDR *Header = (NMHDR *)lParam;

            if (Header->hwndFrom != Main.List)
                break;
            switch (Header->code)
            {
                case LVN_GETDISPINFOW:
                    FillItem(((NMLVDISPINFOW *)lParam)->item);
                    return 0;

                case LVN_ITEMACTIVATE:
                    Open(((NMITEMACTIVATE *)lParam)->iItem >= 0 ? ((NMITEMACTIVATE *)lParam)->iItem
                                                               : ListView_GetNextItem(Main.List, -1, LVNI_FOCUSED));
                    return 0;

                case LVN_KEYDOWN:
                    if (((NMLVKEYDOWN *)lParam)->wVKey == VK_BACK)
                        GoUp();
                    return 0;

                case LVN_ITEMCHANGED:
                case LVN_ODSTATECHANGED:
                    ShowStatus();
                    return 0;

                case LVN_COLUMNCLICK:
                {
                    const INT Column = ((NMLISTVIEW *)lParam)->iSubItem;

                    Main.Descending = Column == Main.SortColumn && !Main.Descending;
                    Main.SortColumn = Column;
                    ShowRows();
                    return 0;
                }
            }
            break;
        }

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(Window, Msg, wParam, lParam);
}

INT
RunWindow(const std::wstring &Path, INT Show)
{
    HINSTANCE Instance = GetModuleHandleW(NULL);
    WNDCLASSEXW Class = { sizeof(Class) };
    WCHAR Documents[MAX_PATH];
    HACCEL Keys = LoadAcceleratorsW(Instance, MAKEINTRESOURCEW(IDR_KEYS));
    const INT Dpi = GetDpiForSystem();
    MSG Msg;

    Class.lpfnWndProc = WindowProc;
    Class.hInstance = Instance;
    Class.hIcon = LoadIconW(Instance, MAKEINTRESOURCEW(IDI_WINRVW));
    Class.hIconSm = Class.hIcon;
    Class.hCursor = LoadCursorW(NULL, (PCWSTR)IDC_ARROW);
    Class.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    Class.lpszClassName = CLASS_NAME;
    RegisterClassExW(&Class);
    if (!CreateWindowExW(WS_EX_CONTROLPARENT, CLASS_NAME, L"WinRVW", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
                         CW_USEDEFAULT, MulDiv(860, Dpi, 96), MulDiv(560, Dpi, 96), NULL, CreateBar(), Instance, NULL))
        return 1;
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, SHGFP_TYPE_CURRENT, Documents)))
        Main.Folder = Documents;
    ShowWindow(Main.Window, Show);
    if (Path.empty())
        Refresh();
    else
        GoTo(Path);

    while (GetMessageW(&Msg, NULL, 0, 0))
    {
        /* The address line keeps its own editing keys */
        if (Msg.hwnd != Main.Address && TranslateAcceleratorW(Main.Window, Keys, &Msg))
            continue;
        if (Msg.hwnd != Main.List && IsDialogMessageW(Main.Window, &Msg) && Msg.message != WM_KEYDOWN)
            continue;
        TranslateMessage(&Msg);
        DispatchMessageW(&Msg);
    }
    return 0;
}
