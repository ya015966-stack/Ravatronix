idf_component_register(SRCS "app_main.c"
                       INCLUDE_DIRS "."
                       REQUIRES board_config camera_service camera_stream_service audio_service network_service modem_at_diagnostic backend_client network_probe device_identity usb_provisioning telemetry_service telemetry_client nvs_flash esp_system esp_psram freertos)
