/*
 * PROJECT:     WinRVW
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Shared declarations: the 7-Zip runner, the dialogs and the window
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <commdlg.h>
#include <uxtheme.h>
#include <strsafe.h>

#include <algorithm>
#include <string>
#include <vector>

#include "resource.h"

struct ENTRY
{
    std::wstring Path;
    ULONGLONG Size = 0;
    ULONGLONG Packed = 0;
    FILETIME Time = {};
    DWORD Crc = 0;
    bool Folder = false;
    bool Encrypted = false;
};

struct ARCHIVE
{
    std::wstring Path;
    std::wstring Type;
    std::wstring Password;
    std::vector<ENTRY> Entries;
};

/* A job of 7z.exe; the thread that runs it fills the second half while the window reads it */
struct JOB
{
    std::wstring Arguments;
    std::wstring Password;
    UINT Title = 0;

    HANDLE Cancel = NULL;
    volatile LONG Percent = 0;
    bool WrongPassword = false;
    DWORD ExitCode = 0;
    std::wstring Errors;
    CRITICAL_SECTION Lock;
    std::wstring Current;
};

struct ADD_OPTIONS
{
    std::wstring Archive;
    std::wstring Password;
    std::vector<std::wstring> Files;
    INT Format = 0;
    INT Level = 2;
    std::wstring Volume;
    bool HideNames = false;
    bool Sfx = false;
    bool DeleteFiles = false;
};

struct EXTRACT_OPTIONS
{
    std::wstring Folder;
    INT Overwrite = 0;
    bool OpenFolder = false;
};

/* engine.cpp */
extern const std::vector<PCWSTR> ArchiveTypes;
bool IsArchive(const std::wstring &Path);
bool CanChange(const std::wstring &Path);
std::wstring Quote(const std::wstring &Text);
std::wstring TempFolder();
std::wstring WriteList(const std::vector<std::wstring> &Names);
bool RunJob(JOB &Job);
bool ReadArchive(ARCHIVE &Archive, bool &WrongPassword);
std::wstring AddArguments(const ADD_OPTIONS &Options);
std::wstring ExtractArguments(const ARCHIVE &Archive, const EXTRACT_OPTIONS &Options,
                              const std::vector<std::wstring> &Names);

/* dialogs.cpp */
std::wstring Text(UINT Id);
std::wstring Format(UINT Id, ...);
std::wstring SizeText(ULONGLONG Size);
void Say(HWND Owner, PCWSTR Icon, UINT Heading, const std::wstring &Message);
bool Confirm(HWND Owner, UINT Heading, const std::wstring &Message);
bool AskPassword(HWND Owner, const std::wstring &Archive, std::wstring &Password);
bool AskText(HWND Owner, UINT Title, UINT Label, std::wstring &Value);
bool AskAdd(HWND Owner, ADD_OPTIONS &Options);
bool AskExtract(HWND Owner, EXTRACT_OPTIONS &Options);
bool Perform(HWND Owner, JOB &Job);

bool OpenArchive(HWND Owner, ARCHIVE &Archive);
bool AddFiles(HWND Owner, const std::vector<std::wstring> &Files, std::wstring &Created);
bool ExtractArchive(HWND Owner, ARCHIVE &Archive, const EXTRACT_OPTIONS &Options, const std::vector<std::wstring> &Names);

/* window.cpp */
INT RunWindow(const std::wstring &Path, INT Show);
