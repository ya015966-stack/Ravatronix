#pragma once
#include <stdbool.h>
#include "esp_err.h"

typedef enum {
    NETWORK_SERVICE_STOPPED = 0,
    NETWORK_SERVICE_STARTING,
    NETWORK_SERVICE_CHECKING_SIM,
    NETWORK_SERVICE_WAITING_FOR_NETWORK,
    NETWORK_SERVICE_CONNECTING,
    NETWORK_SERVICE_ONLINE,
    NETWORK_SERVICE_FAILED
} network_service_state_t;

esp_err_t network_service_start(void);
bool network_service_is_ready(void);
network_service_state_t network_service_get_state(void);
