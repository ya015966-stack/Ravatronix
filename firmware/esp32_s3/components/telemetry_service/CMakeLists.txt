idf_component_register(SRCS "telemetry_service.c"
                       INCLUDE_DIRS "include"
                       REQUIRES telemetry_client device_identity network_service esp_timer esp_system esp_psram freertos)