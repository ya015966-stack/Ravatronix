#pragma once

#include "esp_err.h"

/*
 * Read-only A7670E AT preflight.
 * This module does not configure APN, unlock a SIM, change radio settings,
 * or enter PPP data mode.
 */
esp_err_t modem_at_diagnostic_run(void);
