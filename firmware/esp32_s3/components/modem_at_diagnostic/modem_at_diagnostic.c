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
#include "freertos/task.h"

static const char *TAG = "rava_modem_at";
#define MODEM_AT_RX_BUFFER 512
#define MODEM_AT_TIMEOUT_MS 5000
#define MODEM_AT_UART_BUFFER 2048
#define MODEM_AT_STARTUP_DELAY_MS 3000
#define MODEM_AT_MAX_AT_ATTEMPTS 3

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

    ESP_LOGI(TAG, "%s response: %s", command, response);
    return ESP_OK;
}

/* Serial Monitor input (stdin) is forwarded to the modem. A lone LF is
 * normalized to CR; CRLF is forwarded as a single CR for AT compatibility. */
static void console_to_modem_task(void *arg)
{
    (void)arg;
    bool previous_was_cr = false;

    ESP_LOGI(TAG, "AT terminal ready: enter a command such as AT or ATI and send it");
    while (true) {
        int input = getchar();
        if (input < 0) {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        uint8_t byte = (uint8_t)input;
        if (byte == '\n') {
            if (!previous_was_cr) {
                const uint8_t cr = '\r';
                (void)uart_write_bytes(RAVA_MODEM_UART_NUM, (const char *)&cr, 1);
            }
            previous_was_cr = false;
            continue;
        }

        previous_was_cr = (byte == '\r');
        int written = uart_write_bytes(RAVA_MODEM_UART_NUM, (const char *)&byte, 1);
        if (written != 1) {
            ESP_LOGW(TAG, "console-to-modem UART write failed");
        }
    }
}

/* Modem responses are printed unchanged to the same serial console used by
 * ESP-IDF logs. */
static void modem_to_console_task(void *arg)
{
    (void)arg;
    uint8_t buffer[128];

    while (true) {
        int count = uart_read_bytes(RAVA_MODEM_UART_NUM, buffer, sizeof(buffer),
                                    pdMS_TO_TICKS(100));
        if (count > 0) {
            (void)fwrite(buffer, 1, (size_t)count, stdout);
            (void)fflush(stdout);
        }
    }
}

esp_err_t modem_at_passthrough_start(void)
{
    TaskHandle_t rx_task = NULL;
    if (xTaskCreate(modem_to_console_task, "modem_to_console", 4096,
                    NULL, 5, &rx_task) != pdPASS) {
        ESP_LOGE(TAG, "failed to create modem-to-console task");
        return ESP_ERR_NO_MEM;
    }

    if (xTaskCreate(console_to_modem_task, "console_to_modem", 4096,
                    NULL, 5, NULL) != pdPASS) {
        vTaskDelete(rx_task);
        ESP_LOGE(TAG, "failed to create console-to-modem task");
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "AT passthrough remains available; PPP/data networking stays disabled");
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
        return err;
    }

    err = uart_set_pin(RAVA_MODEM_UART_NUM, RAVA_MODEM_TX, RAVA_MODEM_RX,
                       UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "UART pin configuration failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "Starting A7670E AT diagnostic on UART%u TX=%d RX=%d baud=%u",
             (unsigned)RAVA_MODEM_UART_NUM, (int)RAVA_MODEM_TX,
             (int)RAVA_MODEM_RX, (unsigned)RAVA_MODEM_BAUD);
    ESP_LOGI(TAG, "Waiting %u ms for modem startup", (unsigned)MODEM_AT_STARTUP_DELAY_MS);
    vTaskDelay(pdMS_TO_TICKS(MODEM_AT_STARTUP_DELAY_MS));

    bool preflight_ok = false;
    for (unsigned attempt = 1; attempt <= MODEM_AT_MAX_AT_ATTEMPTS; ++attempt) {
        ESP_LOGI(TAG, "Initial AT handshake attempt %u/%u",
                 attempt, (unsigned)MODEM_AT_MAX_AT_ATTEMPTS);
        err = run_read_only_command("AT");
        if (err == ESP_OK) {
            preflight_ok = true;
            break;
        }
        if (attempt < MODEM_AT_MAX_AT_ATTEMPTS) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    if (preflight_ok) {
        ESP_LOGI(TAG, "A7670E answered the initial AT handshake");
    } else {
        ESP_LOGW(TAG, "No automatic AT response; AT passthrough remains available for diagnosis");
    }

    /* Keep UART1 installed even when the automatic handshake times out.
     * The interactive terminal is the next diagnostic path. */
    return modem_at_passthrough_start();
}
