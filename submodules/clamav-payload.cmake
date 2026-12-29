# PROJECT:     RVW OS antivirus engine
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Put the official ClamAV build of Cisco Talos in the images; rvwguard.exe drives it
# COPYRIGHT:   Copyright 2026 RVW OS

set(CLAMAV_VERSION 1.5.5)
set(CLAMAV_SHA256 58876d43d212bef67c104c8d1a1caf59834e03bc3571a7bb418a27d196726d79)
set(CLAMAV_PAYLOAD "" CACHE FILEPATH "Local ClamAV .msi used instead of downloading the release")

include("${CMAKE_CURRENT_LIST_DIR}/payload-download.cmake")

set(_clamav_dir "${CMAKE_CURRENT_BINARY_DIR}/clamav-payload")
set(_clamav_msi "${_clamav_dir}/clamav-${CLAMAV_VERSION}.win.x64.msi")
set(_clamav_root "${_clamav_dir}/${CLAMAV_VERSION}")
file(MAKE_DIRECTORY "${_clamav_dir}")

if(CLAMAV_PAYLOAD)
    set(_clamav_msi "${CLAMAV_PAYLOAD}")
else()
    libernt_download_payload(Cisco-Talos/clamav "clamav-${CLAMAV_VERSION}" "clamav-${CLAMAV_VERSION}.win.x64.msi"
        "${_clamav_msi}" "${CLAMAV_SHA256}" _clamav_error)
    if(NOT _clamav_error STREQUAL "")
        message(FATAL_ERROR "ClamAV: ${_clamav_error}")
    endif()
endif()
file(SHA256 "${_clamav_msi}" _clamav_hash)
if(NOT _clamav_hash STREQUAL CLAMAV_SHA256)
    message(FATAL_ERROR "ClamAV: ${_clamav_msi} does not have the expected SHA-256")
endif()

if(NOT EXISTS "${_clamav_root}/ClamAV/clamscan.exe")
    find_program(MSIEXTRACT msiextract REQUIRED)
    file(MAKE_DIRECTORY "${_clamav_root}")
    execute_process(COMMAND "${MSIEXTRACT}" -C "${_clamav_root}" "${_clamav_msi}" OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
endif()

foreach(_clamav_file
        clamscan.exe freshclam.exe json-c.dll libbz2.dll libclamav.dll libclammspack.dll libclamunrar.dll
        libclamunrar_iface.dll libcrypto-3-x64.dll libcurl.dll libfreshclam.dll libssl-3-x64.dll libxml2.dll
        msvcp140.dll msvcp140_1.dll msvcp140_2.dll nghttp2.dll pcre2-8.dll pthreadVC3.dll vcruntime140.dll
        vcruntime140_1.dll COPYING.txt)
    # An update is refused when a file of its list is not in the image
    if(NOT EXISTS "${_clamav_root}/ClamAV/${_clamav_file}")
        message(FATAL_ERROR "ClamAV: the package has no ${_clamav_file}")
    endif()
    add_cd_file(FILE "${_clamav_root}/ClamAV/${_clamav_file}" DESTINATION reactos/ClamAV FOR all)
endforeach()
add_cd_file(FILE "${_clamav_root}/ClamAV/certs/clamav.crt" DESTINATION reactos/ClamAV/certs FOR all)
file(GLOB _clamav_licenses "${_clamav_root}/ClamAV/COPYING/COPYING.*")
add_cd_file(FILE ${_clamav_licenses} DESTINATION reactos/ClamAV/COPYING FOR all)
add_cd_file(FILE "${CMAKE_SOURCE_DIR}/base/applications/rvwguard/freshclam.conf" DESTINATION reactos/ClamAV FOR all)
file(WRITE "${_clamav_root}/version.txt" "${CLAMAV_VERSION}\n")
add_cd_file(FILE "${_clamav_root}/version.txt" DESTINATION reactos/ClamAV FOR all)
