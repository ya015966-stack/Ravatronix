#pragma once
#include "driver/gpio.h"
#include "driver/uart.h"

/* Reviewed signal mapping; carrier electrical levels remain unverified. */
#define RAVA_BOARD_NAME "ESP32-S3-N16R8"
#define RAVA_MODEM_TX GPIO_NUM_48
#define RAVA_MODEM_RX GPIO_NUM_47
#define RAVA_MODEM_UART_NUM UART_NUM_1
#define RAVA_MODEM_BAUD 115200
