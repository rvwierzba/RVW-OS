/*
 * PROJECT:     WinRVW
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Command line: open an archive, or do one job for the menu of a file
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "winrvw.h"

#define COLLECTOR L"WinRVW.Collector"

/* The shell starts one process per selected file; the first one gathers the files of the others */
static std::vector<std::wstring> Collected;

static LRESULT CALLBACK
CollectorProc(HWND Window, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    if (Msg == WM_COPYDATA)
    {
        const COPYDATASTRUCT *Data = (const COPYDATASTRUCT *)lParam;

        Collected.push_back(std::wstring((PCWSTR)Data->lpData, Data->cbData / sizeof(WCHAR)));
        SetTimer(Window, 1, 500, NULL);
        return TRUE;
    }
    if (Msg == WM_TIMER)
        DestroyWindow(Window);
    if (Msg == WM_DESTROY)
        PostQuitMessage(0);
    return DefWindowProcW(Window, Msg, wParam, lParam);
}

static bool
Collect(const std::wstring &Path)
{
    HANDLE Mutex = CreateMutexW(NULL, FALSE, L"Local\\" COLLECTOR);
    WNDCLASSW Class = {};
    HWND Window;
    MSG Msg;

    WaitForSingleObject(Mutex, 5000);
    Window = FindWindowExW(HWND_MESSAGE, NULL, COLLECTOR, NULL);
    if (Window)
    {
        COPYDATASTRUCT Data = { 0, (DWORD)(Path.size() * sizeof(WCHAR)), (PVOID)Path.c_str() };
        DWORD_PTR Taken = 0;

        if (SendMessageTimeoutW(Window, WM_COPYDATA, 0, (LPARAM)&Data, SMTO_NORMAL, 2000, &Taken) && Taken)
        {
            ReleaseMutex(Mutex);
            return false;
        }
    }
    Class.lpfnWndProc = CollectorProc;
    Class.hInstance = GetModuleHandleW(NULL);
    Class.lpszClassName = COLLECTOR;
    RegisterClassW(&Class);
    Window = CreateWindowExW(0, COLLECTOR, NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, Class.hInstance, NULL);
    ReleaseMutex(Mutex);
    Collected.push_back(Path);
    SetTimer(Window, 1, 500, NULL);
    while (GetMessageW(&Msg, NULL, 0, 0))
        DispatchMessageW(&Msg);
    CloseHandle(Mutex);
    return true;
}

static INT
ExtractNow(const std::wstring &Path, bool OwnFolder)
{
    EXTRACT_OPTIONS Options;
    ARCHIVE Archive;
    WCHAR Folder[MAX_PATH];

    Archive.Path = Path;
    if (!OpenArchive(NULL, Archive))
        return 1;
    StringCchCopyW(Folder, ARRAYSIZE(Folder), Path.c_str());
    if (OwnFolder)
        PathRemoveExtensionW(Folder);
    else
        PathRemoveFileSpecW(Folder);
    Options.Folder = Folder;
    /* Nobody was asked, so nothing is overwritten */
    Options.Overwrite = 2;
    return ExtractArchive(NULL, Archive, Options, {}) ? 0 : 1;
}

INT WINAPI
wWinMain(_In_ HINSTANCE Instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ INT Show)
{
    INITCOMMONCONTROLSEX Controls = { sizeof(Controls), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES };
    INT Count = 0, Result;
    PWSTR *Arguments = CommandLineToArgvW(GetCommandLineW(), &Count);
    const std::wstring First = Count > 1 ? Arguments[1] : L"", Second = Count > 2 ? Arguments[2] : L"";

    InitCommonControlsEx(&Controls);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (First == L"/add" && !Second.empty())
    {
        std::wstring Created;

        Result = !Collect(Second) || AddFiles(NULL, Collected, Created) ? 0 : 1;
    }
    else if ((First == L"/here" || First == L"/to") && !Second.empty())
    {
        Result = ExtractNow(Second, First == L"/to");
    }
    else
    {
        Result = RunWindow(First, Show);
    }
    CoUninitialize();
    return Result;
}
