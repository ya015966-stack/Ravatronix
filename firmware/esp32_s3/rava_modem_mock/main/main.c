#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "driver/uart.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define MODEM_UART UART_NUM_1
#define MODEM_TX_GPIO 48
#define MODEM_RX_GPIO 47
#define MODEM_BAUD 115200
#define RESPONSE_TIMEOUT_MS 900
#define RESPONSE_CAPACITY 512

static bool send_at(const char *command, char *response, size_t capacity)
{
    memset(response, 0, capacity);
    uart_flush_input(MODEM_UART);
    char wire[96];
    const int length = snprintf(wire, sizeof(wire), "%s\r", command);
    if (length <= 0 || (size_t)length >= sizeof(wire)) {
        return false;
    }
    uart_write_bytes(MODEM_UART, wire, length);

    const int64_t deadline = esp_timer_get_time() +
        ((int64_t)RESPONSE_TIMEOUT_MS * 1000);
    size_t used = 0;
    while (esp_timer_get_time() < deadline && used < capacity - 1) {
        uint8_t chunk[64];
        const int count = uart_read_bytes(
            MODEM_UART, chunk, sizeof(chunk), pdMS_TO_TICKS(40));
        if (count > 0) {
            const size_t copy = ((size_t)count < capacity - used - 1)
                ? (size_t)count : capacity - used - 1;
            memcpy(response + used, chunk, copy);
            used += copy;
            response[used] = '\0';
            if (strstr(response, "\r\nOK\r\n") != NULL ||
                strstr(response, "\r\nERROR\r\n") != NULL) {
                return true;
            }
        }
    }
    return false;
}

static bool contains(const char *response, const char *needle)
{
    return strstr(response, needle) != NULL;
}

void app_main(void)
{
    printf("\nRAVA A7670E MOCK TEST — ESP-IDF 5.3.2\n");
    printf("UART1 TX=GPIO%d RX=GPIO%d baud=%d\n",
           MODEM_TX_GPIO, MODEM_RX_GPIO, MODEM_BAUD);
    printf("No physical modem, SIM, RF or cellular network is used.\n");

    const uart_config_t config = {
        .baud_rate = MODEM_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(MODEM_UART, 2048, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(MODEM_UART, &config));
    ESP_ERROR_CHECK(uart_set_pin(
        MODEM_UART, MODEM_TX_GPIO, MODEM_RX_GPIO,
        UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    char response[RESPONSE_CAPACITY];
    if (!send_at("AT", response, sizeof(response)) || !contains(response, "OK")) {
        printf("RAVA_MODEM_MOCK_AT=FAIL response=%s\n", response);
        printf("RAVA_MODEM_MOCK_RESULT=FAIL\n");
        return;
    }
    printf("RAVA_MODEM_MOCK_AT=PASS\n");

    bool sim_ready = false;
    int cpin_attempts = 0;
    for (cpin_attempts = 1; cpin_attempts <= 4; ++cpin_attempts) {
        if (!send_at("AT+CPIN?", response, sizeof(response))) {
            printf("RAVA_MODEM_MOCK_CPIN_TIMEOUT attempt=%d\n", cpin_attempts);
            continue;
        }
        printf("RAVA_MODEM_MOCK_CPIN_RESPONSE attempt=%d %s", cpin_attempts, response);
        if (contains(response, "+CPIN: READY")) {
            sim_ready = true;
            break;
        }
        if (!contains(response, "+CPIN: NOT READY")) {
            break;
        }
    }
    if (!sim_ready || cpin_attempts != 3) {
        printf("RAVA_MODEM_MOCK_CPIN_RETRY=FAIL attempts=%d\n", cpin_attempts);
        printf("RAVA_MODEM_MOCK_RESULT=FAIL\n");
        return;
    }
    printf("RAVA_MODEM_MOCK_CPIN_RETRY=PASS attempts=%d\n", cpin_attempts);

    bool registered = false;
    int registration_attempts = 0;
    for (registration_attempts = 1; registration_attempts <= 4; ++registration_attempts) {
        if (!send_at("AT+CEREG?", response, sizeof(response))) {
            printf("RAVA_MODEM_MOCK_CEREG_TIMEOUT attempt=%d\n", registration_attempts);
            continue;
        }
        printf("RAVA_MODEM_MOCK_CEREG_RESPONSE attempt=%d %s",
               registration_attempts, response);
        if (contains(response, "+CEREG: 0,1") ||
            contains(response, "+CEREG: 0,5")) {
            registered = true;
            break;
        }
        if (!contains(response, "+CEREG: 0,2")) {
            break;
        }
    }
    if (!registered || registration_attempts != 3) {
        printf("RAVA_MODEM_MOCK_CEREG_RETRY=FAIL attempts=%d\n",
               registration_attempts);
        printf("RAVA_MODEM_MOCK_RESULT=FAIL\n");
        return;
    }
    printf("RAVA_MODEM_MOCK_CEREG_RETRY=PASS attempts=%d\n",
           registration_attempts);

    if (!send_at("AT+CSQ", response, sizeof(response)) ||
        !contains(response, "+CSQ: 20,99")) {
        printf("RAVA_MODEM_MOCK_CSQ=FAIL response=%s\n", response);
        printf("RAVA_MODEM_MOCK_RESULT=FAIL\n");
        return;
    }
    printf("RAVA_MODEM_MOCK_CSQ=PASS\n");
    printf("RAVA_MODEM_MOCK_RESULT=PASS\n");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        printf("RAVA_MODEM_MOCK_HEARTBEAT uptime_ms=%lld\n",
               (long long)(esp_timer_get_time() / 1000));
    }
}
