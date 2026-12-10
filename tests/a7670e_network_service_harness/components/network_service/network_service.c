#include "sdkconfig.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "network_service.h"
#include "network_service_policy.h"
#include "board_config.h"
#include "esp_modem_api.h"
#include "esp_netif.h"
#include "esp_netif_ppp.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

static const char *TAG = "rava_network";

#if CONFIG_RAVA_ENABLE_CELLULAR && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
static esp_modem_dce_t *s_dce;
static esp_netif_t *s_ppp_netif;
static EventGroupHandle_t s_events;
static bool s_ip_handler_registered;
static bool s_ppp_handler_registered;
static bool s_started;
static bool s_starting;
static portMUX_TYPE s_state_mux = portMUX_INITIALIZER_UNLOCKED;
static network_service_state_t s_state = NETWORK_SERVICE_STOPPED;

static void on_ppp_changed(void *arg, esp_event_base_t base, int32_t id, void *data);
static void on_ip_event(void *arg, esp_event_base_t base, int32_t id, void *data);

#define PPP_READY_BIT BIT0
#define PPP_LOST_BIT  BIT1
#define MODEM_RETRY_DELAY_MS 5000
#define MODEM_MAX_RETRY_DELAY_MS 60000
#define REGISTRATION_POLL_INTERVAL_MS 5000

static void set_state(network_service_state_t state)
{
    portENTER_CRITICAL(&s_state_mux);
    s_state = state;
    portEXIT_CRITICAL(&s_state_mux);
}

static network_service_state_t get_state(void)
{
    network_service_state_t state;
    portENTER_CRITICAL(&s_state_mux);
    state = s_state;
    portEXIT_CRITICAL(&s_state_mux);
    return state;
}

/*
 * This is only called while startup is still synchronous and before the
 * supervisor task has been created. Once the supervisor starts, its DCE,
 * netif, event group and handlers remain owned for the service lifetime.
 */
static void cleanup_resources(void)
{
    if (s_ip_handler_registered) {
        (void)esp_event_handler_unregister(IP_EVENT, ESP_EVENT_ANY_ID, on_ip_event);
        s_ip_handler_registered = false;
    }
    if (s_ppp_handler_registered) {
        (void)esp_event_handler_unregister(NETIF_PPP_STATUS, ESP_EVENT_ANY_ID, on_ppp_changed);
        s_ppp_handler_registered = false;
    }
    if (s_dce) {
        esp_modem_destroy(s_dce);
        s_dce = NULL;
    }
    if (s_ppp_netif) {
        (void)esp_netif_destroy(s_ppp_netif);
        s_ppp_netif = NULL;
    }
    if (s_events) {
        vEventGroupDelete(s_events);
        s_events = NULL;
    }
}

static void on_ppp_changed(void *arg, esp_event_base_t base,
                           int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)data;

    /*
     * PPP phase events are informational. Non-zero PPP error events must
     * wake the supervisor even when lwIP does not emit LOST_IP (for example,
     * peer-dead or LCP/protocol failures).
     */
    if (id < NETIF_PP_PHASE_OFFSET && id != NETIF_PPP_ERRORNONE) {
        ESP_LOGW(TAG, "PPP error event=%ld; scheduling reconnect", (long)id);
        set_state(rava_network_policy_on_ppp_event(RAVA_PPP_POLICY_ERROR));
        if (s_events) {
            xEventGroupClearBits(s_events, PPP_READY_BIT);
            xEventGroupSetBits(s_events, PPP_LOST_BIT);
        }
        return;
    }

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
        set_state(rava_network_policy_on_ppp_event(RAVA_PPP_POLICY_GOT_IP));
        if (s_events) {
            xEventGroupClearBits(s_events, PPP_LOST_BIT);
            xEventGroupSetBits(s_events, PPP_READY_BIT);
        }
    } else if (id == IP_EVENT_PPP_LOST_IP) {
        ESP_LOGW(TAG, "PPP lost its IP address");
        set_state(rava_network_policy_on_ppp_event(RAVA_PPP_POLICY_LOST_IP));
        if (s_events) {
            xEventGroupClearBits(s_events, PPP_READY_BIT);
            xEventGroupSetBits(s_events, PPP_LOST_BIT);
        }
    }
}


static void retry_backoff_wait(uint32_t *delay_ms)
{
    uint32_t current_ms = *delay_ms;
    if (current_ms < MODEM_RETRY_DELAY_MS) {
        current_ms = MODEM_RETRY_DELAY_MS;
    }

    vTaskDelay(pdMS_TO_TICKS(current_ms));
    *delay_ms = rava_network_policy_next_backoff(
        current_ms, MODEM_RETRY_DELAY_MS, MODEM_MAX_RETRY_DELAY_MS);
}

static void modem_supervisor_task(void *arg)
{
    (void)arg;
    bool ppp_mode_may_be_active = false;
    uint32_t retry_delay_ms = MODEM_RETRY_DELAY_MS;

    for (;;) {
        esp_err_t err;

        /*
         * A failed PPP attempt or LOST_IP may leave the modem in data mode.
         * Return to command mode before issuing SIM/registration AT commands.
         */
        if (rava_network_policy_requires_command_recovery(ppp_mode_may_be_active)) {
            err = esp_modem_set_mode(s_dce, ESP_MODEM_MODE_COMMAND);
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "Could not return modem to command mode: %s; trying mode recovery",
                         esp_err_to_name(err));
                err = esp_modem_set_mode(s_dce, ESP_MODEM_MODE_UNDEF);
                if (err == ESP_OK) {
                    err = esp_modem_set_mode(s_dce, ESP_MODEM_MODE_DETECT);
                }
                if (err == ESP_OK) {
                    esp_modem_dce_mode_t detected_mode = esp_modem_get_mode(s_dce);
                    if (detected_mode == ESP_MODEM_MODE_DATA) {
                        ESP_LOGW(TAG, "Mode detection resumed DATA; explicitly requesting COMMAND");
                        err = esp_modem_set_mode(s_dce, ESP_MODEM_MODE_COMMAND);
                    } else if (detected_mode != ESP_MODEM_MODE_COMMAND) {
                        ESP_LOGW(TAG, "Mode detection ended in unexpected mode=%d",
                                 (int)detected_mode);
                        err = ESP_FAIL;
                    }
                }
                if (err != ESP_OK) {
                    ESP_LOGW(TAG, "Modem mode recovery failed: %s", esp_err_to_name(err));
                    set_state(NETWORK_SERVICE_FAILED);
                    retry_backoff_wait(&retry_delay_ms);
                    continue;
                }
                ESP_LOGI(TAG, "Modem mode recovery confirmed COMMAND");
            }
            ppp_mode_may_be_active = false;
        }

        set_state(NETWORK_SERVICE_CHECKING_SIM);
        bool sim_ready = false;
        err = esp_modem_read_pin(s_dce, &sim_ready);
        if (rava_network_policy_sim_requires_retry(err == ESP_OK, sim_ready)) {
            ESP_LOGW(TAG, "SIM is not ready; retrying without logging or guessing a PIN");
            set_state(NETWORK_SERVICE_FAILED);
            retry_backoff_wait(&retry_delay_ms);
            continue;
        }

        set_state(NETWORK_SERVICE_WAITING_FOR_NETWORK);
        int registration = -1;
        bool registered = false;
        const int64_t deadline_us =
            esp_timer_get_time() +
            ((int64_t)CONFIG_RAVA_MODEM_REGISTRATION_TIMEOUT_MS * 1000LL);

        while (rava_network_policy_registration_polling_allowed(esp_timer_get_time(), deadline_us)) {
            err = esp_modem_get_network_registration_state(s_dce, &registration);
            if (rava_network_policy_registration_result_is_accepted(err == ESP_OK, registration) &&
                rava_network_policy_registration_polling_allowed(esp_timer_get_time(), deadline_us)) {
                registered = true;
                ESP_LOGI(TAG, "Cellular registration confirmed (home/roaming)");
                break;
            }

            if (err == ESP_OK) {
                ESP_LOGI(TAG, "Waiting for cellular registration; state=%d", registration);
            } else {
                ESP_LOGW(TAG, "Registration query failed: %s", esp_err_to_name(err));
            }

            int64_t remaining_us = deadline_us - esp_timer_get_time();
            if (remaining_us <= 0) {
                break;
            }
            uint32_t delay_ms = (uint32_t)(remaining_us / 1000LL);
            if (delay_ms > REGISTRATION_POLL_INTERVAL_MS) {
                delay_ms = REGISTRATION_POLL_INTERVAL_MS;
            }
            if (delay_ms == 0) {
                delay_ms = 1;
            }
            TickType_t delay_ticks = pdMS_TO_TICKS(delay_ms);
            if (delay_ticks == 0) {
                delay_ticks = 1;
            }
            vTaskDelay(delay_ticks);
        }

        if (!registered) {
            ESP_LOGW(TAG, "Cellular registration deadline expired; retrying");
            set_state(NETWORK_SERVICE_FAILED);
            retry_backoff_wait(&retry_delay_ms);
            continue;
        }

        xEventGroupClearBits(s_events, PPP_READY_BIT | PPP_LOST_BIT);
        set_state(NETWORK_SERVICE_CONNECTING);

        /* Mark mode as possibly active before the call, including error returns. */
        ppp_mode_may_be_active = true;
        err = esp_modem_set_mode(s_dce, ESP_MODEM_MODE_DATA);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Could not enter PPP data mode: %s", esp_err_to_name(err));
            set_state(NETWORK_SERVICE_FAILED);
            retry_backoff_wait(&retry_delay_ms);
            continue;
        }

        ESP_LOGI(TAG, "PPP data mode started; waiting for IP or disconnect event");
        EventBits_t bits = xEventGroupWaitBits(
            s_events,
            PPP_READY_BIT | PPP_LOST_BIT,
            pdFALSE,
            pdFALSE,
            pdMS_TO_TICKS(CONFIG_RAVA_MODEM_PPP_IP_TIMEOUT_MS));

        if ((bits & PPP_READY_BIT) == 0) {
            ESP_LOGW(TAG, "PPP did not acquire an IP address; restarting connection sequence");
            set_state(NETWORK_SERVICE_FAILED);
            retry_backoff_wait(&retry_delay_ms);
            continue;
        }

        set_state(NETWORK_SERVICE_ONLINE);
        retry_delay_ms = MODEM_RETRY_DELAY_MS;
        ESP_LOGI(TAG, "Cellular PPP link is online; monitoring for IP loss");
        bits = xEventGroupWaitBits(
            s_events, PPP_LOST_BIT, pdFALSE, pdFALSE, portMAX_DELAY);

        if ((bits & PPP_LOST_BIT) != 0) {
            ESP_LOGW(TAG, "PPP disconnect observed; reconnect sequence will start");
            retry_backoff_wait(&retry_delay_ms);
        }
    }
}
#endif

esp_err_t network_service_start(void)
{
#if !CONFIG_RAVA_ENABLE_CELLULAR || !CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    ESP_LOGW(TAG, "modem startup blocked: cellular feature or electrical gate is disabled");
    return ESP_ERR_INVALID_STATE;
#else
    /* Declare startup-owned configuration before any goto fail paths. */
    esp_netif_config_t netif_cfg;
    esp_modem_dte_config_t dte;
    esp_modem_dce_config_t dce_cfg;

    portENTER_CRITICAL(&s_state_mux);
    if (s_started) {
        portEXIT_CRITICAL(&s_state_mux);
        return ESP_OK;
    }
    if (s_starting) {
        portEXIT_CRITICAL(&s_state_mux);
        return ESP_ERR_INVALID_STATE;
    }
    s_starting = true;
    s_state = NETWORK_SERVICE_STARTING;
    portEXIT_CRITICAL(&s_state_mux);

    esp_err_t err = ESP_OK;
    if (CONFIG_RAVA_MODEM_APN[0] == '\0') {
        ESP_LOGE(TAG, "cellular APN is not configured");
        err = ESP_ERR_INVALID_STATE;
        goto fail;
    }

    err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        goto fail;
    }
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        goto fail;
    }

    netif_cfg = (esp_netif_config_t)ESP_NETIF_DEFAULT_PPP();
    s_ppp_netif = esp_netif_new(&netif_cfg);
    if (!s_ppp_netif) {
        err = ESP_ERR_NO_MEM;
        goto fail;
    }

    s_events = xEventGroupCreate();
    if (!s_events) {
        err = ESP_ERR_NO_MEM;
        goto fail;
    }

    dte = (esp_modem_dte_config_t)ESP_MODEM_DTE_DEFAULT_CONFIG();
    dte.uart_config.port_num = RAVA_MODEM_UART_NUM;
    dte.uart_config.tx_io_num = RAVA_MODEM_TX;
    dte.uart_config.rx_io_num = RAVA_MODEM_RX;
    dte.uart_config.rts_io_num = GPIO_NUM_NC;
    dte.uart_config.cts_io_num = GPIO_NUM_NC;
    dte.uart_config.baud_rate = RAVA_MODEM_BAUD;
    dte.uart_config.flow_control = ESP_MODEM_FLOW_CONTROL_NONE;

    dce_cfg = (esp_modem_dce_config_t)ESP_MODEM_DCE_DEFAULT_CONFIG(CONFIG_RAVA_MODEM_APN);
    s_dce = esp_modem_new(&dte, &dce_cfg, s_ppp_netif);
    if (!s_dce) {
        ESP_LOGE(TAG, "Could not create UART modem DCE");
        err = ESP_FAIL;
        goto fail;
    }

    err = esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, on_ip_event, NULL);
    if (err != ESP_OK) {
        goto fail;
    }
    s_ip_handler_registered = true;

    err = esp_event_handler_register(NETIF_PPP_STATUS, ESP_EVENT_ANY_ID, on_ppp_changed, NULL);
    if (err != ESP_OK) {
        goto fail;
    }
    s_ppp_handler_registered = true;

    if (xTaskCreate(modem_supervisor_task, "rava_modem_supervisor",
                    6144, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Could not create modem supervisor task");
        err = ESP_ERR_NO_MEM;
        goto fail;
    }

    portENTER_CRITICAL(&s_state_mux);
    s_started = true;
    s_starting = false;
    portEXIT_CRITICAL(&s_state_mux);

    ESP_LOGI(TAG, "A7670E supervisor started; registration and PPP recovery run asynchronously");
    return ESP_OK;

fail:
    cleanup_resources();
    portENTER_CRITICAL(&s_state_mux);
    s_starting = false;
    s_state = NETWORK_SERVICE_FAILED;
    portEXIT_CRITICAL(&s_state_mux);
    return err;
#endif
}

bool network_service_is_ready(void)
{
#if CONFIG_RAVA_ENABLE_CELLULAR && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    return s_events && get_state() == NETWORK_SERVICE_ONLINE &&
           (xEventGroupGetBits(s_events) & PPP_READY_BIT) != 0;
#else
    return false;
#endif
}

network_service_state_t network_service_get_state(void)
{
#if CONFIG_RAVA_ENABLE_CELLULAR && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    return get_state();
#else
    return NETWORK_SERVICE_STOPPED;
#endif
}


esp_err_t network_service_get_link_info(network_service_link_info_t *info)
{
    if (!info) {
        return ESP_ERR_INVALID_ARG;
    }

    memset(info, 0, sizeof(*info));

#if CONFIG_RAVA_ENABLE_CELLULAR && CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED
    if (!s_ppp_netif || !network_service_is_ready()) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_netif_ip_info_t ip_info = {0};
    esp_err_t err = esp_netif_get_ip_info(s_ppp_netif, &ip_info);
    if (err != ESP_OK) {
        return err;
    }
    if (ip_info.ip.addr == 0) {
        return ESP_ERR_NOT_FOUND;
    }

    (void)snprintf(info->ipv4, sizeof(info->ipv4), IPSTR, IP2STR(&ip_info.ip));
    (void)snprintf(info->gateway, sizeof(info->gateway), IPSTR, IP2STR(&ip_info.gw));
    (void)snprintf(info->netmask, sizeof(info->netmask), IPSTR, IP2STR(&ip_info.netmask));

    esp_netif_dns_info_t dns_info = {0};
    if (esp_netif_get_dns_info(s_ppp_netif, ESP_NETIF_DNS_MAIN, &dns_info) == ESP_OK &&
        dns_info.ip.type == ESP_IPADDR_TYPE_V4) {
        (void)snprintf(info->dns_main, sizeof(info->dns_main), IPSTR,
                       IP2STR(&dns_info.ip.u_addr.ip4));
        info->has_dns_main = dns_info.ip.u_addr.ip4.addr != 0;
    }

    memset(&dns_info, 0, sizeof(dns_info));
    if (esp_netif_get_dns_info(s_ppp_netif, ESP_NETIF_DNS_BACKUP, &dns_info) == ESP_OK &&
        dns_info.ip.type == ESP_IPADDR_TYPE_V4) {
        (void)snprintf(info->dns_backup, sizeof(info->dns_backup), IPSTR,
                       IP2STR(&dns_info.ip.u_addr.ip4));
        info->has_dns_backup = dns_info.ip.u_addr.ip4.addr != 0;
    }

    return ESP_OK;
#else
    return ESP_ERR_INVALID_STATE;
#endif
}
