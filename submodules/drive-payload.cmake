# PROJECT:     RVW OS account
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Put rclone and WinFsp in the images; rvwaccount.exe shows Google Drive as a disk with them
# COPYRIGHT:   Copyright 2026 RVW OS

set(RCLONE_VERSION 1.76.1)
set(RCLONE_SHA256 dd427474e0cdb8bf1461c742340c893f153ec7bede92e5c1c80659248ec1dfa8)
set(WINFSP_TAG 2.2)
set(WINFSP_VERSION 2.2.26323)
set(WINFSP_SHA256 36ce01f9eedbbe6842b7fb4bedc79d7d4f71983e8aceb6877b46a07b331c7e19)

include("${CMAKE_CURRENT_LIST_DIR}/payload-download.cmake")

set(_drive_dir "${CMAKE_CURRENT_BINARY_DIR}/drive-payload")
set(_rclone_name "rclone-v${RCLONE_VERSION}-windows-amd64")
set(_winfsp_msi "${_drive_dir}/winfsp-${WINFSP_VERSION}.msi")
file(MAKE_DIRECTORY "${_drive_dir}")
libernt_download_payload(rclone/rclone "v${RCLONE_VERSION}" "${_rclone_name}.zip" "${_drive_dir}/${_rclone_name}.zip" "${RCLONE_SHA256}" _drive_error)
if(_drive_error STREQUAL "")
    libernt_download_payload(winfsp/winfsp "v${WINFSP_TAG}" "winfsp-${WINFSP_VERSION}.msi" "${_winfsp_msi}" "${WINFSP_SHA256}" _drive_error)
endif()
if(NOT _drive_error STREQUAL "")
    message(FATAL_ERROR "Google Drive: ${_drive_error}")
endif()
if(NOT EXISTS "${_drive_dir}/${_rclone_name}/rclone.exe")
    file(ARCHIVE_EXTRACT INPUT "${_drive_dir}/${_rclone_name}.zip" DESTINATION "${_drive_dir}")
endif()

add_cd_file(FILE "${_drive_dir}/${_rclone_name}/rclone.exe" DESTINATION reactos/CloudDrive FOR all)
add_cd_file(FILE "${_winfsp_msi}" DESTINATION reactos/CloudDrive NAME_ON_CD winfsp.msi FOR all)
