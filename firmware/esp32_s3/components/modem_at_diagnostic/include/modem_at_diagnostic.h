#pragma once

#include "esp_err.h"

/*
 * Starts a read-only A7670E AT handshake and then leaves UART1 active.
 * Serial Monitor stdin is bridged to the modem; modem UART responses are
 * printed to stdout. This does not configure the APN or enter PPP data mode.
 */
esp_err_t modem_at_diagnostic_run(void);

/* Starts the bidirectional console <-> modem UART bridge. */
esp_err_t modem_at_passthrough_start(void);
