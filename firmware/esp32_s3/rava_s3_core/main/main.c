#include <inttypes.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static bool psram_probe(void)
{
    const size_t probe_size = 16 * 1024;
    uint8_t *probe = heap_caps_malloc(probe_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (probe == NULL) {
        printf("RAVA_S3_CORE_PSRAM_TEST=FAIL reason=allocation_failed\n");
        return false;
    }

    for (size_t i = 0; i < probe_size; ++i) {
        probe[i] = (uint8_t)((i * 37U) ^ 0xA5U);
    }

    bool valid = true;
    for (size_t i = 0; i < probe_size; ++i) {
        if (probe[i] != (uint8_t)((i * 37U) ^ 0xA5U)) {
            valid = false;
            break;
        }
    }

    heap_caps_free(probe);
    printf("RAVA_S3_CORE_PSRAM_TEST=%s tested_bytes=%u\n",
           valid ? "PASS" : "FAIL", (unsigned)probe_size);
    return valid;
}

void app_main(void)
{
    printf("\n========================================\n");
    printf("RAVA S3 CORE BASELINE\n");
    printf("ESP-IDF 5.3.2 | ESP32-S3 | 16MB flash | 8MB OPI PSRAM target\n");
    printf("Camera, modem, Wi-Fi and audio are intentionally disabled\n");
    printf("========================================\n");

    const size_t psram_total = esp_psram_get_size();
    const size_t psram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    printf("RAVA_S3_CORE_BOOT_OK chip=%s psram_total=%u psram_free=%u free_heap=%u\n",
           CONFIG_IDF_TARGET,
           (unsigned)psram_total,
           (unsigned)psram_free,
           (unsigned)esp_get_free_heap_size());

    const bool psram_ok = psram_total >= (8U * 1024U * 1024U) && psram_probe();
    printf("RAVA_S3_CORE_RESULT=%s\n", psram_ok ? "PASS" : "FAIL");

    while (1) {
        printf("RAVA_S3_CORE_HEARTBEAT uptime_ms=%" PRId64
               " free_heap=%u psram_free=%u\n",
               esp_timer_get_time() / 1000,
               (unsigned)esp_get_free_heap_size(),
               (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
