
# Only the images whose redistribution rights are recorded in README.txt and LICENSE.txt go into the system
set(WALLPAPER_FILES
    "Fog Ridge.jpg"
    LICENSE.txt
    "Misty Forest.jpg"
    README.txt
    "RVW Dark.png"
    "RVW Dusk.png"
    "RVW Forest.png"
    "RVW Light.png")

foreach(f ${WALLPAPER_FILES})
    add_cd_file(FILE "${CMAKE_CURRENT_SOURCE_DIR}/${f}" DESTINATION reactos/Web/Wallpaper FOR all)
endforeach()
