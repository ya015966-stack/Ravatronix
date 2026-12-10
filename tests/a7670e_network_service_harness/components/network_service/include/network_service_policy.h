#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    NETWORK_SERVICE_STOPPED = 0,
    NETWORK_SERVICE_STARTING,
    NETWORK_SERVICE_CHECKING_SIM,
    NETWORK_SERVICE_WAITING_FOR_NETWORK,
    NETWORK_SERVICE_CONNECTING,
    NETWORK_SERVICE_ONLINE,
    NETWORK_SERVICE_FAILED
} network_service_state_t;

typedef enum {
    RAVA_PPP_POLICY_GOT_IP = 0,
    RAVA_PPP_POLICY_LOST_IP,
    RAVA_PPP_POLICY_ERROR
} rava_ppp_policy_event_t;

/* A failed SIM query and a successful query reporting not-ready both retry. */
bool rava_network_policy_sim_requires_retry(bool query_succeeded, bool sim_ready);

/* Only 1 (home) and 5 (roaming) are accepted as registered. */
bool rava_network_policy_registration_is_accepted(int registration_state);
bool rava_network_policy_registration_result_is_accepted(bool query_succeeded, int registration_state);
bool rava_network_policy_registration_polling_allowed(int64_t now_us, int64_t deadline_us);

/* If a PPP attempt may have entered data mode, recover COMMAND before AT. */
bool rava_network_policy_requires_command_recovery(bool ppp_mode_may_be_active);

network_service_state_t rava_network_policy_on_ppp_event(rava_ppp_policy_event_t event);

/* Saturating exponential retry delay. */
uint32_t rava_network_policy_next_backoff(uint32_t current_ms,
                                          uint32_t minimum_ms,
                                          uint32_t maximum_ms);
