#pragma once

#include <stddef.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Uploads a server-validated telemetry v1 metrics object.
 *
 * device_uid and device_key MUST be supplied by a future authenticated
 * provisioning flow at runtime. Never compile them into firmware or log them.
 * The current firmware intentionally has no provisioning path, so callers
 * must not invoke this until secure provisioning is implemented.
 *
 * metrics_json is the JSON object assigned to the request's "metrics" field:
 * {"schema_version":1,"system":{...},"cellular":{...},"camera":{...}}
 * At least one non-empty metric group is required. The server performs the
 * authoritative strict schema validation and enforces the 16 KiB body limit.
 */
esp_err_t telemetry_client_upload(const char *device_uid,
                                  const char *device_key,
                                  const char *metrics_json,
                                  int timeout_ms,
                                  int *http_status);

#ifdef __cplusplus
}
#endif
