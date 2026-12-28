# PROJECT:     RVW OS archiver engine
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Put the official 7-Zip command line in the images; winrvw.exe drives it
# COPYRIGHT:   Copyright 2026 RVW OS

set(SEVENZIP_VERSION 25.01)
set(SEVENZIP_SHA256 e7eb0b7ed5efa4e087b7b17f191797f7af5b7f442d1290c66f3a21777005ef57)

include("${CMAKE_CURRENT_LIST_DIR}/payload-download.cmake")

set(_7zip_dir "${CMAKE_CURRENT_BINARY_DIR}/7zip-payload")
set(_7zip_root "${_7zip_dir}/${SEVENZIP_VERSION}")
string(REPLACE "." "" _7zip_name "7z${SEVENZIP_VERSION}-x64")
set(_7zip_msi "${_7zip_dir}/${_7zip_name}.msi")
file(MAKE_DIRECTORY "${_7zip_dir}")
libernt_download_payload(ip7z/7zip "${SEVENZIP_VERSION}" "${_7zip_name}.msi" "${_7zip_msi}" "${SEVENZIP_SHA256}" _7zip_error)
if(NOT _7zip_error STREQUAL "")
    message(FATAL_ERROR "7-Zip: ${_7zip_error}")
endif()

if(NOT EXISTS "${_7zip_root}/Files/7-Zip/7z.exe")
    find_program(MSIEXTRACT msiextract REQUIRED)
    file(MAKE_DIRECTORY "${_7zip_root}")
    execute_process(COMMAND "${MSIEXTRACT}" -C "${_7zip_root}" "${_7zip_msi}" OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
endif()

foreach(_7zip_file 7z.exe 7z.dll 7z.sfx License.txt)
    add_cd_file(FILE "${_7zip_root}/Files/7-Zip/${_7zip_file}" DESTINATION reactos/WinRVW FOR all)
endforeach()
