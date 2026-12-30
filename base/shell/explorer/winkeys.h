#pragma once

VOID WinKeys_Start(VOID);
VOID WinKeys_Snip(VOID);
VOID WinKeys_Tasks(IN BOOL Back);
VOID WinKeys_Clipboard(VOID);
VOID WinKeys_OnlyThis(VOID);

VOID SnapAssist_Start(VOID);
VOID SnapAssist_Layouts(VOID);

VOID WinTools_Note(IN LPCWSTR Glyph, IN LPCWSTR Text);
VOID WinTools_KeepOnTop(VOID);
VOID WinTools_PickColor(VOID);
VOID WinTools_Emoji(VOID);
