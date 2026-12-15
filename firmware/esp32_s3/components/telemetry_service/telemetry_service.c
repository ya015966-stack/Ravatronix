#include "telemetry_service.h"

#include <stdio.h>
#include <string.h>

#include "device_identity.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "network_service.h"
#include "telemetry_client.h"

static const char *TAG = "rava_supabase";
static TaskHandle_t s_task;

static void telemetry_task(void *arg)
{
    (void)arg;
    char uid[DEVICE_IDENTITY_UID_MAX] = {0};
    char key[DEVICE_IDENTITY_KEY_HEX_LENGTH + 1] = {0};
    char metrics[512];

    // Let the existing one-shot DNS/SNTP/HTTPS diagnostics finish before
    // the first telemetry request shares the PPP link.
    vTaskDelay(pdMS_TO_TICKS(30000));

    while (true) {
        bool active = false;
        esp_err_t identity_err = device_identity_get(
            uid, sizeof(uid), key, sizeof(key), &active);

        if (identity_err != ESP_OK || !active) {
            memset(key, 0, sizeof(key));
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        if (!network_service_is_ready()) {
            memset(key, 0, sizeof(key));
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        const uint64_t uptime_ms = (uint64_t)(esp_timer_get_time() / 1000);
        const size_t internal_heap = heap_caps_get_free_size(
            MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        const size_t free_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);

        const int written = snprintf(
            metrics, sizeof(metrics),
            "{\"schema_version\":1,"
            "\"system\":{\"uptime_ms\":%llu,\"free_heap_bytes\":%u,\"free_psram_bytes\":%u},"
            "\"cellular\":{\"ppp_connected\":true}}",
            (unsigned long long)uptime_ms,
            (unsigned)internal_heap,
            (unsigned)free_psram);

        if (written > 0 && (size_t)written < sizeof(metrics)) {
            int http_status = 0;
            esp_err_t err = telemetry_client_upload(
                uid, key, metrics, 15000, &http_status);
            if (err == ESP_OK && http_status == 202) {
                ESP_LOGI(TAG, "Supabase heartbeat accepted HTTP %d", http_status);
            } else if (err != ESP_OK) {
                ESP_LOGW(TAG, "Supabase heartbeat transport failed: %s",
                         esp_err_to_name(err));
            } else {
                ESP_LOGW(TAG, "Supabase heartbeat rejected HTTP %d", http_status);
            }
        } else {
            ESP_LOGE(TAG, "Could not encode telemetry metrics");
        }

        memset(key, 0, sizeof(key));
        memset(metrics, 0, sizeof(metrics));
        vTaskDelay(pdMS_TO_TICKS(60000));
    }
}

esp_err_t telemetry_service_start(void)
{
    if (s_task) return ESP_OK;
    if (xTaskCreate(telemetry_task, "rava_supabase_telemetry", 6144,
                    NULL, 3, &s_task) != pdPASS) {
        s_task = NULL;
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "Supabase telemetry service started; heartbeat interval=60s");
    return ESP_OK;
}
