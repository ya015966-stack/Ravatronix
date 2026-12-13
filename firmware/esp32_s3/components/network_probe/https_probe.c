#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "network_probe_internal.h"
#include "network_probe_policy.h"

static const char *TAG = "rava_https_probe";

esp_err_t network_probe_https_get(const char *url, uint32_t *elapsed_ms,
                                  int *http_status)
{
    if (elapsed_ms == NULL || http_status == NULL ||
        !network_probe_policy_https_url_is_valid(url)) {
        return ESP_ERR_INVALID_ARG;
    }

    *elapsed_ms = 0;
    *http_status = 0;

    const esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_GET,
        .timeout_ms = 15000,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .buffer_size = 512,
        .buffer_size_tx = 512,
        .keep_alive_enable = false
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        return ESP_ERR_NO_MEM;
    }

    const int64_t started_us = esp_timer_get_time();
    esp_err_t err = esp_http_client_open(client, 0);
    if (err == ESP_OK) {
        /* Fetch response headers only; the probe intentionally does not download the body. */
        (void)esp_http_client_fetch_headers(client);
        *http_status = esp_http_client_get_status_code(client);
        if (!network_probe_policy_http_status_is_success(*http_status)) {
            ESP_LOGW(TAG, "HTTPS GET returned non-success HTTP status=%d", *http_status);
            err = ESP_FAIL;
        }
    } else {
        ESP_LOGW(TAG, "HTTPS connection failed: %s", esp_err_to_name(err));
    }

    (void)esp_http_client_close(client);
    esp_http_client_cleanup(client);

    const int64_t finished_us = esp_timer_get_time();
    *elapsed_ms = (uint32_t)((finished_us - started_us) / 1000LL);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "HTTPS GET succeeded status=%d elapsed_ms=%u",
                 *http_status, (unsigned)*elapsed_ms);
    }
    return err;
}
