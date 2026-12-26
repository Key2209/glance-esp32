set(sources disabled.c)
set(requirements)

if(IDF_TARGET STREQUAL "esp32p4")
    set(requirements esp_driver_jpeg esp_timer esp_hw_support
                     esp_driver_usb_serial_jtag usb espressif__tinyusb)
endif()

if(CONFIG_GLANCE_USB_SCREEN AND (CONFIG_GLANCE_SCREEN_SERIAL OR CONFIG_GLANCE_SCREEN_VENDOR))
    set(sources screen.c packet.c)
    if(CONFIG_GLANCE_SCREEN_VENDOR)
        list(APPEND sources vendor.c)
    endif()
endif()

idf_component_register(SRCS ${sources} INCLUDE_DIRS include PRIV_REQUIRES ${requirements})
if(TARGET __idf_espressif__tinyusb)
    idf_component_get_property(tusb_lib espressif__tinyusb COMPONENT_LIB)
    target_include_directories(${tusb_lib} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/tusb")
endif()
