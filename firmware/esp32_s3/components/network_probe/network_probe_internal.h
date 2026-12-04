#pragma once

#include <stdint.h>
#include "esp_err.h"

esp_err_t network_probe_dns_resolve(const char *hostname, uint32_t *elapsed_ms);
esp_err_t network_probe_ntp_udp_sync(uint32_t *elapsed_ms);
esp_err_t network_probe_https_get(const char *url, uint32_t *elapsed_ms,
                                  int *http_status);
