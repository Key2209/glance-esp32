cmake_minimum_required(VERSION 3.16)
project(GlanceCompanion VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
endif()

add_library(glance_core STATIC
    core/Session.cpp
    core/Session.h
    core/Desktop.h
)
target_include_directories(glance_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_library(glance_mock STATIC
    adapters/mock/MockDesktop.cpp
    adapters/mock/MockDesktop.h
)
target_link_libraries(glance_mock PUBLIC glance_core)

option(GLANCE_BUILD_GUI "Build the Qt Quick desktop application" ON)
option(GLANCE_BUILD_TESTS "Build core behavior tests" ON)

if(GLANCE_BUILD_TESTS)
    enable_testing()
    add_executable(glance_core_tests tests/core_tests.cpp)
    target_link_libraries(glance_core_tests PRIVATE glance_mock)
    add_test(NAME glance_core_tests COMMAND glance_core_tests)
endif()

if(NOT GLANCE_BUILD_GUI)
    return()
endif()

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

if(QT_VERSION_MAJOR EQUAL 5 AND Qt5Core_VERSION VERSION_LESS 5.15)
    message(FATAL_ERROR "Glance Companion requires Qt 5.15 or Qt 6")
endif()

message(STATUS "Glance Companion: Qt ${Qt${QT_VERSION_MAJOR}Core_VERSION} (${QT_DIR})")
message(STATUS "Glance Companion compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")

add_executable(GlanceCompanion WIN32
    app/main.cpp
    app/AppController.cpp
    app/AppController.h
    adapters/Appearance.cpp
    adapters/Appearance.h
    adapters/mock/DemoOptions.h
    ui/ui.qrc
)
set_target_properties(GlanceCompanion PROPERTIES AUTOMOC ON AUTORCC ON)
target_link_libraries(GlanceCompanion PRIVATE
    glance_mock
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Qml
    Qt${QT_VERSION_MAJOR}::Quick
    Qt${QT_VERSION_MAJOR}::QuickControls2
)

if(WIN32)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Concurrent SerialPort Widgets Network)
    add_library(glance_windows STATIC
        app/UsbMonitor.h app/UsbMonitor.cpp app/MediaKey.h
        app/DesktopControls.h app/DesktopControls.cpp
        adapters/windows/DesktopAudio.h adapters/windows/DesktopAudio.cpp
        adapters/windows/DesktopSensors.h adapters/windows/DesktopSensors.cpp
        adapters/windows/DisplayBrightness.h adapters/windows/DisplayBrightness.cpp
        adapters/windows/Usage.h adapters/windows/Usage.cpp
        adapters/windows/QqMusic.h adapters/windows/QqMusic.cpp
        adapters/windows/Smtc.h adapters/windows/Smtc.cpp
        adapters/windows/MediaControl.h adapters/windows/MediaControl.cpp
        adapters/windows/SystemAudio.h adapters/windows/SystemAudio.cpp
        adapters/windows/PeripheralBattery.h adapters/windows/PeripheralBattery.cpp
        adapters/windows/RazerBattery.h adapters/windows/RazerBattery.cpp
        adapters/windows/KeyboardBattery.h adapters/windows/KeyboardBattery.cpp
        adapters/windows/MusicPulse.h adapters/windows/MusicPulse.cpp
        adapters/windows/InkMask.h adapters/windows/InkMask.cpp
        adapters/windows/Lyrics.h adapters/windows/Lyrics.cpp
        adapters/windows/QqLyrics.h adapters/windows/QqLyrics.cpp
        adapters/windows/LyricOutput.h adapters/windows/LyricOutput.cpp
        adapters/windows/MonitorFeed.h adapters/windows/MonitorFeed.cpp
    )
    set_target_properties(glance_windows PROPERTIES AUTOMOC ON)
    target_link_libraries(glance_windows
        PUBLIC glance_core Qt${QT_VERSION_MAJOR}::Gui
               Qt${QT_VERSION_MAJOR}::Concurrent Qt${QT_VERSION_MAJOR}::SerialPort Qt${QT_VERSION_MAJOR}::Network
        PRIVATE Qt${QT_VERSION_MAJOR}::Widgets ole32 oleaut32 user32 gdi32 uuid hid setupapi iphlpapi wbemuuid dxva2
    )
    target_link_libraries(GlanceCompanion PRIVATE glance_windows Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Network)

    set(dotnet "$ENV{SystemRoot}/Microsoft.NET")
    set(framework "${dotnet}/Framework64/v4.0.30319")
    set(winmd "$ENV{SystemRoot}/System32/WinMetadata")
    set(runtime "${dotnet}/assembly/GAC_MSIL/System.Runtime/v4.0_4.0.0.0__b03f5f7f11d50a3a/System.Runtime.dll")
    set(interop "${dotnet}/assembly/GAC_MSIL/System.Runtime.InteropServices.WindowsRuntime/v4.0_4.0.0.0__b03f5f7f11d50a3a/System.Runtime.InteropServices.WindowsRuntime.dll")
    if(EXISTS "${framework}/csc.exe" AND EXISTS "${winmd}/Windows.Media.winmd" AND EXISTS "${runtime}" AND EXISTS "${interop}")
        set(bridge "${CMAKE_CURRENT_BINARY_DIR}/GlanceSmtc.exe")
        add_custom_command(OUTPUT "${bridge}"
            COMMAND "${framework}/csc.exe" /nologo /target:exe /optimize+ "/out:${bridge}"
                    "/r:${framework}/System.Web.Extensions.dll" "/r:${framework}/System.Runtime.WindowsRuntime.dll"
                    "/r:${runtime}" "/r:${interop}" "/r:${winmd}/Windows.Foundation.winmd"
                    "/r:${winmd}/Windows.Media.winmd" "/r:${winmd}/Windows.Storage.winmd"
                    SmtcBridge.cs
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/adapters/windows"
            DEPENDS adapters/windows/SmtcBridge.cs VERBATIM)
        add_custom_target(glance_smtc DEPENDS "${bridge}")
        add_dependencies(glance_windows glance_smtc)
        if(CMAKE_CONFIGURATION_TYPES)
            add_custom_command(TARGET GlanceCompanion POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${bridge}" "$<TARGET_FILE_DIR:GlanceCompanion>")
        endif()
    else()
        message(WARNING "SMTC bridge prerequisites missing. QQ Music compatibility mode only.")
    endif()

    add_executable(GlanceUsbDebug WIN32
        app/usb_main.cpp
        adapters/Appearance.cpp adapters/Appearance.h
        ui/ui.qrc
    )
    set_target_properties(GlanceUsbDebug PROPERTIES AUTOMOC ON AUTORCC ON)
    target_link_libraries(GlanceUsbDebug PRIVATE
        glance_windows Qt${QT_VERSION_MAJOR}::Quick Qt${QT_VERSION_MAJOR}::QuickControls2)

    if(GLANCE_BUILD_TESTS)
        add_executable(glance_computer_page_tests tests/computer_page_tests.cpp
            adapters/Appearance.cpp adapters/Appearance.h ui/ui.qrc)
        set_target_properties(glance_computer_page_tests PROPERTIES AUTOMOC ON AUTORCC ON)
        target_link_libraries(glance_computer_page_tests PRIVATE glance_windows Qt${QT_VERSION_MAJOR}::Widgets
            Qt${QT_VERSION_MAJOR}::Quick Qt${QT_VERSION_MAJOR}::QuickControls2)
        add_test(NAME glance_computer_page_tests COMMAND glance_computer_page_tests)
        set_tests_properties(glance_computer_page_tests PROPERTIES TIMEOUT 20
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        add_executable(glance_window_restore_tests tests/window_restore_tests.cpp)
        target_include_directories(glance_window_restore_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
        target_link_libraries(glance_window_restore_tests PRIVATE Qt${QT_VERSION_MAJOR}::Widgets user32)
        add_test(NAME glance_window_restore_tests COMMAND glance_window_restore_tests)
        set_tests_properties(glance_window_restore_tests PROPERTIES TIMEOUT 12)
        add_executable(glance_lyrics_tests tests/lyrics_tests.cpp)
        target_link_libraries(glance_lyrics_tests PRIVATE glance_windows)
        add_test(NAME glance_lyrics_tests COMMAND glance_lyrics_tests)
        add_executable(glance_lyric_output_tests tests/lyric_output_tests.cpp)
        target_link_libraries(glance_lyric_output_tests PRIVATE glance_windows)
        add_test(NAME glance_lyric_output_tests COMMAND glance_lyric_output_tests)
        add_executable(glance_qq_lyrics_tests tests/qq_lyrics_tests.cpp)
        target_link_libraries(glance_qq_lyrics_tests PRIVATE glance_windows)
        add_test(NAME glance_qq_lyrics_tests COMMAND glance_qq_lyrics_tests)
        add_executable(glance_monitor_feed_tests tests/monitor_feed_tests.cpp)
        target_link_libraries(glance_monitor_feed_tests PRIVATE glance_windows)
        add_test(NAME glance_monitor_feed_tests COMMAND glance_monitor_feed_tests)
        set_tests_properties(glance_monitor_feed_tests PROPERTIES TIMEOUT 30)
        add_executable(glance_media_key_tests tests/media_key_tests.cpp)
        target_link_libraries(glance_media_key_tests PRIVATE glance_windows)
        add_test(NAME glance_media_key_tests COMMAND glance_media_key_tests)
        add_executable(glance_smtc_tests tests/smtc_tests.cpp)
        target_link_libraries(glance_smtc_tests PRIVATE glance_windows)
        add_test(NAME glance_smtc_tests COMMAND glance_smtc_tests)
        add_executable(glance_music_pulse_tests tests/music_pulse_tests.cpp)
        target_link_libraries(glance_music_pulse_tests PRIVATE glance_windows)
        add_test(NAME glance_music_pulse_tests COMMAND glance_music_pulse_tests)
        add_executable(glance_ink_mask_tests tests/ink_mask_tests.cpp)
        target_link_libraries(glance_ink_mask_tests PRIVATE glance_windows)
        add_test(NAME glance_ink_mask_tests COMMAND glance_ink_mask_tests)
        set_tests_properties(glance_ink_mask_tests PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
        foreach(feature desktop_audio desktop_sensors display_brightness desktop_controls)
            add_executable(glance_${feature}_tests tests/${feature}_tests.cpp)
            target_link_libraries(glance_${feature}_tests PRIVATE glance_windows)
            add_test(NAME glance_${feature}_tests COMMAND glance_${feature}_tests)
        endforeach()
        foreach(device peripheral razer keyboard)
            add_executable(glance_${device}_battery_tests tests/${device}_battery_tests.cpp)
            target_link_libraries(glance_${device}_battery_tests PRIVATE glance_windows)
            add_test(NAME glance_${device}_battery_tests COMMAND glance_${device}_battery_tests)
        endforeach()
    endif()
endif()
