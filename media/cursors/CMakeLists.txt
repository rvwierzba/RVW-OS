
file(GLOB CURSOR_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} rvw_*.cur rvw_*.ani)
foreach(CURSOR_FILE ${CURSOR_FILES})
    add_cd_file(FILE ${CMAKE_CURRENT_SOURCE_DIR}/${CURSOR_FILE} DESTINATION reactos/cursors FOR all)
endforeach()
