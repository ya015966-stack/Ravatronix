#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "network_service_policy.h"

esp_err_t network_service_start(void);
bool network_service_is_ready(void);
network_service_state_t network_service_get_state(void);

/* Snapshot of the active PPP interface. DNS fields are best-effort. */
typedef struct {
    char ipv4[16];
    char gateway[16];
    char netmask[16];
    char dns_main[16];
    char dns_backup[16];
    bool has_dns_main;
    bool has_dns_backup;
} network_service_link_info_t;

esp_err_t network_service_get_link_info(network_service_link_info_t *info);
