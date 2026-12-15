#include "device_identity.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_mac.h"
#include "nvs.h"

static const char *TAG = "rava_identity";
static const char *NVS_NAMESPACE = "rava_device";
static char s_device_uid[DEVICE_IDENTITY_UID_MAX];

esp_err_t device_identity_init(void)
{
    uint8_t mac[6] = {0};
    esp_err_t err = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (err != ESP_OK) return err;

    const int written = snprintf(
        s_device_uid, sizeof(s_device_uid),
        "RAVA-%02X%02X%02X%02X%02X%02X",
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    if (written < 0 || (size_t)written >= sizeof(s_device_uid)) {
        s_device_uid[0] = '\0';
        return ESP_ERR_INVALID_SIZE;
    }

    ESP_LOGI(TAG, "Device identity ready: %s", s_device_uid);
    return ESP_OK;
}

esp_err_t device_identity_get_uid(char *uid, size_t uid_size)
{
    if (!uid || uid_size < sizeof(s_device_uid) || s_device_uid[0] == '\0') {
        return ESP_ERR_INVALID_ARG;
    }
    memcpy(uid, s_device_uid, strlen(s_device_uid) + 1);
    return ESP_OK;
}

static bool valid_key(const char *key_hex)
{
    if (!key_hex || strnlen(key_hex, DEVICE_IDENTITY_KEY_HEX_LENGTH + 1) !=
                        DEVICE_IDENTITY_KEY_HEX_LENGTH) {
        return false;
    }
    for (size_t i = 0; i < DEVICE_IDENTITY_KEY_HEX_LENGTH; ++i) {
        if (!isxdigit((unsigned char)key_hex[i])) return false;
    }
    return true;
}

static bool uid_matches(const char *uid)
{
    return uid && s_device_uid[0] != '\0' && strcmp(uid, s_device_uid) == 0;
}

esp_err_t device_identity_get(char *uid, size_t uid_size,
                              char *key_hex, size_t key_size,
                              bool *active)
{
    if (!uid || !key_hex || !active ||
        uid_size < sizeof(s_device_uid) ||
        key_size < DEVICE_IDENTITY_KEY_HEX_LENGTH + 1) {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = device_identity_get_uid(uid, uid_size);
    if (err != ESP_OK) return err;

    key_hex[0] = '\0';
    *active = false;

    nvs_handle_t handle;
    err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (err != ESP_OK) return err;

    size_t required = key_size;
    err = nvs_get_str(handle, "device_key", key_hex, &required);
    if (err == ESP_OK) {
        uint8_t enabled = 0;
        if (nvs_get_u8(handle, "active", &enabled) == ESP_OK) {
            *active = enabled == 1;
        }
        if (!valid_key(key_hex)) err = ESP_ERR_INVALID_STATE;
    }
    nvs_close(handle);
    if (err != ESP_OK) key_hex[0] = '\0';
    return err;
}

esp_err_t device_identity_set_key(const char *uid, const char *key_hex)
{
    if (!uid_matches(uid) || !valid_key(key_hex)) return ESP_ERR_INVALID_ARG;

    char normalized[DEVICE_IDENTITY_KEY_HEX_LENGTH + 1];
    for (size_t i = 0; i < DEVICE_IDENTITY_KEY_HEX_LENGTH; ++i) {
        normalized[i] = (char)tolower((unsigned char)key_hex[i]);
    }
    normalized[DEVICE_IDENTITY_KEY_HEX_LENGTH] = '\0';

    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;

    err = nvs_set_str(handle, "device_key", normalized);
    if (err == ESP_OK) err = nvs_set_u8(handle, "active", 0);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    memset(normalized, 0, sizeof(normalized));
    return err;
}

esp_err_t device_identity_activate(const char *uid)
{
    if (!uid_matches(uid)) return ESP_ERR_INVALID_ARG;

    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;

    char key[DEVICE_IDENTITY_KEY_HEX_LENGTH + 1] = {0};
    size_t required = sizeof(key);
    err = nvs_get_str(handle, "device_key", key, &required);
    if (err == ESP_OK && valid_key(key)) {
        err = nvs_set_u8(handle, "active", 1);
        if (err == ESP_OK) err = nvs_commit(handle);
    } else if (err == ESP_OK) {
        err = ESP_ERR_INVALID_STATE;
    }
    memset(key, 0, sizeof(key));
    nvs_close(handle);
    return err;
}

esp_err_t device_identity_reset(const char *uid)
{
    if (!uid_matches(uid)) return ESP_ERR_INVALID_ARG;

    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;

    esp_err_t key_err = nvs_erase_key(handle, "device_key");
    if (key_err == ESP_ERR_NVS_NOT_FOUND) key_err = ESP_OK;
    esp_err_t active_err = nvs_erase_key(handle, "active");
    if (active_err == ESP_ERR_NVS_NOT_FOUND) active_err = ESP_OK;

    err = key_err != ESP_OK ? key_err : active_err;
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err;
}
