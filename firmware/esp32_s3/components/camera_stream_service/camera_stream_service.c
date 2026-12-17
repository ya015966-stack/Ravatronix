#include "sdkconfig.h"
#include "camera_stream_service.h"

#include <stdio.h>
#include <string.h>

#include "camera_service.h"
#include "device_identity.h"
#include "network_service.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_websocket_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

static const char *TAG = "rava_camera_stream";

#if CONFIG_RAVA_ENABLE_CAMERA_STREAM

#define STREAM_CONNECTED_BIT BIT0
#define STREAM_AUTH_SENT_BIT BIT1
#define STREAM_READY_BIT BIT2
#define STREAM_ACTIVE_BIT BIT3
#define STREAM_ALL_BITS (STREAM_CONNECTED_BIT | STREAM_AUTH_SENT_BIT | STREAM_READY_BIT | STREAM_ACTIVE_BIT)
#define STREAM_TASK_STACK 6144
#define STREAM_TASK_PRIORITY 4
#define STREAM_FRAME_MAX_BYTES 98304

static EventGroupHandle_t s_events;
static esp_websocket_client_handle_t s_client;
static bool s_started;

static bool is_valid_jpeg(const camera_frame_t *frame)
{
    return frame && frame->data && frame->length >= 4 &&
           frame->length <= STREAM_FRAME_MAX_BYTES &&
           frame->data[0] == 0xff && frame->data[1] == 0xd8 &&
           frame->data[frame->length - 2] == 0xff &&
           frame->data[frame->length - 1] == 0xd9;
}

static void websocket_event_handler(void *arg, esp_event_base_t base,
                                    int32_t event_id, void *event_data)
{
    (void)arg;
    (void)base;

    if (event_id == WEBSOCKET_EVENT_CONNECTED) {
        xEventGroupSetBits(s_events, STREAM_CONNECTED_BIT);
        ESP_LOGI(TAG, "secure camera relay connected");
        return;
    }

    if (event_id == WEBSOCKET_EVENT_DISCONNECTED ||
        event_id == WEBSOCKET_EVENT_CLOSED) {
        xEventGroupClearBits(s_events, STREAM_ALL_BITS);
        ESP_LOGW(TAG, "camera relay disconnected; client will reconnect");
        return;
    }

    if (event_id != WEBSOCKET_EVENT_DATA || !event_data) return;

    const esp_websocket_event_data_t *event = event_data;
    if (event->op_code != 0x1 || !event->data_ptr ||
        event->payload_offset != 0 || !event->fin ||
        event->data_len != event->payload_len || event->data_len <= 0 ||
        event->data_len >= 128) {
        return;
    }

    char message[128] = {0};
    memcpy(message, event->data_ptr, (size_t)event->data_len);

    if (strstr(message, "\"type\":\"ready\"")) {
        xEventGroupSetBits(s_events, STREAM_READY_BIT);
        ESP_LOGI(TAG, "camera relay authenticated");
    } else if (strstr(message, "\"type\":\"start\"")) {
        xEventGroupSetBits(s_events, STREAM_ACTIVE_BIT);
        ESP_LOGI(TAG, "remote viewer requested camera stream");
    } else if (strstr(message, "\"type\":\"stop\"")) {
        xEventGroupClearBits(s_events, STREAM_ACTIVE_BIT);
        ESP_LOGI(TAG, "remote viewer stopped camera stream");
    }
}

static esp_err_t ensure_client(void)
{
    if (s_client) return ESP_OK;
    if (CONFIG_RAVA_CAMERA_STREAM_URL[0] == '\0') return ESP_ERR_INVALID_ARG;

    const esp_websocket_client_config_t config = {
        .uri = CONFIG_RAVA_CAMERA_STREAM_URL,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .network_timeout_ms = 10000,
        .reconnect_timeout_ms = 5000,
        .ping_interval_sec = 20,
        .buffer_size = 4096,
        .keep_alive_enable = true,
    };

    s_client = esp_websocket_client_init(&config);
    if (!s_client) return ESP_ERR_NO_MEM;

    esp_err_t err = esp_websocket_register_events(
        s_client, WEBSOCKET_EVENT_ANY, websocket_event_handler, NULL);
    if (err != ESP_OK) {
        esp_websocket_client_destroy(s_client);
        s_client = NULL;
        return err;
    }

    err = esp_websocket_client_start(s_client);
    if (err != ESP_OK) {
        esp_websocket_client_destroy(s_client);
        s_client = NULL;
        return err;
    }
    return ESP_OK;
}

static esp_err_t authenticate_publisher(void)
{
    char uid[DEVICE_IDENTITY_UID_MAX] = {0};
    char key[DEVICE_IDENTITY_KEY_HEX_LENGTH + 1] = {0};
    bool active = false;
    esp_err_t err = device_identity_get(uid, sizeof(uid), key, sizeof(key), &active);
    if (err != ESP_OK || !active) {
        memset(key, 0, sizeof(key));
        return err == ESP_OK ? ESP_ERR_INVALID_STATE : err;
    }

    char payload[192];
    const int length = snprintf(payload, sizeof(payload),
                                "{\"type\":\"auth\",\"device_uid\":\"%s\",\"device_key\":\"%s\"}",
                                uid, key);
    memset(key, 0, sizeof(key));
    if (length <= 0 || (size_t)length >= sizeof(payload)) return ESP_ERR_INVALID_SIZE;

    const int sent = esp_websocket_client_send_text(
        s_client, payload, length, pdMS_TO_TICKS(3000));
    memset(payload, 0, sizeof(payload));
    return sent == length ? ESP_OK : ESP_FAIL;
}

static void camera_stream_task(void *arg)
{
    (void)arg;
    const TickType_t frame_delay = pdMS_TO_TICKS(1000 / CONFIG_RAVA_CAMERA_STREAM_FPS);

    while (true) {
        if (!network_service_is_ready()) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        esp_err_t err = ensure_client();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "camera relay client unavailable: %s", esp_err_to_name(err));
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        EventBits_t bits = xEventGroupGetBits(s_events);
        if ((bits & STREAM_CONNECTED_BIT) == 0) {
            vTaskDelay(pdMS_TO_TICKS(250));
            continue;
        }

        if ((bits & STREAM_AUTH_SENT_BIT) == 0) {
            err = authenticate_publisher();
            if (err == ESP_OK) {
                xEventGroupSetBits(s_events, STREAM_AUTH_SENT_BIT);
            } else {
                ESP_LOGW(TAG, "camera relay authentication message could not be sent");
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }
        }

        bits = xEventGroupGetBits(s_events);
        if ((bits & (STREAM_READY_BIT | STREAM_ACTIVE_BIT)) !=
            (STREAM_READY_BIT | STREAM_ACTIVE_BIT)) {
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        camera_frame_t frame = {0};
        err = camera_service_capture_jpeg(&frame);
        if (err == ESP_OK) {
            if (is_valid_jpeg(&frame)) {
                const int sent = esp_websocket_client_send_bin(
                    s_client, (const char *)frame.data, (int)frame.length,
                    pdMS_TO_TICKS(2500));
                if (sent != (int)frame.length) {
                    ESP_LOGW(TAG, "camera frame send incomplete; waiting for relay reconnect");
                }
            } else {
                ESP_LOGW(TAG, "camera returned an invalid or oversized JPEG frame");
            }
            camera_service_release(&frame);
        } else if (err != ESP_ERR_TIMEOUT) {
            ESP_LOGW(TAG, "camera capture failed: %s", esp_err_to_name(err));
        }

        vTaskDelay(frame_delay);
    }
}

esp_err_t camera_stream_service_start(void)
{
#if !CONFIG_RAVA_ENABLE_CAMERA_STREAM || !CONFIG_RAVA_ENABLE_CAMERA || \
    !CONFIG_RAVA_CAMERA_PINMAP_CONFIRMED || !CONFIG_RAVA_ENABLE_CELLULAR || \
    !CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    ESP_LOGW(TAG, "camera streaming is disabled by a safety/configuration gate");
    return ESP_ERR_INVALID_STATE;
#else
    if (s_started) return ESP_OK;
    if (CONFIG_RAVA_CAMERA_STREAM_URL[0] != 'w' ||
        strncmp(CONFIG_RAVA_CAMERA_STREAM_URL, "wss://", 6) != 0) {
        ESP_LOGE(TAG, "camera relay URL must use wss://");
        return ESP_ERR_INVALID_ARG;
    }

    s_events = xEventGroupCreate();
    if (!s_events) return ESP_ERR_NO_MEM;

    if (xTaskCreate(camera_stream_task, "camera_stream", STREAM_TASK_STACK,
                    NULL, STREAM_TASK_PRIORITY, NULL) != pdPASS) {
        vEventGroupDelete(s_events);
        s_events = NULL;
        return ESP_ERR_NO_MEM;
    }

    s_started = true;
    ESP_LOGI(TAG, "on-demand phone-only camera publisher started");
    return ESP_OK;
#endif
}

#else

esp_err_t camera_stream_service_start(void)
{
    ESP_LOGI(TAG, "camera streaming is disabled by default");
    return ESP_ERR_INVALID_STATE;
}

#endif
