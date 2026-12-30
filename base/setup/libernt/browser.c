/*
 * PROJECT:     RVW OS Setup
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Lets Firefox open on a page instead of its introduction, notices and offers
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "libernt.h"
#include "update.h"

/* Defaults, so whoever wants something else changes it in the browser. The terms of use stay: they are for the user. */
static const CHAR BrowserPreferences[] =
    "pref(\"browser.aboutwelcome.enabled\", false);\r\n"
    "pref(\"browser.startup.homepage_override.mstone\", \"ignore\");\r\n"
    "pref(\"startup.homepage_welcome_url\", \"\");\r\n"
    "pref(\"startup.homepage_welcome_url.additional\", \"\");\r\n"
    "pref(\"browser.shell.checkDefaultBrowser\", false);\r\n"
    "pref(\"browser.startup.windowsLaunchOnLogin.enabled\", false);\r\n"
    "pref(\"browser.startup.windowsLaunchOnLogin.defaultEnabled\", false);\r\n"
    "pref(\"browser.startup.windowsLaunchOnLogin.disableLaunchOnLoginPrompt\", true);\r\n"
    "pref(\"browser.newtabpage.activity-stream.asrouter.userprefs.cfr.addons\", false);\r\n"
    "pref(\"browser.newtabpage.activity-stream.asrouter.userprefs.cfr.features\", false);\r\n";

VOID
WriteBrowserPreferences(
    _In_ PCWSTR Folder)
{
    CHAR Current[sizeof(BrowserPreferences) + 1];
    WCHAR Path[MAX_PATH];
    DWORD Read = 0, Written;
    HANDLE File;

    if (FAILED(StringCchPrintfW(Path, ARRAYSIZE(Path), L"%s\\firefox.exe", Folder)) ||
        GetFileAttributesW(Path) == INVALID_FILE_ATTRIBUTES ||
        FAILED(StringCchPrintfW(Path, ARRAYSIZE(Path), L"%s\\defaults\\pref\\rvwos-start.js", Folder)))
    {
        return;
    }

    File = CreateFileW(Path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return;
    if (!ReadFile(File, Current, sizeof(Current), &Read, NULL) || Read != sizeof(BrowserPreferences) - 1 ||
        memcmp(Current, BrowserPreferences, Read) != 0)
    {
        SetFilePointer(File, 0, NULL, FILE_BEGIN);
        WriteFile(File, BrowserPreferences, sizeof(BrowserPreferences) - 1, &Written, NULL);
        SetEndOfFile(File);
    }
    CloseHandle(File);
}
