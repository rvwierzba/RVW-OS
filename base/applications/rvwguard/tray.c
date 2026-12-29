/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The shield next to the clock, and what the guard tells the welcome window
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "rvwguard.h"
#include <libernt/trayicons.h>
#include <dbt.h>

#define TRAY_ID         1
#define TRAY_MESSAGE    (WM_APP + 1)
#define TRAY_TIMER      1

static UINT Shown;
static UINT TaskbarCreated;

static UINT
CurrentIcon(VOID)
{
    return !GuardEnabled() ? IDI_TRAY_OFF : GuardHasSignatures() ? IDI_TRAY_PROTECTED : IDI_TRAY_PREPARING;
}

static VOID
Publish(VOID)
{
    WCHAR Version[64];
    DWORD Ready = GuardHasSignatures();

    GuardEngineVersion(Version, ARRAYSIZE(Version));
    RegSetKeyValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_RUNNING, REG_SZ, Version,
                    (DWORD)((wcslen(Version) + 1) * sizeof(WCHAR)));
    RegSetKeyValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_READY, REG_DWORD, &Ready, sizeof(Ready));
}

static VOID
ShowIcon(_In_ HWND Window, _In_ UINT Icon, _In_ BOOL Again)
{
    NOTIFYICONDATAW Data = { sizeof(Data), Window, TRAY_ID, NIF_ICON | NIF_MESSAGE | NIF_TIP, TRAY_MESSAGE };
    HINSTANCE Instance = GetModuleHandleW(NULL);
    WCHAR Title[64], Status[64];
    DWORD Told = FALSE, Size = sizeof(Told);

    GuardText(Title, ARRAYSIZE(Title), IDS_TITLE);
    GuardText(Status, ARRAYSIZE(Status), Icon == IDI_TRAY_OFF ? IDS_DISABLED : Icon == IDI_TRAY_PROTECTED ? IDS_PROTECTED
                                                                                                         : IDS_PREPARING);
    StringCchPrintfW(Data.szTip, ARRAYSIZE(Data.szTip), L"%s\n%s", Title, Status);
    Data.hIcon = LoadImageW(Instance, MAKEINTRESOURCEW(ShellTrayIconId(Instance, Icon)), IMAGE_ICON, ShellTrayIconRenderSize(),
                            ShellTrayIconRenderSize(), 0);
    /* Said once, when the first signatures are there */
    RegGetValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_TOLD, RRF_RT_REG_DWORD, NULL, &Told, &Size);
    if (Icon == IDI_TRAY_PROTECTED && !Told)
    {
        Data.uFlags |= NIF_INFO;
        Data.dwInfoFlags = NIIF_INFO;
        StringCchCopyW(Data.szInfoTitle, ARRAYSIZE(Data.szInfoTitle), Status);
        GuardText(Data.szInfo, ARRAYSIZE(Data.szInfo), IDS_ACTIVE_TEXT);
    }
    if (Shell_NotifyIconW(Again ? NIM_ADD : NIM_MODIFY, &Data) || Shell_NotifyIconW(Again ? NIM_MODIFY : NIM_ADD, &Data))
    {
        Shown = Icon;
        if (Data.uFlags & NIF_INFO)
        {
            Told = TRUE;
            RegSetKeyValueW(HKEY_CURRENT_USER, GUARD_KEY, VALUE_TOLD, REG_DWORD, &Told, sizeof(Told));
        }
    }
    if (Data.hIcon)
        DestroyIcon(Data.hIcon);
}

static VOID
OpenPanel(VOID)
{
    WCHAR Path[MAX_PATH];

    if (GetModuleFileNameW(NULL, Path, ARRAYSIZE(Path)))
        ShellExecuteW(NULL, L"open", Path, NULL, NULL, SW_SHOWNORMAL);
}

static LRESULT CALLBACK
TrayProc(HWND Window, UINT Message, WPARAM wParam, LPARAM lParam)
{
    if (Message == WM_TIMER)
    {
        static UINT Ticks;
        const UINT Icon = CurrentIcon();

        /* The engine can be a new one by now */
        if (Icon != Shown || ++Ticks % 60 == 0)
            Publish();
        if (Icon != Shown)
        {
            ShowIcon(Window, Icon, !Shown);
        }
        return 0;
    }
    /* A pen drive or a card came in */
    if (Message == WM_DEVICECHANGE && wParam == DBT_DEVICEARRIVAL && lParam &&
        ((PDEV_BROADCAST_HDR)lParam)->dbch_devicetype == DBT_DEVTYP_VOLUME)
    {
        const DWORD Mask = ((PDEV_BROADCAST_VOLUME)lParam)->dbcv_unitmask;

        for (ULONG i = 0; i < 26; i++)
        {
            if (Mask & (1UL << i))
                GuardQueueDrive((WCHAR)(L'A' + i));
        }
        return TRUE;
    }
    if (Message == TRAY_MESSAGE)
    {
        if (lParam == WM_LBUTTONUP || lParam == WM_RBUTTONUP || lParam == NIN_BALLOONUSERCLICK)
            OpenPanel();
        return 0;
    }
    if (Message == TaskbarCreated && TaskbarCreated)
    {
        ShowIcon(Window, CurrentIcon(), TRUE);
        return 0;
    }
    if (ShellTrayColorsChanged(Message, lParam))
        ShowIcon(Window, CurrentIcon(), FALSE);
    return DefWindowProcW(Window, Message, wParam, lParam);
}

static DWORD WINAPI
TrayThread(_In_ PVOID Parameter)
{
    WNDCLASSW Class = { 0, TrayProc };
    HWND Window;
    MSG Message;

    Class.hInstance = GetModuleHandleW(NULL);
    Class.lpszClassName = L"RVWGuardTray";
    TaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (!RegisterClassW(&Class))
        return 1;
    /* A hidden window rather than a message-only one, which would miss the broadcasts */
    Window = CreateWindowExW(WS_EX_TOOLWINDOW, Class.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, Class.hInstance, NULL);
    if (!Window)
        return 1;
    Publish();
    SetTimer(Window, TRAY_TIMER, 1500, NULL);
    while (GetMessageW(&Message, NULL, 0, 0) > 0)
        DispatchMessageW(&Message);
    return 0;
}

VOID
StartTray(VOID)
{
    HANDLE Thread = CreateThread(NULL, 0, TrayThread, NULL, 0, NULL);

    if (Thread)
        CloseHandle(Thread);
}
