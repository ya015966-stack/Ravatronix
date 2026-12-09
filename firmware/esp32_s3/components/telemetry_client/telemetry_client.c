#include "telemetry_client.h"

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_crt_bundle.h"
#include "esp_http_client.h"

#define TELEMETRY_URL "https://doppyluegjztlvitrlyq.supabase.co/functions/v1/ingest-telemetry"
#define MAX_METRICS_JSON 15000
#define MAX_UID_LENGTH 128
#define MAX_KEY_LENGTH 256

esp_err_t telemetry_client_upload(const char *device_uid,
                                  const char *device_key,
                                  const char *metrics_json,
                                  int timeout_ms,
                                  int *http_status)
{
    if (!device_uid || !device_key || !metrics_json || !http_status ||
        timeout_ms <= 0) {
        return ESP_ERR_INVALID_ARG;
    }

    const size_t uid_len = strnlen(device_uid, MAX_UID_LENGTH + 1);
    const size_t key_len = strnlen(device_key, MAX_KEY_LENGTH + 1);
    const size_t metrics_len = strnlen(metrics_json, MAX_METRICS_JSON + 1);
    if (uid_len == 0 || uid_len > MAX_UID_LENGTH ||
        key_len == 0 || key_len > MAX_KEY_LENGTH ||
        metrics_len == 0 || metrics_len > MAX_METRICS_JSON ||
        metrics_json[0] != '{' || metrics_json[metrics_len - 1] != '}') {
        return ESP_ERR_INVALID_SIZE;
    }

    for (size_t i = 0; i < uid_len; ++i) {
        const char c = device_uid[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_')) {
            return ESP_ERR_INVALID_ARG;
        }
    }
    for (size_t i = 0; i < key_len; ++i) {
        const unsigned char c = (unsigned char)device_key[i];
        if (c < 0x21 || c > 0x7e) return ESP_ERR_INVALID_ARG;
    }

    *http_status = 0;
    const size_t body_len = metrics_len + sizeof("{\"source\":\"esp32\",\"metrics\":}") - 1;
    if (body_len > 16384 || body_len > INT_MAX) return ESP_ERR_INVALID_SIZE;

    char *body = malloc(body_len + 1);
    if (!body) return ESP_ERR_NO_MEM;
    const int written_body = snprintf(body, body_len + 1,
                                      "{\"source\":\"esp32\",\"metrics\":%s}",
                                      metrics_json);
    if (written_body < 0 || (size_t)written_body != body_len) {
        free(body);
        return ESP_FAIL;
    }

    esp_http_client_config_t cfg = {
        .url = TELEMETRY_URL,
        .method = HTTP_METHOD_POST,
        .timeout_ms = timeout_ms,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .buffer_size = 1024,
        .buffer_size_tx = 1024,
    };
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        free(body);
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = esp_http_client_set_header(client, "Content-Type", "application/json");
    if (err == ESP_OK) err = esp_http_client_set_header(client, "x-device-uid", device_uid);
    if (err == ESP_OK) err = esp_http_client_set_header(client, "x-device-key", device_key);
    if (err == ESP_OK) err = esp_http_client_open(client, (int)body_len);
    if (err == ESP_OK) {
        const int written = esp_http_client_write(client, body, (int)body_len);
        if (written != (int)body_len) err = ESP_FAIL;
    }
    bool connection_open = false;
    if (err == ESP_OK) {
        connection_open = true;
        const int64_t header_result = esp_http_client_fetch_headers(client);
        if (header_result < 0) {
            /* Includes ESP_FAIL and ESP_ERR_HTTP_EAGAIN timeout cases. */
            err = ESP_ERR_HTTP_FETCH_HEADER;
        } else {
            *http_status = esp_http_client_get_status_code(client);
            int discarded_len = 0;
            err = esp_http_client_flush_response(client, &discarded_len);
        }
    }

    if (connection_open) {
        const esp_err_t close_err = esp_http_client_close(client);
        if (err == ESP_OK && close_err != ESP_OK) err = close_err;
    }
    esp_http_client_cleanup(client);
    free(body);
    return err;
}
