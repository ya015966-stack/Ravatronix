#include <errno.h>
#include <netdb.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lwip/inet.h"
#include "network_probe_internal.h"
#include "network_probe_policy.h"

static const char *TAG = "rava_ntp_udp";

#define NTP_PACKET_SIZE 48U
#define NTP_PORT 123U
#define NTP_TIMEOUT_SECONDS 4
#define NTP_UNIX_EPOCH_DELTA 2208988800ULL
#define NTP_MAX_VALID_UNIX_TIME 4102444800LL /* 2100-01-01 */

static const char *const s_ntp_servers[] = {
    "pool.ntp.org",
    "time.cloudflare.com",
    "time.google.com",
};

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static bool ntp_response_to_unix_time(const uint8_t *packet,
                                      const uint8_t request_cookie[8],
                                      int64_t *unix_seconds,
                                      suseconds_t *microseconds,
                                      uint8_t *stratum_out)
{
    if (packet == NULL || request_cookie == NULL || unix_seconds == NULL ||
        microseconds == NULL || stratum_out == NULL) {
        return false;
    }

    const uint8_t leap = (uint8_t)(packet[0] >> 6);
    const uint8_t version = (uint8_t)((packet[0] >> 3) & 0x07U);
    const uint8_t mode = (uint8_t)(packet[0] & 0x07U);
    const uint8_t stratum = packet[1];

    if (leap == 3U || (version != 3U && version != 4U) ||
        mode != 4U || stratum == 0U || stratum > 15U) {
        return false;
    }

    /* The server must echo the request's transmit timestamp as its origin timestamp. */
    if (memcmp(&packet[24], request_cookie, 8U) != 0) {
        return false;
    }

    const uint32_t ntp_seconds = read_be32(&packet[40]);
    const uint32_t ntp_fraction = read_be32(&packet[44]);
    if (ntp_seconds == 0U) {
        return false;
    }

    const int64_t unix_time = (int64_t)ntp_seconds -
                              (int64_t)NTP_UNIX_EPOCH_DELTA;
    if (!network_probe_policy_clock_is_valid(unix_time) ||
        unix_time > NTP_MAX_VALID_UNIX_TIME) {
        return false;
    }

    *unix_seconds = unix_time;
    *microseconds = (suseconds_t)(((uint64_t)ntp_fraction * 1000000ULL) >> 32);
    *stratum_out = stratum;
    return true;
}

static esp_err_t ntp_query_server(const char *hostname, uint32_t *elapsed_ms)
{
    struct addrinfo hints = {0};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;

    struct addrinfo *addresses = NULL;
    const int64_t dns_started_us = esp_timer_get_time();
    const int gai_result = getaddrinfo(hostname, NULL, &hints, &addresses);
    const uint32_t dns_elapsed_ms =
        (uint32_t)((esp_timer_get_time() - dns_started_us) / 1000LL);

    if (gai_result != 0 || addresses == NULL) {
        ESP_LOGW(TAG, "DNS failed host=%s resolver_result=%d elapsed_ms=%u",
                 hostname, gai_result, (unsigned)dns_elapsed_ms);
        if (addresses != NULL) {
            freeaddrinfo(addresses);
        }
        return ESP_ERR_NOT_FOUND;
    }

    const struct sockaddr_in *resolved =
        (const struct sockaddr_in *)addresses->ai_addr;
    char address_text[INET_ADDRSTRLEN] = {0};
    (void)inet_ntop(AF_INET, &resolved->sin_addr, address_text,
                    sizeof(address_text));
    ESP_LOGI(TAG, "DNS resolved host=%s address=%s elapsed_ms=%u",
             hostname, address_text, (unsigned)dns_elapsed_ms);

    struct sockaddr_in destination = *resolved;
    destination.sin_port = htons(NTP_PORT);

    const int socket_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_fd < 0) {
        const int socket_errno = errno;
        ESP_LOGW(TAG, "UDP socket creation failed host=%s errno=%d (%s)",
                 hostname, socket_errno, strerror(socket_errno));
        freeaddrinfo(addresses);
        return ESP_FAIL;
    }

    const struct timeval timeout = {
        .tv_sec = NTP_TIMEOUT_SECONDS,
        .tv_usec = 0,
    };
    if (setsockopt(socket_fd, SOL_SOCKET, SO_RCVTIMEO,
                   &timeout, sizeof(timeout)) != 0) {
        const int option_errno = errno;
        ESP_LOGW(TAG, "UDP receive timeout setup failed errno=%d (%s)",
                 option_errno, strerror(option_errno));
        close(socket_fd);
        freeaddrinfo(addresses);
        return ESP_FAIL;
    }

    uint8_t request[NTP_PACKET_SIZE] = {0};
    uint8_t response[NTP_PACKET_SIZE] = {0};
    request[0] = 0x23U; /* LI=0, VN=4, client mode. */

    /* A monotonic nonce is used only for the NTP originate-timestamp correlation. */
    const uint64_t cookie = (uint64_t)esp_timer_get_time();
    for (unsigned i = 0; i < 8U; ++i) {
        request[40U + i] = (uint8_t)(cookie >> (56U - (i * 8U)));
    }

    const int64_t request_started_us = esp_timer_get_time();
    const ssize_t sent = sendto(socket_fd, request, sizeof(request), 0,
                                (const struct sockaddr *)&destination,
                                sizeof(destination));
    if (sent != (ssize_t)sizeof(request)) {
        const int send_errno = errno;
        ESP_LOGW(TAG, "UDP/123 send failed host=%s sent=%d errno=%d (%s)",
                 hostname, (int)sent, send_errno, strerror(send_errno));
        close(socket_fd);
        freeaddrinfo(addresses);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "UDP/123 request sent host=%s destination=%s:%u bytes=%u",
             hostname, address_text, (unsigned)NTP_PORT,
             (unsigned)sizeof(request));

    /*
     * Record the source address/port lwIP selected after sendto(). This lets
     * the field log distinguish PPP route selection from a remote UDP/123
     * response-path timeout without changing the socket's routing behavior.
     */
    struct sockaddr_in local_endpoint = {0};
    socklen_t local_endpoint_length = sizeof(local_endpoint);
    if (getsockname(socket_fd, (struct sockaddr *)&local_endpoint,
                    &local_endpoint_length) == 0) {
        char local_address_text[INET_ADDRSTRLEN] = {0};
        if (inet_ntop(AF_INET, &local_endpoint.sin_addr, local_address_text,
                      sizeof(local_address_text)) != NULL) {
            ESP_LOGI(TAG, "UDP socket local endpoint=%s:%u",
                     local_address_text, (unsigned)ntohs(local_endpoint.sin_port));
        } else {
            ESP_LOGW(TAG, "UDP socket local endpoint address formatting failed");
        }
    } else {
        const int local_errno = errno;
        ESP_LOGW(TAG, "UDP socket local endpoint unavailable errno=%d (%s)",
                 local_errno, strerror(local_errno));
    }

    struct sockaddr_in source = {0};
    socklen_t source_length = sizeof(source);
    const ssize_t received = recvfrom(socket_fd, response, sizeof(response), 0,
                                      (struct sockaddr *)&source,
                                      &source_length);
    const int receive_errno = (received < 0) ? errno : 0;
    const uint32_t round_trip_ms =
        (uint32_t)((esp_timer_get_time() - request_started_us) / 1000LL);

    close(socket_fd);
    freeaddrinfo(addresses);
    *elapsed_ms += round_trip_ms;

    if (received < 0) {
        ESP_LOGW(TAG, "UDP/123 receive failed host=%s elapsed_ms=%u errno=%d (%s)",
                 hostname, (unsigned)round_trip_ms, receive_errno,
                 strerror(receive_errno));
        return (receive_errno == EAGAIN || receive_errno == EWOULDBLOCK)
                   ? ESP_ERR_TIMEOUT : ESP_FAIL;
    }

    if (received != (ssize_t)NTP_PACKET_SIZE ||
        source.sin_port != htons(NTP_PORT) ||
        source.sin_addr.s_addr != destination.sin_addr.s_addr) {
        ESP_LOGW(TAG, "UDP response rejected host=%s bytes=%d source_port=%u",
                 hostname, (int)received, (unsigned)ntohs(source.sin_port));
        return ESP_ERR_INVALID_RESPONSE;
    }

    int64_t unix_seconds = 0;
    suseconds_t microseconds = 0;
    uint8_t stratum = 0;
    if (!ntp_response_to_unix_time(response, &request[40], &unix_seconds,
                                   &microseconds, &stratum)) {
        ESP_LOGW(TAG, "NTP packet rejected host=%s (mode/version/stratum/origin/time validation)",
                 hostname);
        return ESP_ERR_INVALID_RESPONSE;
    }

    const struct timeval new_time = {
        .tv_sec = (time_t)unix_seconds,
        .tv_usec = microseconds,
    };
    if (settimeofday(&new_time, NULL) != 0) {
        const int time_errno = errno;
        ESP_LOGW(TAG, "settimeofday failed host=%s errno=%d (%s)",
                 hostname, time_errno, strerror(time_errno));
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "UDP NTP synchronized host=%s address=%s stratum=%u rtt_ms=%u unix_time=%lld",
             hostname, address_text, (unsigned)stratum,
             (unsigned)round_trip_ms, (long long)unix_seconds);
    return ESP_OK;
}

esp_err_t network_probe_ntp_udp_sync(uint32_t *elapsed_ms)
{
    if (elapsed_ms == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *elapsed_ms = 0;

    for (size_t i = 0; i < (sizeof(s_ntp_servers) / sizeof(s_ntp_servers[0])); ++i) {
        const esp_err_t err = ntp_query_server(s_ntp_servers[i], elapsed_ms);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "NTP server attempt failed host=%s result=%s",
                 s_ntp_servers[i], esp_err_to_name(err));
    }

    ESP_LOGW(TAG, "All independent UDP/123 NTP probes failed");
    return ESP_ERR_TIMEOUT;
}
