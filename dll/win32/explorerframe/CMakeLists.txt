PROJECT(SHELL)

add_subdirectory(shellbars)

spec2def(explorerframe.dll explorerframe.spec ADD_IMPORTLIB)

list(APPEND SOURCE
    addressband.cpp
    addresseditbox.cpp
    dockingbarpropertybag.cpp
    browseui.cpp
    browseuiord.cpp
    CTaskbarList.cpp
    CTaskbarList.h
    desktopipc.cpp
    executefolder.cpp
    filemanager.cpp
    globalfoldersettings.cpp
    parsecmdline.cpp
    settings.cpp)

list(APPEND PCH_SKIP_SOURCE
    browseui_main.c
    compcatcachedaemon.c
    dllinstall.c)

set_source_files_properties(browseui_main.c PROPERTIES COMPILE_DEFINITIONS
    "DllMain=WineBrowseUI_DllMain;DllCanUnloadNow=WineBrowseUI_DllCanUnloadNow;DllGetClassObject=WineBrowseUI_DllGetClassObject;DllInstall=WineBrowseUI_DllInstall")
set_property(SOURCE
    browseui_main.c
    compcatcachedaemon.c
    APPEND PROPERTY COMPILE_DEFINITIONS __WINESRC__)

add_library(explorerframe MODULE
    ${SOURCE}
    ${PCH_SKIP_SOURCE}
    browseui.rc
    ${CMAKE_CURRENT_BINARY_DIR}/explorerframe.def)

set_module_type(explorerframe win32dll UNICODE)
add_idl_reg_scripts(explorerframe registry browseui_classes.idl)
target_link_libraries(explorerframe shellbars uuid wine wine_dll_register cpprt atl_classes)
add_importlibs(explorerframe uxtheme shdocvw shlwapi shell32 comctl32 gdiplus dwmapi propsys version gdi32 ole32 oleaut32 user32 advapi32 mpr msvcrt kernel32 ntdll)
add_pch(explorerframe precomp.h "${PCH_SKIP_SOURCE}")
add_cd_file(TARGET explorerframe DESTINATION reactos/system32 FOR all)

if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_compile_options(explorerframe PRIVATE -Wno-unused-but-set-variable)
endif()

if(NOT MSVC)
    # Binutils linker bug
    if(LTCG)
        target_link_options(explorerframe PRIVATE "-Wl,--allow-multiple-definition")
    endif()
endif()
