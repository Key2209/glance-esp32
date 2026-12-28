set(sources radio.c)
if(CONFIG_GLANCE_WIFI)
    list(APPEND sources wifi_manager.c)
endif()
if(CONFIG_GLANCE_BLE)
    list(APPEND sources ble_manager.c)
endif()
idf_component_register(SRCS ${sources} INCLUDE_DIRS include
    PRIV_REQUIRES bt esp_wifi esp_event esp_netif esp_timer nvs_flash espressif__esp_hosted)
