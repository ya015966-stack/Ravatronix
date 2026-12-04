idf_component_register(SRCS
                           "network_probe.c"
                           "dns_probe.c"
                           "ntp_probe.c"
                           "https_probe.c"
                           "network_probe_policy.c"
                       INCLUDE_DIRS "include" "."
                       REQUIRES network_service esp_netif esp_http_client mbedtls esp_timer esp_system lwip freertos log)
