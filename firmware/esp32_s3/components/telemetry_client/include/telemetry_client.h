#pragma once

#include <stddef.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t telemetry_client_upload(const char *device_uid,
                                  const char *device_key,
                                  const char *metrics_json,
                                  int timeout_ms,
                                  int *http_status);

#ifdef __cplusplus
}
#endif
