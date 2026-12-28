idf_component_register(SRCS weather.c weather_data.c INCLUDE_DIRS include
    REQUIRES app PRIV_REQUIRES esp_http_client esp_timer mbedtls nvs_flash)
