/*
 * PROJECT:     RVW OS
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tell the windows of WhatsApp from the other windows of Firefox, which draws both
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

#include <winternl.h>

/* Below the local folder of the programs of the user. Firefox gets it in its command line */
#define WHATSAPP_PROFILE    L"RVW OS\\WhatsApp"
/* The picture that the site gives to browsers. The system does not carry it */
#define WHATSAPP_ICON       L"%LOCALAPPDATA%\\RVW OS\\WhatsApp\\whatsapp.ico"
#define WHATSAPP_PROGRAM    L"%SystemRoot%\\system32\\whatsapp.exe"

static inline BOOL
IsWhatsAppProcess(_In_ HANDLE Process)
{
    const PROCESSINFOCLASS CommandLineInformation = (PROCESSINFOCLASS)60;
    BYTE *Data;
    ULONG Size = 0;
    BOOL Result = FALSE;

    NtQueryInformationProcess(Process, CommandLineInformation, NULL, 0, &Size);
    if (!Size || Size > 0x20000 || !(Data = (BYTE *)LocalAlloc(LPTR, Size + sizeof(WCHAR))))
        return FALSE;
    if (NtQueryInformationProcess(Process, CommandLineInformation, Data, Size, &Size) >= 0)
    {
        const UNICODE_STRING *Line = (const UNICODE_STRING *)Data;

        Result = Line->Buffer && StrStrIW(Line->Buffer, WHATSAPP_PROFILE) != NULL;
    }
    LocalFree(Data);
    return Result;
}
