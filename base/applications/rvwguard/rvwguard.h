/*
 * PROJECT:     RVW OS Antivirus
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Shared declarations: engine runner, background guard and window
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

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

/* Options: DWORD values of GUARD_KEY */
#define OPTION_DOWNLOADS    L"WatchDownloads"
#define OPTION_DESKTOP      L"WatchDesktop"
#define OPTION_REMOVABLE    L"WatchRemovable"
#define OPTION_BEFORE_OPEN  L"CheckBeforeOpen"
#define OPTION_UNWANTED     L"FindUnwanted"
#define OPTION_ASK          L"AskBeforeIsolating"
#define OPTION_SCHEDULE     L"Schedule"
#define OPTION_SCHEDULED    L"ScheduledScan"

typedef enum _GUARD_SCHEDULE
{
    ScheduleNever,
    ScheduleDaily,
    ScheduleWeekly,
    ScheduleMonthly
} GUARD_SCHEDULE;

typedef enum _GUARD_AREA
{
    AreaQuick,
    AreaFiles,
    AreaComputer
} GUARD_AREA;

/* Not from the engine: a program with the name of a document */
#define THREAT_DISGUISED    L"RVW.Disguised"
#define MAX_AREA_PATHS      26
#define MAX_FOUND           32

typedef struct _FOUND_ITEM
{
    WCHAR Path[MAX_PATH];
    WCHAR Threat[128];
    BOOL Moved;
} FOUND_ITEM, *PFOUND_ITEM;

typedef struct _SCAN_RESULT
{
    ULONG Scanned;
    ULONG Found;
    ULONG Moved;
    FOUND_ITEM Items[MAX_FOUND];
} SCAN_RESULT, *PSCAN_RESULT;

/* What a window shows while the engine works */
typedef struct _SCAN_PROGRESS
{
    SRWLOCK Lock;
    ULONG Files;
    ULONG Found;
    WCHAR Current[MAX_PATH];
} SCAN_PROGRESS, *PSCAN_PROGRESS;

/* A line of the log of the quarantine */
typedef struct _GUARD_EVENT
{
    WCHAR Time[32];
    WCHAR Threat[128];
    WCHAR Path[MAX_PATH];
    WCHAR Kept[MAX_PATH];
} GUARD_EVENT, *PGUARD_EVENT;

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
               _Inout_opt_ PSCAN_PROGRESS Progress, _Out_ PSCAN_RESULT Result);
BOOL GuardIsolate(_In_ PCWSTR Path, _In_ PCWSTR Threat);
ULONGLONG GuardNow(VOID);
ULONGLONG GuardReadTime(_In_ PCWSTR Name);
VOID GuardWriteTime(_In_ PCWSTR Name, _In_ ULONGLONG Time);
BOOL GuardEnabled(VOID);
VOID GuardEnable(_In_ BOOL Enable);

/* store.c */
DWORD GuardOption(_In_ PCWSTR Name);
VOID GuardSetOption(_In_ PCWSTR Name, _In_ DWORD Value);
PWSTR GuardExclusions(VOID);
BOOL GuardIsExcluded(_In_ PCWSTR Path);
VOID GuardExclude(_In_ PCWSTR Path, _In_ BOOL Exclude);
ULONG GuardEvents(_Out_writes_(Count) PGUARD_EVENT Events, _In_ ULONG Count);
VOID GuardRecord(_In_ PCWSTR Threat, _In_ PCWSTR Path, _In_ PCWSTR Kept);
BOOL GuardRestore(_In_ const GUARD_EVENT *Event);
BOOL GuardForget(_In_ const GUARD_EVENT *Event);
ULONG GuardArea(_In_ GUARD_AREA Area, _Out_writes_(MAX_AREA_PATHS) WCHAR (*Paths)[MAX_PATH]);
BOOL GuardIsDoubtful(_In_ PCWSTR Threat);

/* open.c */
BOOL GuardIsProgram(_In_ PCWSTR Path);
BOOL GuardIsDisguised(_In_ PCWSTR Path);
VOID GuardMarkClean(_In_ PCWSTR Path);
BOOL GuardIsMarkedClean(_In_ PCWSTR Path);
INT RunOpenCheck(_In_ PCWSTR Path);

/* guard.c */
VOID GuardQueueDrive(_In_ WCHAR Drive);
INT RunGuard(VOID);

/* tray.c */
VOID StartTray(VOID);

/* messages.c */
VOID GuardText(_Out_writes_(Size) PWSTR Text, _In_ SIZE_T Size, _In_ UINT Id, ...);
VOID ShowFound(_In_opt_ HWND Owner, _Inout_ PSCAN_RESULT Result);
INT ShowQuestion(_In_opt_ HWND Owner, _In_ PCWSTR Icon, _In_ PCWSTR Heading, _In_opt_ PCWSTR Text, _In_ UINT Yes, _In_ UINT No,
                 _In_ INT Default);

/* panel.cpp */
INT RunPanel(_In_opt_ PCWSTR ScanPath);

#ifdef __cplusplus
}
#endif
