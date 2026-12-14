#include "sdkconfig.h"

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "freertos/task.h"
#include "network_probe.h"
#include "network_probe_internal.h"
#include "network_probe_policy.h"
#include "network_service.h"

static const char *TAG = "rava_network_probe";

#define NETWORK_PROBE_HOSTNAME "example.com"
#define NETWORK_PROBE_HTTPS_URL "https://example.com/"
#define NETWORK_PROBE_PPP_WAIT_TIMEOUT_MS 180000U
#define NETWORK_PROBE_SNTP_TIMEOUT_MS 20000U
#define NETWORK_PROBE_POLL_INTERVAL_MS 1000U
#define NETWORK_PROBE_TASK_STACK 10240U
#define NETWORK_PROBE_TASK_PRIORITY 4U

static portMUX_TYPE s_probe_mux = portMUX_INITIALIZER_UNLOCKED;
static bool s_task_created;

static esp_err_t network_probe_sync_clock(uint32_t *elapsed_ms)
{
    if (elapsed_ms == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *elapsed_ms = 0;

    time_t now = 0;
    (void)time(&now);
    if (network_probe_policy_clock_is_valid((int64_t)now)) {
        ESP_LOGI(TAG, "System clock already has a valid date; SNTP is not required");
        return ESP_OK;
    }

    const esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(
        2, ESP_SNTP_SERVER_LIST("pool.ntp.org", "time.cloudflare.com"));
    const int64_t started_us = esp_timer_get_time();
    esp_err_t err = esp_netif_sntp_init(&config);
    if (err != ESP_OK) {
        *elapsed_ms = (uint32_t)((esp_timer_get_time() - started_us) / 1000LL);
        ESP_LOGW(TAG, "SNTP initialization failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(NETWORK_PROBE_SNTP_TIMEOUT_MS));
    (void)time(&now);
    esp_netif_sntp_deinit();
    *elapsed_ms = (uint32_t)((esp_timer_get_time() - started_us) / 1000LL);

    if (err != ESP_OK || !network_probe_policy_clock_is_valid((int64_t)now)) {
        if (err == ESP_OK) {
            err = ESP_FAIL;
        }
        ESP_LOGW(TAG, "SNTP did not establish a valid system date: %s elapsed_ms=%u",
                 esp_err_to_name(err), (unsigned)*elapsed_ms);
        return err;
    }

    ESP_LOGI(TAG, "System clock synchronized for TLS certificate validation elapsed_ms=%u",
             (unsigned)*elapsed_ms);
    return ESP_OK;
}

static void network_probe_task(void *arg)
{
    (void)arg;
    const int64_t deadline_us =
        esp_timer_get_time() + ((int64_t)NETWORK_PROBE_PPP_WAIT_TIMEOUT_MS * 1000LL);

    ESP_LOGI(TAG, "Waiting for PPP before starting DNS and HTTPS checks");

    while (esp_timer_get_time() < deadline_us) {
        const bool ppp_ready = network_service_is_ready();
        if (network_probe_policy_should_start(ppp_ready, false)) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(NETWORK_PROBE_POLL_INTERVAL_MS));
    }

    if (!network_service_is_ready()) {
        ESP_LOGW(TAG, "PPP readiness wait expired; network probes were not started");
        vTaskDelete(NULL);
        return;
    }

    network_service_link_info_t link = {0};
    if (network_service_get_link_info(&link) == ESP_OK) {
        ESP_LOGI(TAG,
                 "PPP link ipv4=%s gateway=%s netmask=%s dns_main=%s dns_backup=%s route_prio=%d is_default_route=%s",
                 link.ipv4, link.gateway, link.netmask,
                 link.dns_main[0] ? link.dns_main : "unset",
                 link.dns_backup[0] ? link.dns_backup : "unset",
                 link.route_priority,
                 link.is_default_route ? "yes" : "no");
    } else {
        ESP_LOGW(TAG, "PPP link information snapshot unavailable");
    }

    const size_t heap_before = esp_get_free_heap_size();
    uint32_t dns_elapsed_ms = 0;
    const esp_err_t dns_err =
        network_probe_dns_resolve(NETWORK_PROBE_HOSTNAME, &dns_elapsed_ms);
    ESP_LOGI(TAG, "DNS probe result=%s elapsed_ms=%u",
             esp_err_to_name(dns_err), (unsigned)dns_elapsed_ms);

    uint32_t clock_elapsed_ms = 0;
    esp_err_t clock_err = network_probe_sync_clock(&clock_elapsed_ms);
    const char *clock_method = (clock_err == ESP_OK) ? "SNTP_OR_EXISTING" : "SNTP_FAILED";
    ESP_LOGI(TAG, "Clock/SNTP probe result=%s elapsed_ms=%u",
             esp_err_to_name(clock_err), (unsigned)clock_elapsed_ms);

    if (clock_err != ESP_OK) {
        uint32_t udp_ntp_elapsed_ms = 0;
        ESP_LOGW(TAG, "Starting independent UDP/123 diagnostics after SNTP failure");
        const esp_err_t udp_ntp_err =
            network_probe_ntp_udp_sync(&udp_ntp_elapsed_ms);
        ESP_LOGI(TAG, "Independent UDP NTP result=%s elapsed_ms=%u",
                 esp_err_to_name(udp_ntp_err), (unsigned)udp_ntp_elapsed_ms);
        if (udp_ntp_err == ESP_OK) {
            clock_err = ESP_OK;
            clock_method = "UDP_NTP_FALLBACK";
        }
    }

    uint32_t https_elapsed_ms = 0;
    int http_status = 0;
    const bool https_attempted = (clock_err == ESP_OK);
    esp_err_t https_err = ESP_ERR_INVALID_STATE;
    if (https_attempted) {
        https_err = network_probe_https_get(NETWORK_PROBE_HTTPS_URL,
                                            &https_elapsed_ms, &http_status);
    } else {
        ESP_LOGW(TAG, "HTTPS/TLS probe skipped because the system date is not valid for certificate checks");
    }
    ESP_LOGI(TAG, "HTTPS/TLS probe result=%s status=%d elapsed_ms=%u",
             esp_err_to_name(https_err), http_status, (unsigned)https_elapsed_ms);

    const size_t heap_after = esp_get_free_heap_size();
    const bool ppp_still_ready = network_service_is_ready();
    ESP_LOGI(TAG, "Probe summary dns=%s clock=%s clock_method=%s https_tls=%s ppp_after=%s heap_before=%u heap_after=%u",
             dns_err == ESP_OK ? "PASS" : "FAIL",
             clock_err == ESP_OK ? "VALID" : "INVALID",
             clock_method,
             !https_attempted ? "SKIPPED" : (https_err == ESP_OK ? "PASS" : "FAIL"),
             ppp_still_ready ? "ONLINE" : "OFFLINE",
             (unsigned)heap_before, (unsigned)heap_after);

    if (dns_err != ESP_OK || clock_err != ESP_OK ||
        (https_attempted && https_err != ESP_OK) || !ppp_still_ready) {
        ESP_LOGW(TAG, "One or more network checks did not pass; PPP supervisor remains responsible for reconnect");
    }

    vTaskDelete(NULL);
}

esp_err_t network_probe_start(void)
{
#if !CONFIG_RAVA_ENABLE_NETWORK_PROBE
    ESP_LOGW(TAG, "network probes are disabled by configuration");
    return ESP_ERR_INVALID_STATE;
#else
    portENTER_CRITICAL(&s_probe_mux);
    if (s_task_created) {
        portEXIT_CRITICAL(&s_probe_mux);
        return ESP_OK;
    }
    s_task_created = true;
    portEXIT_CRITICAL(&s_probe_mux);

    if (xTaskCreate(network_probe_task, "rava_network_probe",
                    NETWORK_PROBE_TASK_STACK, NULL,
                    NETWORK_PROBE_TASK_PRIORITY, NULL) != pdPASS) {
        portENTER_CRITICAL(&s_probe_mux);
        s_task_created = false;
        portEXIT_CRITICAL(&s_probe_mux);
        ESP_LOGE(TAG, "could not create network probe task");
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "One-shot DNS and HTTPS/TLS probe task started");
    return ESP_OK;
#endif
}
