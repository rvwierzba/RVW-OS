# PROJECT:     RVW OS Photos
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Build the picture viewer
# COPYRIGHT:   Copyright 2026 RVW OS

add_executable(rvwphotos main.cpp picture.cpp rvwphotos.rc)
set_property(TARGET rvwphotos PROPERTY CXX_STANDARD 17)
set_property(TARGET rvwphotos PROPERTY CXX_STANDARD_REQUIRED ON)
set_module_type(rvwphotos win32gui UNICODE)
target_link_libraries(rvwphotos shellframe cppstl cpprt uuid)
add_importlibs(rvwphotos user32 gdi32 gdiplus windowscodecs oleaut32 msimg32 shell32 shlwapi comdlg32 comctl32 dwmapi uxtheme advapi32 ole32 msvcrt kernel32 ntdll)
add_cd_file(TARGET rvwphotos DESTINATION reactos/system32 FOR all)
