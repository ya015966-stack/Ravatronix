#include "sdkconfig.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_psram.h"
#include "esp_heap_caps.h"
#include "nvs_flash.h"
#include "device_identity.h"
#include "usb_provisioning.h"
#include <math.h>

#if CONFIG_RAVA_ENABLE_CAMERA && CONFIG_RAVA_CAMERA_PINMAP_CONFIRMED
#include "camera_service.h"
#endif
#if CONFIG_RAVA_ENABLE_CAMERA_STREAM
#include "camera_stream_service.h"
#endif

#if CONFIG_RAVA_ENABLE_AUDIO && CONFIG_RAVA_AUDIO_WIRING_CONFIRMED && CONFIG_RAVA_MIC_FORMAT_CONFIRMED
#include "audio_service.h"
#endif

#if CONFIG_RAVA_ENABLE_CELLULAR && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
#include "network_service.h"
#endif

#if CONFIG_RAVA_ENABLE_NETWORK_PROBE
#include "network_probe.h"
#endif

#if CONFIG_RAVA_ENABLE_SUPABASE_TELEMETRY
#include "telemetry_service.h"
#endif

#if CONFIG_RAVA_ENABLE_MODEM_AT_DIAGNOSTIC && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
#include "modem_at_diagnostic.h"
#endif

static const char *TAG = "ravatronix";

#if CONFIG_RAVA_ENABLE_CAMERA && CONFIG_RAVA_CAMERA_PINMAP_CONFIRMED
static bool s_camera_ready;

static void camera_monitor_task(void *arg)
{
    (void)arg;
#if CONFIG_RAVA_CAMERA_STRESS_TEST
    const uint32_t attempts = CONFIG_RAVA_CAMERA_STRESS_COUNT;
    uint32_t succeeded = 0;
    uint32_t failed = 0;
    size_t min_heap = (size_t)-1;
    size_t min_psram = (size_t)-1;

    ESP_LOGI("rava_camera",
             "bounded camera stability test started: attempts=%u interval_ms=%u",
             (unsigned)attempts, (unsigned)CONFIG_RAVA_CAMERA_STRESS_INTERVAL_MS);

    for (uint32_t attempt = 1; attempt <= attempts; ++attempt) {
        camera_frame_t frame = {0};
        esp_err_t err = camera_service_capture_jpeg(&frame);

        if (err == ESP_OK) {
            ++succeeded;
            ESP_LOGI("rava_camera", "capture %u/%u PASS %ux%u %u bytes",
                     (unsigned)attempt, (unsigned)attempts,
                     frame.width, frame.height, (unsigned)frame.length);
            camera_service_release(&frame);
        } else {
            ++failed;
            ESP_LOGW("rava_camera", "capture %u/%u FAIL: %s",
                     (unsigned)attempt, (unsigned)attempts, esp_err_to_name(err));
        }

        const size_t heap_free = esp_get_free_heap_size();
        const size_t psram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
        if (heap_free < min_heap) min_heap = heap_free;
        if (psram_free < min_psram) min_psram = psram_free;

        ESP_LOGI("rava_camera",
                 "capture %u/%u memory heap_free=%u psram_free=%u",
                 (unsigned)attempt, (unsigned)attempts,
                 (unsigned)heap_free, (unsigned)psram_free);

        if (attempt < attempts) {
            vTaskDelay(pdMS_TO_TICKS(CONFIG_RAVA_CAMERA_STRESS_INTERVAL_MS));
        }
    }

    ESP_LOGI("rava_camera",
             "camera stability test complete: attempts=%u passed=%u failed=%u min_heap=%u min_psram=%u",
             (unsigned)attempts, (unsigned)succeeded, (unsigned)failed,
             (unsigned)min_heap, (unsigned)min_psram);
#else
    camera_frame_t frame = {0};
    esp_err_t err = camera_service_capture_jpeg(&frame);
    if (err == ESP_OK) {
        ESP_LOGI("rava_camera", "initial JPEG snapshot %ux%u, %u bytes",
                 frame.width, frame.height, (unsigned)frame.length);
        camera_service_release(&frame);
    } else {
        ESP_LOGW("rava_camera", "initial capture: %s", esp_err_to_name(err));
    }
#endif
    vTaskDelete(NULL);
}
#endif

#if CONFIG_RAVA_ENABLE_AUDIO && CONFIG_RAVA_AUDIO_WIRING_CONFIRMED && CONFIG_RAVA_MIC_FORMAT_CONFIRMED
static void audio_monitor_task(void *arg)
{
    (void)arg;
    int32_t samples[256];
    while (1) {
        size_t count = 0;
        esp_err_t err = audio_service_read_pcm(samples, 256, &count, 500);
        if (err == ESP_OK && count > 0) {
            int64_t sum = 0;
            for (size_t i = 0; i < count; ++i) {
                int32_t sample = samples[i] >> 14;
                sum += (int64_t)sample * sample;
            }
            ESP_LOGI("rava_audio", "mic rms=%lld samples=%u",
                     (long long)sqrt((double)sum / count), (unsigned)count);
        } else if (err != ESP_ERR_TIMEOUT) {
            ESP_LOGW("rava_audio", "mic read: %s", esp_err_to_name(err));
        }
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}
#endif

void app_main(void)
{
    ESP_LOGI(TAG, "Ravatronix ESP32-S3-N16R8 safe boot");
    ESP_LOGI(TAG, "Free heap: %u bytes", (unsigned)esp_get_free_heap_size());
    ESP_LOGI(TAG, "PSRAM detected: %u bytes", (unsigned)esp_psram_get_size());

    bool identity_ready = false;
    esp_err_t nvs_err = nvs_flash_init();
    if (nvs_err == ESP_OK) {
        esp_err_t identity_err = device_identity_init();
        if (identity_err == ESP_OK) {
            identity_ready = true;
            esp_err_t usb_err = usb_provisioning_start();
            if (usb_err != ESP_OK) {
                ESP_LOGE(TAG, "USB provisioning startup failed: %s",
                         esp_err_to_name(usb_err));
            }
        } else {
            ESP_LOGE(TAG, "Device identity unavailable: %s",
                     esp_err_to_name(identity_err));
        }
    } else {
        ESP_LOGE(TAG, "NVS unavailable; USB provisioning is disabled: %s",
                 esp_err_to_name(nvs_err));
    }

#if CONFIG_RAVA_ENABLE_CAMERA && CONFIG_RAVA_CAMERA_PINMAP_CONFIRMED
    esp_err_t cam_err = camera_service_init();
    if (cam_err == ESP_OK) {
        s_camera_ready = true;
        if (xTaskCreate(camera_monitor_task, "camera_monitor", 4096, NULL, 4, NULL) != pdPASS) {
            ESP_LOGE(TAG, "camera monitor task creation failed");
        }
    } else {
        ESP_LOGE(TAG, "camera service unavailable: %s", esp_err_to_name(cam_err));
    }
#elif CONFIG_RAVA_ENABLE_CAMERA
    ESP_LOGW(TAG, "camera requested but GPIO map confirmation gate is closed");
#else
    ESP_LOGI(TAG, "camera service disabled by default configuration");
#endif

#if CONFIG_RAVA_ENABLE_AUDIO && CONFIG_RAVA_AUDIO_WIRING_CONFIRMED && CONFIG_RAVA_MIC_FORMAT_CONFIRMED
    esp_err_t audio_err = audio_service_init();
    if (audio_err == ESP_OK) {
        if (xTaskCreate(audio_monitor_task, "audio_monitor", 4096, NULL, 5, NULL) != pdPASS) {
            ESP_LOGE(TAG, "audio monitor task creation failed");
        }
    } else {
        ESP_LOGE(TAG, "audio service unavailable: %s", esp_err_to_name(audio_err));
    }
#elif CONFIG_RAVA_ENABLE_AUDIO
    ESP_LOGW(TAG, "audio requested but wiring or microphone-format confirmation gate is closed");
#else
    ESP_LOGI(TAG, "audio service disabled by default configuration");
#endif

#if CONFIG_RAVA_ENABLE_MODEM_AT_DIAGNOSTIC && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    esp_err_t at_err = modem_at_diagnostic_run();
    if (at_err != ESP_OK) {
        ESP_LOGE(TAG, "A7670E AT preflight failed: %s", esp_err_to_name(at_err));
    }
#elif CONFIG_RAVA_ENABLE_MODEM_AT_DIAGNOSTIC
    ESP_LOGW(TAG, "A7670E AT preflight requested but electrical safety gate is closed");
#else
    ESP_LOGI(TAG, "A7670E AT diagnostic disabled by default configuration");
#endif

#if CONFIG_RAVA_ENABLE_CELLULAR && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    esp_err_t net_err = network_service_start();
    if (net_err != ESP_OK) {
        ESP_LOGE(TAG, "cellular network startup failed: %s", esp_err_to_name(net_err));
    }
#if CONFIG_RAVA_ENABLE_CAMERA_STREAM
    if (net_err == ESP_OK && identity_ready && s_camera_ready) {
        esp_err_t stream_err = camera_stream_service_start();
        if (stream_err != ESP_OK) {
            ESP_LOGE(TAG, "camera stream service startup failed: %s",
                     esp_err_to_name(stream_err));
        }
    }
#endif
#if CONFIG_RAVA_ENABLE_NETWORK_PROBE
    if (net_err == ESP_OK) {
        esp_err_t probe_err = network_probe_start();
        if (probe_err != ESP_OK) {
            ESP_LOGE(TAG, "network probe startup failed: %s", esp_err_to_name(probe_err));
        }
    }
#endif
#if CONFIG_RAVA_ENABLE_SUPABASE_TELEMETRY
    if (net_err == ESP_OK && identity_ready) {
        esp_err_t telemetry_err = telemetry_service_start();
        if (telemetry_err != ESP_OK) {
            ESP_LOGE(TAG, "Supabase telemetry startup failed: %s",
                     esp_err_to_name(telemetry_err));
        }
    }
#endif
#elif CONFIG_RAVA_ENABLE_CELLULAR
    ESP_LOGW(TAG, "cellular requested but carrier power/UART electrical gate is closed");
#else
    ESP_LOGI(TAG, "A7670E PPP cellular service disabled by default configuration");
#endif

    while (1) {
        ESP_LOGI(TAG, "heartbeat heap=%u psram_free=%u",
                 (unsigned)esp_get_free_heap_size(),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
