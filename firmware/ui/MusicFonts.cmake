find_program(GLANCE_FONT_PYTHON NAMES python3 HINTS /usr/bin NO_CMAKE_FIND_ROOT_PATH REQUIRED)
find_file(GLANCE_MUSIC_TTC NAMES NotoSansCJK-Regular.ttc
          HINTS /usr/share/fonts/opentype/noto NO_CMAKE_FIND_ROOT_PATH REQUIRED)
find_file(GLANCE_DISPLAY_TTC NAMES NotoSansCJK-Bold.ttc
          HINTS /usr/share/fonts/opentype/noto NO_CMAKE_FIND_ROOT_PATH REQUIRED)
set(font_script "${CMAKE_CURRENT_LIST_DIR}/../../tools/build_music_font.py")
set(music_font "${CMAKE_CURRENT_BINARY_DIR}/desk_music_font.c")
add_custom_command(OUTPUT "${music_font}"
    COMMAND "${GLANCE_FONT_PYTHON}" "${font_script}" "${GLANCE_MUSIC_TTC}" "${music_font}" --bold "${GLANCE_DISPLAY_TTC}"
    DEPENDS "${font_script}" "${GLANCE_MUSIC_TTC}" "${GLANCE_DISPLAY_TTC}"
    VERBATIM)
list(APPEND ui_sources "${music_font}")
