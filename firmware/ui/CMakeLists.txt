if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    include(Sources.cmake)
    include(MusicFonts.cmake)
endif()
idf_component_register(SRCS ${ui_sources} INCLUDE_DIRS include REQUIRES app)
if(IDF_TARGET STREQUAL "esp32p4" AND CONFIG_SPIRAM_USE_MALLOC AND CONFIG_LV_USE_CLIB_MALLOC)
    target_sources(${COMPONENT_LIB} PRIVATE src/ui_memory.c)
    target_link_options(${COMPONENT_LIB} INTERFACE
        "-Wl,--wrap=lv_malloc_core,-u,__wrap_lv_malloc_core"
        "-Wl,--wrap=lv_realloc_core,-u,__wrap_lv_realloc_core")
endif()
