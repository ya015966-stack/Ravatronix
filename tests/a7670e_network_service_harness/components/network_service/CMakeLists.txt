idf_component_register(SRCS "network_service.c" "network_service_policy.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_modem esp_netif esp_event esp_timer board_config)
