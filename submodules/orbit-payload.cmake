# PROJECT:     RVW OS file manager
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Put the Orbit file manager in the images, with the RVW OS layer of base/applications/orbit
# COPYRIGHT:   Copyright 2026 RVW OS

# The layer uses the insides of this version: test it before moving to another one
set(ORBIT_VERSION 1.0.11)
set(ORBIT_SHA256 63ff31d023c13daf522c692733e174f9d4864dba97a75c23781fe6275292ef63)

include("${CMAKE_CURRENT_LIST_DIR}/payload-download.cmake")

set(_orbit_source "${CMAKE_SOURCE_DIR}/base/applications/orbit")
set(_orbit_dir "${CMAKE_CURRENT_BINARY_DIR}/orbit-payload")
set(_orbit_name "Orbit-${ORBIT_VERSION}-win-x64.zip")
file(MAKE_DIRECTORY "${_orbit_dir}")
libernt_download_payload(danny19862025/orbit-file-manager "v${ORBIT_VERSION}" "${_orbit_name}" "${_orbit_dir}/${_orbit_name}"
                         "${ORBIT_SHA256}" _orbit_error)
if(NOT _orbit_error STREQUAL "")
    message(FATAL_ERROR "Orbit: ${_orbit_error}")
endif()

# RvwFiles.dll is in the repository because .NET is not one of the build tools
set(_orbit_text "")
foreach(_orbit_file hook.cs buttons.cs language.cs menu.cs editor.cs places.cs warm.cs weave.cs texts.txt)
    file(READ "${_orbit_source}/${_orbit_file}" _orbit_part)
    string(REPLACE "\r\n" "\n" _orbit_part "${_orbit_part}")
    string(SHA256 _orbit_part "${_orbit_part}")
    string(APPEND _orbit_text "${_orbit_part}\n")
endforeach()
string(SHA256 _orbit_hash "${_orbit_text}")
file(STRINGS "${_orbit_source}/RvwFiles.source" _orbit_built LIMIT_COUNT 1)
if(NOT _orbit_built STREQUAL _orbit_hash)
    message(FATAL_ERROR "RvwFiles.dll is older than its source, run base/applications/orbit/build.sh (${_orbit_hash})")
endif()

file(SHA256 "${_orbit_source}/RvwFiles.dll" _orbit_layer)
file(SHA256 "${_orbit_source}/Orbit.dll" _orbit_library)
file(SHA256 "${_orbit_source}/bundle.py" _orbit_script)
string(SHA256 _orbit_key "${ORBIT_SHA256}${_orbit_layer}${_orbit_library}${_orbit_script}")
string(SUBSTRING "${_orbit_key}" 0 16 _orbit_key)
set(_orbit_root "${_orbit_dir}/${ORBIT_VERSION}-${_orbit_key}")
if(NOT EXISTS "${_orbit_root}/Orbit.exe")
    find_program(ORBIT_PYTHON NAMES python3 python REQUIRED NO_CMAKE_FIND_ROOT_PATH)
    execute_process(COMMAND "${ORBIT_PYTHON}" "${_orbit_source}/bundle.py" "${_orbit_dir}/${_orbit_name}"
                            "${_orbit_source}/RvwFiles.dll" "${_orbit_root}" COMMAND_ERROR_IS_FATAL ANY)
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_orbit_source}/RvwFiles.dll" "${_orbit_source}/Orbit.dll" "${_orbit_source}/bundle.py")

file(GLOB_RECURSE _orbit_files RELATIVE "${_orbit_root}" "${_orbit_root}/*")
foreach(_orbit_file ${_orbit_files})
    get_filename_component(_orbit_folder "${_orbit_file}" DIRECTORY)
    if(_orbit_folder)
        set(_orbit_folder "/${_orbit_folder}")
    endif()
    add_cd_file(FILE "${_orbit_root}/${_orbit_file}" DESTINATION "reactos/Orbit${_orbit_folder}" FOR all)
endforeach()
