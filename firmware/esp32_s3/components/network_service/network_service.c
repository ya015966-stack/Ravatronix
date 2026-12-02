#include "sdkconfig.h"
#include "network_service.h"
#include "board_config.h"
#include "esp_modem_api.h"
#include "esp_netif.h"
#include "esp_netif_ppp.h"
#include "esp_event.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

static const char *TAG = "rava_network";

#if CONFIG_RAVA_ENABLE_CELLULAR && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
static esp_modem_dce_t *s_dce;
static esp_netif_t *s_ppp_netif;
static EventGroupHandle_t s_events;
static volatile network_service_state_t s_state = NETWORK_SERVICE_STOPPED;
#define PPP_READY_BIT BIT0

static void on_ppp_changed(void *arg, esp_event_base_t base,
                           int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)data;
    ESP_LOGI(TAG, "PPP status event=%ld", (long)id);
}

static void on_ip_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    if (id == IP_EVENT_PPP_GOT_IP) {
        const ip_event_got_ip_t *event = (const ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "PPP acquired IPv4 address " IPSTR,
                 IP2STR(&event->ip_info.ip));
        s_state = NETWORK_SERVICE_ONLINE;
        if (s_events) {
            xEventGroupSetBits(s_events, PPP_READY_BIT);
        }
    } else if (id == IP_EVENT_PPP_LOST_IP) {
        ESP_LOGW(TAG, "PPP lost its IP address");
        s_state = NETWORK_SERVICE_CONNECTING;
        if (s_events) {
            xEventGroupClearBits(s_events, PPP_READY_BIT);
        }
    }
}

static void modem_connect_task(void *arg)
{
    (void)arg;
    s_state = NETWORK_SERVICE_CHECKING_SIM;

    bool sim_ready = false;
    esp_err_t err = esp_modem_read_pin(s_dce, &sim_ready);
    if (err != ESP_OK || !sim_ready) {
        ESP_LOGE(TAG, "SIM is not ready or requires a PIN; no PIN is logged or guessed");
        s_state = NETWORK_SERVICE_FAILED;
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "SIM reports READY");

    s_state = NETWORK_SERVICE_WAITING_FOR_NETWORK;
    int registration = -1;
    const TickType_t poll_delay = pdMS_TO_TICKS(5000);
    const int max_attempts = (CONFIG_RAVA_MODEM_REGISTRATION_TIMEOUT_MS + 4999) / 5000;
    bool registered = false;

    for (int attempt = 0; attempt < max_attempts; ++attempt) {
        err = esp_modem_get_network_registration_state(s_dce, &registration);
        if (err == ESP_OK && (registration == 1 || registration == 5)) {
            registered = true;
            ESP_LOGI(TAG, "Cellular registration confirmed (home/roaming)");
            break;
        }
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "Waiting for cellular registration; state=%d", registration);
        } else {
            ESP_LOGW(TAG, "Registration query failed: %s", esp_err_to_name(err));
        }
        vTaskDelay(poll_delay);
    }

    if (!registered) {
        ESP_LOGE(TAG, "Network registration timeout; PPP was not started");
        s_state = NETWORK_SERVICE_FAILED;
        vTaskDelete(NULL);
        return;
    }

    s_state = NETWORK_SERVICE_CONNECTING;
    err = esp_modem_set_mode(s_dce, ESP_MODEM_MODE_DATA);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to enter PPP data mode: %s", esp_err_to_name(err));
        s_state = NETWORK_SERVICE_FAILED;
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "PPP data mode started; waiting for IP event");
    EventBits_t bits = xEventGroupWaitBits(
        s_events, PPP_READY_BIT, pdFALSE, pdTRUE,
        pdMS_TO_TICKS(CONFIG_RAVA_MODEM_PPP_IP_TIMEOUT_MS));

    if ((bits & PPP_READY_BIT) == 0) {
        ESP_LOGE(TAG, "PPP did not acquire an IP address before timeout");
        s_state = NETWORK_SERVICE_FAILED;
    }
    vTaskDelete(NULL);
}
#endif

esp_err_t network_service_start(void)
{
#if !CONFIG_RAVA_ENABLE_CELLULAR || !CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    ESP_LOGW(TAG, "modem startup blocked: cellular feature or electrical gate is disabled");
    return ESP_ERR_INVALID_STATE;
#else
    if (s_dce) {
        return s_state == NETWORK_SERVICE_FAILED ? ESP_ERR_INVALID_STATE : ESP_OK;
    }
    if (CONFIG_RAVA_MODEM_APN[0] == '\0') {
        ESP_LOGE(TAG, "cellular APN is not configured");
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }
    err = esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, on_ip_event, NULL);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_event_handler_register(NETIF_PPP_STATUS, ESP_EVENT_ANY_ID, on_ppp_changed, NULL);
    if (err != ESP_OK) {
        return err;
    }

    const esp_netif_config_t netif_cfg = ESP_NETIF_DEFAULT_PPP();
    s_ppp_netif = esp_netif_new(&netif_cfg);
    if (!s_ppp_netif) {
        return ESP_ERR_NO_MEM;
    }
    s_events = xEventGroupCreate();
    if (!s_events) {
        return ESP_ERR_NO_MEM;
    }

    esp_modem_dte_config_t dte = ESP_MODEM_DTE_DEFAULT_CONFIG();
    dte.uart_config.port_num = RAVA_MODEM_UART_NUM;
    dte.uart_config.tx_io_num = RAVA_MODEM_TX;
    dte.uart_config.rx_io_num = RAVA_MODEM_RX;
    dte.uart_config.rts_io_num = GPIO_NUM_NC;
    dte.uart_config.cts_io_num = GPIO_NUM_NC;
    dte.uart_config.baud_rate = RAVA_MODEM_BAUD;
    dte.uart_config.flow_control = ESP_MODEM_FLOW_CONTROL_NONE;

    const esp_modem_dce_config_t dce_cfg =
        ESP_MODEM_DCE_DEFAULT_CONFIG(CONFIG_RAVA_MODEM_APN);
    s_dce = esp_modem_new(&dte, &dce_cfg, s_ppp_netif);
    if (!s_dce) {
        ESP_LOGE(TAG, "Could not create UART modem DCE");
        s_state = NETWORK_SERVICE_FAILED;
        return ESP_FAIL;
    }

    s_state = NETWORK_SERVICE_STARTING;
    if (xTaskCreate(modem_connect_task, "rava_modem_connect", 5120, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Could not create modem connection task");
        s_state = NETWORK_SERVICE_FAILED;
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "A7670E UART service initialized; registration and PPP run asynchronously");
    return ESP_OK;
#endif
}

bool network_service_is_ready(void)
{
#if CONFIG_RAVA_ENABLE_CELLULAR && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    return s_events && s_state == NETWORK_SERVICE_ONLINE &&
           (xEventGroupGetBits(s_events) & PPP_READY_BIT) != 0;
#else
    return false;
#endif
}

network_service_state_t network_service_get_state(void)
{
#if CONFIG_RAVA_ENABLE_CELLULAR && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    return s_state;
#else
    return NETWORK_SERVICE_STOPPED;
#endif
}
