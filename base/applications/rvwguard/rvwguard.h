/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Shared declarations: engine runner, background guard and window
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <wininet.h>
#include <wincrypt.h>

#include "resource.h"

#define GUARD_KEY           L"Software\\RVW OS\\Antivirus"
#define GUARD_MUTEX         L"Local\\RVW OS Antivirus"
#define VALUE_ENABLED       L"Enabled"
#define VALUE_LAST_UPDATE   L"LastUpdate"
#define VALUE_LAST_SCAN     L"LastScan"
#define VALUE_WEEK_START    L"WeekStart"
#define VALUE_ENGINE        L"Engine"
#define VALUE_LAST_ENGINE   L"LastEngineCheck"
/* For the welcome window: there are signatures, and the engine that uses them */
#define VALUE_READY         L"Ready"
#define VALUE_RUNNING       L"Running"
#define VALUE_TOLD          L"Told"

#define SECONDS(n)          ((ULONGLONG)(n) * 10000000)
#define HOURS(n)            SECONDS((n) * 3600ULL)
#define DAYS(n)             HOURS((n) * 24ULL)

typedef struct _SCAN_RESULT
{
    ULONG Scanned;
    ULONG Found;
    ULONG Moved;
    WCHAR First[MAX_PATH];
    WCHAR Threat[128];
} SCAN_RESULT, *PSCAN_RESULT;

/* engine.c */
BOOL GuardDirectories(VOID);
BOOL GuardHasSignatures(VOID);
PCWSTR GuardQuarantine(VOID);
BOOL GuardUpdate(_In_opt_ HANDLE Cancel);
VOID GuardEngineVersion(_Out_writes_(Size) PWSTR Text, _In_ SIZE_T Size);
BOOL GuardAdoptEngine(_In_ PCWSTR Package, _In_ PCWSTR Version);
/* signature.c */
BOOL SignedByTalos(_In_ PCWSTR Package, _In_ PCWSTR SignaturePath);

BOOL GuardUpdateEngine(VOID);
BOOL GuardScan(_In_reads_(Count) PCWSTR const *Paths, _In_ ULONG Count, _In_ BOOL Background, _In_opt_ HANDLE Cancel,
               _Out_ PSCAN_RESULT Result);
ULONGLONG GuardNow(VOID);
ULONGLONG GuardReadTime(_In_ PCWSTR Name);
VOID GuardWriteTime(_In_ PCWSTR Name, _In_ ULONGLONG Time);
BOOL GuardEnabled(VOID);
VOID GuardEnable(_In_ BOOL Enable);

/* guard.c */
INT RunGuard(VOID);

/* tray.c */
VOID StartTray(VOID);

/* panel.c */
VOID GuardText(_Out_writes_(Size) PWSTR Text, _In_ SIZE_T Size, _In_ UINT Id, ...);
VOID ShowFound(_In_opt_ HWND Owner, _In_ const SCAN_RESULT *Result);
INT RunScan(_In_ PCWSTR Path);
INT RunPanel(VOID);
