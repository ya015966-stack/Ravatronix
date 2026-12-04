#pragma once

#include "esp_err.h"

/* Starts a one-shot DNS + HTTPS diagnostic task after PPP becomes ready. */
esp_err_t network_probe_start(void);
