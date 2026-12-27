cmake_minimum_required(VERSION 3.20)
project(glance_sim LANGUAGES C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL2 CONFIG REQUIRED)

set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h" CACHE PATH "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
include(FetchContent)
FetchContent_Declare(lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG v9.5.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(lvgl)
target_link_libraries(lvgl PUBLIC SDL2::SDL2)

set(firmware "${CMAKE_CURRENT_LIST_DIR}/../firmware")
include("${firmware}/ui/Sources.cmake")
include("${firmware}/ui/MusicFonts.cmake")
add_executable(glance_sim sim_main.c demo_model.c usb_screen_stub.c ${firmware}/app/app.c ${ui_sources})
target_include_directories(glance_sim PRIVATE ${firmware}/ui/include ${firmware}/ui/src ${firmware}/app/include
                           ${firmware}/modules/radio/include ${firmware}/modules/usb_screen/include)
target_compile_options(glance_sim PRIVATE -Wall -Wextra)
target_link_libraries(glance_sim PRIVATE lvgl SDL2::SDL2)
enable_testing()
add_test(NAME music_touch COMMAND glance_sim --check-music)
add_test(NAME music_ink COMMAND glance_sim --check-ink)
add_test(NAME control_center COMMAND glance_sim --check-control-center)
add_test(NAME computer_cards COMMAND glance_sim --check-computer)
add_test(NAME weather_clock COMMAND glance_sim --check-clock)
set_tests_properties(music_touch music_ink control_center computer_cards weather_clock PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")
