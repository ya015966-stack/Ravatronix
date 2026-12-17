#pragma once

#include "esp_err.h"

/* Starts the on-demand, phone-viewer-controlled JPEG publisher task. */
esp_err_t camera_stream_service_start(void);
