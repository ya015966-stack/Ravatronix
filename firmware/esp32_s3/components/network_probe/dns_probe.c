#include <netdb.h>
#include <string.h>
#include <sys/socket.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "network_probe_internal.h"

static const char *TAG = "rava_dns_probe";

esp_err_t network_probe_dns_resolve(const char *hostname, uint32_t *elapsed_ms)
{
    if (hostname == NULL || hostname[0] == '\0' || elapsed_ms == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    *elapsed_ms = 0;
    struct addrinfo hints = {0};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *addresses = NULL;
    const int64_t started_us = esp_timer_get_time();
    const int result = getaddrinfo(hostname, NULL, &hints, &addresses);
    const int64_t finished_us = esp_timer_get_time();
    *elapsed_ms = (uint32_t)((finished_us - started_us) / 1000LL);

    if (result != 0 || addresses == NULL) {
        ESP_LOGW(TAG, "DNS resolution failed for %s: resolver_result=%d elapsed_ms=%u",
                 hostname, result, (unsigned)*elapsed_ms);
        if (addresses != NULL) {
            freeaddrinfo(addresses);
        }
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "DNS resolution succeeded for %s elapsed_ms=%u family=%d",
             hostname, (unsigned)*elapsed_ms, addresses->ai_family);
    freeaddrinfo(addresses);
    return ESP_OK;
}
