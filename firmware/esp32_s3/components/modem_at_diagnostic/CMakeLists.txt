idf_component_register(SRCS "modem_at_diagnostic.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver board_config esp_timer)
