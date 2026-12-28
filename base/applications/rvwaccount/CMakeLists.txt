# GOOGLE_CLIENT_FILE is the JSON file of the desktop client in the Google Cloud project of RVW OS. Without it the system has
# no Google sign-in, and the screens that offer it do not show.
set(GOOGLE_CLIENT_FILE "" CACHE FILEPATH "JSON file of the Google OAuth client")
if(NOT GOOGLE_CLIENT_FILE)
    return()
endif()

file(READ "${GOOGLE_CLIENT_FILE}" _client)
string(JSON GOOGLE_CLIENT_ID GET "${_client}" installed client_id)
string(JSON GOOGLE_CLIENT_SECRET GET "${_client}" installed client_secret)
string(JSON GOOGLE_AUTH_URL GET "${_client}" installed auth_uri)
string(JSON GOOGLE_TOKEN_URL GET "${_client}" installed token_uri)
configure_file(client.h.in client.h @ONLY)

add_executable(rvwaccount google.cpp main.cpp picture.cpp rvwaccount.rc)
target_include_directories(rvwaccount PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
set_property(TARGET rvwaccount PROPERTY CXX_STANDARD 17)
set_property(TARGET rvwaccount PROPERTY CXX_STANDARD_REQUIRED ON)
set_module_type(rvwaccount win32gui UNICODE)
target_link_libraries(rvwaccount cppstl cpprt uuid)
add_importlibs(rvwaccount advapi32 user32 shell32 shlwapi ole32 comctl32 gdiplus wininet ws2_32 bcrypt netapi32 msvcrt kernel32)
add_cd_file(TARGET rvwaccount DESTINATION reactos/system32 FOR all)
