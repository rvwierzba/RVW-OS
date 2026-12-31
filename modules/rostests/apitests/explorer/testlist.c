#define STANDALONE
#include <apitest.h>

extern void func_AutostartUser(void);
extern void func_ExplorerPin(void);
extern void func_DisplayChangeInDisplayChange(void);
extern void func_MinimizeTarget(void);
extern void func_OpenFolderCalls(void);
extern void func_LaunchMonitor(void);
extern void func_QuickLinks(void);
extern void func_RoundShapes(void);
extern void func_RunOnceCommand(void);
extern void func_RunOnceEntries(void);
extern void func_RunOnceLogon(void);
extern void func_RunOnceSetup(void);
extern void func_SecondaryClockPanel(void);
extern void func_SecondaryTaskbarStays(void);
extern void func_SecondaryTaskbars(void);
extern void func_ShowDesktopHotkey(void);
extern void func_StartButton(void);
extern void func_StartLogo(void);
extern void func_StartOnSecondaryTaskbar(void);
extern void func_StartSearchCommand(void);
extern void func_StartSearchField(void);
extern void func_StartSearchPrefix(void);
extern void func_DockRunningDots(void);
extern void func_TaskPreview(void);
extern void func_TaskIconScale(void);
extern void func_TaskIconWait(void);
extern void func_TaskbarAutoHide(void);
extern void func_TaskbarGrouping(void);
extern void func_TaskbarPlaces(void);
extern void func_SecondaryTaskbarFollows(void);
extern void func_TrayChevronRestart(void);
extern void func_TrayNotifyRegistry(void);
extern void func_TrayContextMenu(void);
extern void func_TrayPanelFullScreen(void);
extern void func_TraySizing(void);
extern void func_VolumeOsd(void);
extern void func_ZoomedWorkArea(void);

const struct test winetest_testlist[] =
{
    { "ExplorerPin", func_ExplorerPin },
    { "DisplayChangeInDisplayChange", func_DisplayChangeInDisplayChange },
    { "MinimizeTarget", func_MinimizeTarget },
    { "OpenFolderCalls", func_OpenFolderCalls },
    { "LaunchMonitor", func_LaunchMonitor },
    { "QuickLinks", func_QuickLinks },
    { "RoundShapes", func_RoundShapes },
    { "RunOnceCommand", func_RunOnceCommand },
    { "RunOnceEntries", func_RunOnceEntries },
    { "RunOnceLogon", func_RunOnceLogon },
    { "RunOnceSetup", func_RunOnceSetup },
    { "SecondaryClockPanel", func_SecondaryClockPanel },
    { "SecondaryTaskbarStays", func_SecondaryTaskbarStays },
    { "SecondaryTaskbars", func_SecondaryTaskbars },
    { "ShowDesktopHotkey", func_ShowDesktopHotkey },
    { "StartButton", func_StartButton },
    { "StartLogo", func_StartLogo },
    { "StartOnSecondaryTaskbar", func_StartOnSecondaryTaskbar },
    { "StartSearchCommand", func_StartSearchCommand },
    { "StartSearchField", func_StartSearchField },
    { "StartSearchPrefix", func_StartSearchPrefix },
    { "DockRunningDots", func_DockRunningDots },
    { "TaskPreview", func_TaskPreview },
    { "TaskIconScale", func_TaskIconScale },
    { "TaskIconWait", func_TaskIconWait },
    { "TaskbarAutoHide", func_TaskbarAutoHide },
    { "TaskbarGrouping", func_TaskbarGrouping },
    { "TaskbarPlaces", func_TaskbarPlaces },
    { "SecondaryTaskbarFollows", func_SecondaryTaskbarFollows },
    { "TrayChevronRestart", func_TrayChevronRestart },
    { "TrayNotifyRegistry", func_TrayNotifyRegistry },
    { "TrayContextMenu", func_TrayContextMenu },
    { "TrayPanelFullScreen", func_TrayPanelFullScreen },
    { "TraySizing", func_TraySizing },
    { "VolumeOsd", func_VolumeOsd },
    { "ZoomedWorkArea", func_ZoomedWorkArea },
    { "AutostartUser", func_AutostartUser },
    { 0, 0 }
};
