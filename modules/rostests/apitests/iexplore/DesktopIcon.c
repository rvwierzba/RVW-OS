/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Simple Web Browser icon of the desktop
 * COPYRIGHT:   Copyright 2026 Ahmed ARIF <arif.ing@outlook.com>
 */

#define COBJMACROS
#include <apitest.h>
#include <shlobj.h>
#include <shlwapi.h>

START_TEST(DesktopIcon)
{
    static const WCHAR Internet[] = L"::{871C5380-42A0-1069-A2EA-08002B30309D}";
    IShellFolder *Desktop = NULL;
    PIDLIST_RELATIVE Item = NULL;
    WCHAR Text[MAX_PATH];
    STRRET Name;
    HRESULT hr, Initialized;

    Initialized = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    hr = SHGetDesktopFolder(&Desktop);
    ok(hr == S_OK, "SHGetDesktopFolder returned 0x%08lx\n", hr);
    if (FAILED(hr))
        return;

    hr = IShellFolder_ParseDisplayName(Desktop, NULL, NULL, (PWSTR)Internet, NULL, &Item, NULL);
    ok(hr == S_OK, "The desktop does not know %ls: 0x%08lx\n", Internet, hr);
    if (SUCCEEDED(hr))
    {
        Text[0] = 0;
        hr = IShellFolder_GetDisplayNameOf(Desktop, (PCUITEMID_CHILD)Item, SHGDN_NORMAL, &Name);
        ok(hr == S_OK, "GetDisplayNameOf returned 0x%08lx\n", hr);
        if (SUCCEEDED(hr))
            StrRetToBufW(&Name, (PCUITEMID_CHILD)Item, Text, ARRAYSIZE(Text));
        if (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ENGLISH)
            ok(!wcscmp(Text, L"Simple Web Browser"), "The icon is named \"%ls\"\n", Text);
        else
            skip("The icon name is checked in English only\n");
        CoTaskMemFree(Item);
    }


    IShellFolder_Release(Desktop);
    if (SUCCEEDED(Initialized))
        CoUninitialize();
}
