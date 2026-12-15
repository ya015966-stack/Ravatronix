idf_component_register(SRCS "camera_stream_service.c"
                       INCLUDE_DIRS "include"
                       REQUIRES camera_service device_identity network_service esp_websocket_client mbedtls)