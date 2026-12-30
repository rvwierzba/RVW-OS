# PROJECT:     RVW OS WhatsApp window
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Build the program that opens WhatsApp Web in a window of its own
# COPYRIGHT:   Copyright 2026 RVW OS

add_rc_deps(whatsapp.rc
    ${CMAKE_CURRENT_SOURCE_DIR}/res/whatsapp.ico
    ${CMAKE_CURRENT_SOURCE_DIR}/res/user.js
    ${CMAKE_CURRENT_SOURCE_DIR}/res/userChrome.css)
add_executable(whatsapp main.c whatsapp.rc)
set_module_type(whatsapp win32gui UNICODE)
add_importlibs(whatsapp user32 shell32 shlwapi advapi32 wininet msvcrt kernel32 ntdll)
add_cd_file(TARGET whatsapp DESTINATION reactos/system32 FOR all)
