#include "sdkconfig.h"
#include "network_service.h"
#include "board_config.h"
#include "esp_modem_api.h"
#include "driver/uart.h"
#include "esp_netif.h"
#include "esp_netif_defaults.h"
#include "esp_netif_ppp.h"
#include "esp_event.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

/* Kconfig bool options set to n are omitted from sdkconfig.h. */
#ifndef CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
#define CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED 0
#endif

static const char *TAG = "rava_network";

#if CONFIG_RAVA_ENABLE_CELLULAR
static esp_modem_dce_t *s_dce;
static esp_netif_t *s_ppp_netif;
static EventGroupHandle_t s_events;
#define PPP_READY_BIT BIT0

static void on_ip_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)data;
    if (id == IP_EVENT_PPP_GOT_IP) {
        ESP_LOGI(TAG, "cellular PPP link acquired an IP address");
        if (s_events) xEventGroupSetBits(s_events, PPP_READY_BIT);
    } else if (id == IP_EVENT_PPP_LOST_IP) {
        ESP_LOGW(TAG, "cellular PPP link lost its IP address");
        if (s_events) xEventGroupClearBits(s_events, PPP_READY_BIT);
    }
}
static void rollback_startup_resources(void)
{
    /* The event handler is registered before any of these resources exist. */
    (void)esp_event_handler_unregister(IP_EVENT, ESP_EVENT_ANY_ID, on_ip_event);
    if (s_events != NULL) {
        vEventGroupDelete(s_events);
        s_events = NULL;
    }
    if (s_ppp_netif != NULL) {
        (void)esp_netif_destroy(s_ppp_netif);
        s_ppp_netif = NULL;
    }
}
#endif

esp_err_t network_service_start(void)
{
#if !CONFIG_RAVA_ENABLE_CELLULAR
    ESP_LOGW(TAG, "refusing modem startup: cellular feature is disabled");
    return ESP_ERR_INVALID_STATE;
#else
    /*
     * Keep the A7670E/PPP implementation compiled in the modem-stage profile,
     * but never touch UART or modem power until the board's electrical gate is
     * explicitly confirmed in the build configuration.
     */
    if (!CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED) {
        ESP_LOGW(TAG, "refusing modem startup: carrier power and UART levels are not confirmed");
        return ESP_ERR_INVALID_STATE;
    }
    if (s_dce) return ESP_OK;
    if (CONFIG_RAVA_MODEM_APN[0] == '\0') {
        ESP_LOGE(TAG, "cellular APN is not configured");
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    err = esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, on_ip_event, NULL);
    if (err != ESP_OK) return err;

    esp_netif_config_t netif_cfg = ESP_NETIF_DEFAULT_PPP();
    s_ppp_netif = esp_netif_new(&netif_cfg);
    if (!s_ppp_netif) {
        err = ESP_ERR_NO_MEM;
        goto startup_failed;
    }
    s_events = xEventGroupCreate();
    if (!s_events) {
        err = ESP_ERR_NO_MEM;
        goto startup_failed;
    }

    esp_modem_dte_config_t dte = ESP_MODEM_DTE_DEFAULT_CONFIG();
    dte.uart_config.tx_io_num = RAVA_MODEM_TX;
    dte.uart_config.rx_io_num = RAVA_MODEM_RX;
    dte.uart_config.rts_io_num = GPIO_NUM_NC;
    dte.uart_config.cts_io_num = GPIO_NUM_NC;
    dte.uart_config.baud_rate = RAVA_MODEM_BAUD;
    dte.uart_config.flow_control = ESP_MODEM_FLOW_CONTROL_NONE;
    esp_modem_dce_config_t dce_cfg = ESP_MODEM_DCE_DEFAULT_CONFIG(CONFIG_RAVA_MODEM_APN);
    /*
     * Keep the DCE local until the data-mode transition succeeds. Publishing
     * it early makes a failed transition look like a healthy, idempotent start
     * on the next call and prevents a clean retry.
     */
    esp_modem_dce_t *dce = esp_modem_new(&dte, &dce_cfg, s_ppp_netif);
    if (!dce) {
        err = ESP_FAIL;
        goto startup_failed;
    }

    err = esp_modem_set_mode(dce, ESP_MODEM_MODE_DATA);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "failed to start PPP data mode: %s", esp_err_to_name(err));
        esp_modem_destroy(dce);
        goto startup_failed;
    }
    s_dce = dce;
    ESP_LOGI(TAG, "A7670E PPP startup requested; waiting for IP event");
    return ESP_OK;

startup_failed:
    rollback_startup_resources();
    return err;
#endif
}

bool network_service_is_ready(void)
{
#if CONFIG_RAVA_ENABLE_CELLULAR
    return s_events &&
           (xEventGroupGetBits(s_events) & PPP_READY_BIT) != 0;
#else
    return false;
#endif
}
