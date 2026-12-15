#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

#define DEVICE_IDENTITY_UID_MAX 48
#define DEVICE_IDENTITY_KEY_HEX_LENGTH 64

esp_err_t device_identity_init(void);
esp_err_t device_identity_get_uid(char *uid, size_t uid_size);
esp_err_t device_identity_get(char *uid, size_t uid_size,
                              char *key_hex, size_t key_size,
                              bool *active);
esp_err_t device_identity_set_key(const char *uid, const char *key_hex);
esp_err_t device_identity_activate(const char *uid);
esp_err_t device_identity_reset(const char *uid);
