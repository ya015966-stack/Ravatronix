#include "usb_provisioning.h"

#include <stdio.h>
#include <string.h>

#include "device_identity.h"
#include "sdkconfig.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "rava_usb";
static TaskHandle_t s_task;

static void respond(const char *message)
{
    printf("%s\n", message);
    fflush(stdout);
}

static void handle_hello(void)
{
    char uid[DEVICE_IDENTITY_UID_MAX] = {0};
    char key[DEVICE_IDENTITY_KEY_HEX_LENGTH + 1] = {0};
    bool active = false;
    esp_err_t err = device_identity_get(uid, sizeof(uid), key, sizeof(key), &active);
    const bool provisioned = err == ESP_OK;
    memset(key, 0, sizeof(key));

    if (!provisioned) {
        (void)device_identity_get_uid(uid, sizeof(uid));
    }

#ifdef CONFIG_APP_PROJECT_VER
    const char *version = CONFIG_APP_PROJECT_VER;
#else
    const char *version = "unknown";
#endif
    printf("RAVA_USB:HELLO|%s|%s|%u\n", uid, version, active ? 1U : 0U);
    fflush(stdout);
}

static void handle_line(char *line)
{
    size_t current_length = strlen(line);
    while (current_length > 0 &&
           (line[current_length - 1] == '\r' ||
            line[current_length - 1] == '\n')) {
        line[current_length - 1] = '\0';
        --current_length;
    }

    if (strcmp(line, "RAVA_USB:HELLO?") == 0 ||
        strcmp(line, "RAVA_USB:STATUS?") == 0) {
        handle_hello();
        return;
    }

    const char *set_prefix = "RAVA_USB:SET_KEY|";
    if (strncmp(line, set_prefix, strlen(set_prefix)) == 0) {
        char *payload = line + strlen(set_prefix);
        char *separator = strchr(payload, '|');
        if (!separator) {
            respond("RAVA_USB:ERROR|invalid_set_key_command");
            return;
        }
        *separator = '\0';
        const char *uid = payload;
        const char *key = separator + 1;
        if (strchr(key, '|')) {
            respond("RAVA_USB:ERROR|invalid_set_key_command");
            return;
        }
        esp_err_t err = device_identity_set_key(uid, key);
        respond(err == ESP_OK ? "RAVA_USB:KEY_STORED" :
                                "RAVA_USB:ERROR|key_store_failed");
        return;
    }

    const char *activate_prefix = "RAVA_USB:ACTIVATE|";
    if (strncmp(line, activate_prefix, strlen(activate_prefix)) == 0) {
        const char *uid = line + strlen(activate_prefix);
        esp_err_t err = device_identity_activate(uid);
        respond(err == ESP_OK ? "RAVA_USB:ACTIVATED" :
                                "RAVA_USB:ERROR|activation_failed");
        return;
    }

    const char *reset_prefix = "RAVA_USB:RESET|";
    if (strncmp(line, reset_prefix, strlen(reset_prefix)) == 0) {
        const char *uid = line + strlen(reset_prefix);
        esp_err_t err = device_identity_reset(uid);
        respond(err == ESP_OK ? "RAVA_USB:RESET_DONE" :
                                "RAVA_USB:ERROR|reset_failed");
        return;
    }

    respond("RAVA_USB:ERROR|unknown_command");
}

static void usb_provisioning_task(void *arg)
{
    (void)arg;
    char line[256];

    respond("RAVA_USB:READY");
    while (true) {
        if (fgets(line, sizeof(line), stdin) != NULL) {
            handle_line(line);
        } else {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

esp_err_t usb_provisioning_start(void)
{
    if (s_task) return ESP_OK;
    if (xTaskCreate(usb_provisioning_task, "rava_usb_provision", 4096,
                    NULL, 3, &s_task) != pdPASS) {
        s_task = NULL;
        ESP_LOGE(TAG, "USB provisioning task creation failed");
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "USB provisioning console ready; device keys are never logged");
    return ESP_OK;
}
