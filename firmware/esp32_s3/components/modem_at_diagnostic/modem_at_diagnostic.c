#include "sdkconfig.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "modem_at_diagnostic.h"
#include "board_config.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "rava_modem_at";
#define MODEM_AT_RX_BUFFER 512
#define MODEM_AT_TIMEOUT_MS 5000
#define MODEM_AT_UART_BUFFER 2048

static bool has_terminal_ok(const char *response)
{
    return strstr(response, "\nOK") != NULL ||
           strstr(response, "\rOK") != NULL;
}

static bool has_terminal_error(const char *response)
{
    return strstr(response, "\nERROR") != NULL ||
           strstr(response, "\rERROR") != NULL;
}

static esp_err_t run_read_only_command(const char *command)
{
    char response[MODEM_AT_RX_BUFFER] = {0};
    size_t used = 0;

    (void)uart_flush_input(RAVA_MODEM_UART_NUM);

    char wire_command[48];
    int command_len = snprintf(wire_command, sizeof(wire_command), "%s\r", command);
    if (command_len <= 0 || (size_t)command_len >= sizeof(wire_command)) {
        return ESP_ERR_INVALID_ARG;
    }

    int written = uart_write_bytes(RAVA_MODEM_UART_NUM, wire_command, command_len);
    if (written != command_len) {
        ESP_LOGE(TAG, "%s: UART write incomplete (%d/%d)", command, written, command_len);
        return ESP_FAIL;
    }

    const int64_t deadline = esp_timer_get_time() + ((int64_t)MODEM_AT_TIMEOUT_MS * 1000LL);
    while (esp_timer_get_time() < deadline && used < sizeof(response) - 1U) {
        int count = uart_read_bytes(RAVA_MODEM_UART_NUM,
                                    (uint8_t *)response + used,
                                    sizeof(response) - 1U - used,
                                    pdMS_TO_TICKS(100));
        if (count > 0) {
            used += (size_t)count;
            response[used] = '\0';
            if (has_terminal_ok(response) || has_terminal_error(response)) {
                break;
            }
        }
    }

    if (has_terminal_error(response)) {
        ESP_LOGE(TAG, "%s returned ERROR", command);
        return ESP_FAIL;
    }
    if (!has_terminal_ok(response)) {
        ESP_LOGE(TAG, "%s timed out or returned no terminal OK", command);
        return ESP_ERR_TIMEOUT;
    }

    /* These read-only commands return diagnostic state, not credentials. */
    ESP_LOGI(TAG, "%s response: %s", command, response);
    return ESP_OK;
}

esp_err_t modem_at_diagnostic_run(void)
{
    const uart_config_t uart_config = {
        .baud_rate = RAVA_MODEM_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    esp_err_t err = uart_driver_install(RAVA_MODEM_UART_NUM,
                                        MODEM_AT_UART_BUFFER,
                                        MODEM_AT_UART_BUFFER,
                                        0, NULL, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "UART driver install failed: %s", esp_err_to_name(err));
        return err;
    }

    err = uart_param_config(RAVA_MODEM_UART_NUM, &uart_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "UART configuration failed: %s", esp_err_to_name(err));
        goto cleanup;
    }

    err = uart_set_pin(RAVA_MODEM_UART_NUM, RAVA_MODEM_TX, RAVA_MODEM_RX,
                       UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "UART pin configuration failed: %s", esp_err_to_name(err));
        goto cleanup;
    }

    ESP_LOGI(TAG, "Starting read-only AT preflight on UART%u TX=%d RX=%d baud=%u",
             (unsigned)RAVA_MODEM_UART_NUM, (int)RAVA_MODEM_TX,
             (int)RAVA_MODEM_RX, (unsigned)RAVA_MODEM_BAUD);

    static const char *const commands[] = {
        "AT",
        "ATI",
        "AT+CPIN?",
        "AT+CSQ",
        "AT+CEREG?"
    };

    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i) {
        err = run_read_only_command(commands[i]);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "AT preflight stopped at command %s", commands[i]);
            goto cleanup;
        }
    }

    ESP_LOGI(TAG, "Read-only AT preflight completed successfully");
    err = ESP_OK;

cleanup:
    (void)uart_driver_delete(RAVA_MODEM_UART_NUM);
    return err;
}
