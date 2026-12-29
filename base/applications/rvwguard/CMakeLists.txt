add_rc_deps(rvwguard.rc
    ${CMAKE_CURRENT_SOURCE_DIR}/tray/off.ico
    ${CMAKE_CURRENT_SOURCE_DIR}/tray/preparing.ico
    ${CMAKE_CURRENT_SOURCE_DIR}/tray/protected.ico)
add_executable(rvwguard engine.c guard.c panel.c signature.c tray.c rvwguard.rc)
set_module_type(rvwguard win32gui UNICODE)
target_link_libraries(rvwguard uuid)
add_delay_importlibs(rvwguard uxtheme)
add_importlibs(rvwguard msi advapi32 user32 gdi32 shell32 shlwapi ole32 comctl32 wininet crypt32 bcrypt msvcrt kernel32)
add_cd_file(TARGET rvwguard DESTINATION reactos/system32 FOR all)
