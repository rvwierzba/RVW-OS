add_rc_deps(rvwguard.rc
    ${CMAKE_CURRENT_SOURCE_DIR}/tray/off.ico
    ${CMAKE_CURRENT_SOURCE_DIR}/tray/preparing.ico
    ${CMAKE_CURRENT_SOURCE_DIR}/tray/protected.ico)
add_executable(rvwguard engine.c guard.c messages.c open.c panel.cpp signature.c store.c tray.c rvwguard.rc)
set_property(TARGET rvwguard PROPERTY CXX_STANDARD 17)
set_property(TARGET rvwguard PROPERTY CXX_STANDARD_REQUIRED ON)
set_module_type(rvwguard win32gui UNICODE)
target_link_libraries(rvwguard shellframe cppstl cpprt uuid)
add_importlibs(rvwguard comdlg32 dwmapi gdiplus wintrust msi advapi32 user32 gdi32 shell32 shlwapi ole32 comctl32 wininet crypt32 bcrypt uxtheme msvcrt kernel32 ntdll)
add_cd_file(TARGET rvwguard DESTINATION reactos/system32 FOR all)
