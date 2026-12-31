
add_rc_deps(notepad.rc ${CMAKE_CURRENT_SOURCE_DIR}/res/note.ico)
add_executable(notepad main.c notepad.rc)
set_module_type(notepad win32gui UNICODE)
add_importlibs(notepad user32 shell32 explorerframe shlwapi msvcrt kernel32)
add_cd_file(TARGET notepad DESTINATION reactos FOR all)
add_cd_file(TARGET notepad DESTINATION reactos/system32 FOR all)
