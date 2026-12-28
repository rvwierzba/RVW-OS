
add_executable(wsl wsl.c wsl.rc)
set_module_type(wsl win32cui UNICODE)
target_link_libraries(wsl lxlaunch uuid)
add_importlibs(wsl shell32 advapi32 iphlpapi msvcrt kernel32 ntdll)
add_cd_file(TARGET wsl DESTINATION reactos/system32 FOR all)
add_cd_file(FILE ${CMAKE_CURRENT_SOURCE_DIR}/docker.sh DESTINATION reactos/LinuxTools FOR all)
