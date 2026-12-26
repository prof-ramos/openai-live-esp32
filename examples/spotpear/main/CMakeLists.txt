idf_component_register(SRCS "main.cpp" "Audio.cpp" "View.cpp" "RemoteDiagnostics.cpp" "../../common/StandaloneWifi.cpp"
    "../../common/fonts/live_font_16.c" "../../common/fonts/live_font_22.c"
    INCLUDE_DIRS "." "../../common" "../../common/fonts"
    PRIV_INCLUDE_DIRS "$ENV{LIVE_VOICE_PRIVATE_DIR}"
    REQUIRES live_esp32 esp_wifi esp_event esp_netif nvs_flash esp_timer
        esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_spi esp_lcd esp_app_format esp_https_server app_update mbedtls)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
