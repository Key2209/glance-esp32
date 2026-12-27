include("${CMAKE_CURRENT_LIST_DIR}/EmbedArt.cmake")
embed_art(ui_sources "${CMAKE_CURRENT_LIST_DIR}/assets")
foreach(source IN ITEMS desk_ui components lake home_view music_view music_lyrics ink_stage pc_view desktop_controls settings panels control_center wireless)
    list(APPEND ui_sources "${CMAKE_CURRENT_LIST_DIR}/src/${source}.c")
endforeach()
foreach(font IN ITEMS ui small title bold meter icons)
    list(APPEND ui_sources "${CMAKE_CURRENT_LIST_DIR}/assets/desk_${font}_font.c")
endforeach()

find_program(GLANCE_ART_PYTHON NAMES python3 HINTS /usr/bin NO_CMAKE_FIND_ROOT_PATH REQUIRED)
find_file(GLANCE_CLOCK_TTF NAMES DejaVuSans.ttf
          HINTS /usr/share/fonts/truetype/dejavu NO_CMAKE_FIND_ROOT_PATH REQUIRED)
set(art_tools "${CMAKE_CURRENT_LIST_DIR}/../../tools")
set(lake_map "${CMAKE_CURRENT_BINARY_DIR}/desk_lake.c")
set(clock_face "${CMAKE_CURRENT_BINARY_DIR}/desk_clock_font.c")
add_custom_command(OUTPUT "${lake_map}"
    COMMAND "${GLANCE_ART_PYTHON}" "${art_tools}/build_lake.py" "${lake_map}"
    DEPENDS "${art_tools}/build_lake.py" VERBATIM)
add_custom_command(OUTPUT "${clock_face}"
    COMMAND "${GLANCE_ART_PYTHON}" "${art_tools}/build_clock_font.py" "${GLANCE_CLOCK_TTF}" "${clock_face}"
    DEPENDS "${art_tools}/build_clock_font.py" "${GLANCE_CLOCK_TTF}" VERBATIM)
list(APPEND ui_sources "${lake_map}" "${clock_face}")
