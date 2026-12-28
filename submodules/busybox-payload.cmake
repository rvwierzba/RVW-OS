# PROJECT:     RVW OS Terminal
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Put BusyBox in the images: the commands of Linux as one native program
# COPYRIGHT:   Copyright 2026 RVW OS

# Git for Windows builds and publishes BusyBox (https://github.com/git-for-windows/busybox-w32) inside its smallest package
set(BUSYBOX_GIT 2.52.0.2)
set(BUSYBOX_TAG v2.52.0.windows.2)
set(BUSYBOX_SHA256 d666f540114e8e9ade81a741e37f524241e97116c4e8e709176eb87d4a669dc1)

include("${CMAKE_CURRENT_LIST_DIR}/payload-download.cmake")

set(_busybox_dir "${CMAKE_CURRENT_BINARY_DIR}/busybox-payload")
set(_busybox_name "MinGit-${BUSYBOX_GIT}-busybox-64-bit.zip")
set(_busybox_root "${_busybox_dir}/${BUSYBOX_GIT}")
file(MAKE_DIRECTORY "${_busybox_root}")
libernt_download_payload(git-for-windows/git "${BUSYBOX_TAG}" "${_busybox_name}" "${_busybox_dir}/${_busybox_name}"
                         "${BUSYBOX_SHA256}" _busybox_error)
if(NOT _busybox_error STREQUAL "")
    message(FATAL_ERROR "BusyBox: ${_busybox_error}")
endif()

if(NOT EXISTS "${_busybox_root}/mingw64/bin/busybox.exe")
    file(ARCHIVE_EXTRACT INPUT "${_busybox_dir}/${_busybox_name}" DESTINATION "${_busybox_root}"
         PATTERNS mingw64/bin/busybox.exe)
endif()

find_program(BUSYBOX_PYTHON NAMES python3 python REQUIRED NO_CMAKE_FIND_ROOT_PATH)
add_custom_command(OUTPUT "${_busybox_dir}/busybox.exe"
    COMMAND ${BUSYBOX_PYTHON} "${CMAKE_CURRENT_LIST_DIR}/busybox-utf8.py"
            "${_busybox_root}/mingw64/bin/busybox.exe" "${_busybox_dir}/busybox.exe"
    DEPENDS "${CMAKE_CURRENT_LIST_DIR}/busybox-utf8.py" "${_busybox_root}/mingw64/bin/busybox.exe"
    VERBATIM)
add_custom_target(busybox_utf8 DEPENDS "${_busybox_dir}/busybox.exe")
add_cd_file(TARGET busybox_utf8 FILE "${_busybox_dir}/busybox.exe" DESTINATION reactos/LinuxTools FOR all)
