#include "network_service_policy.h"

bool rava_network_policy_sim_requires_retry(bool query_succeeded, bool sim_ready)
{
    return !query_succeeded || !sim_ready;
}

bool rava_network_policy_registration_is_accepted(int registration_state)
{
    return registration_state == 1 || registration_state == 5;
}

bool rava_network_policy_registration_result_is_accepted(bool query_succeeded, int registration_state)
{
    return query_succeeded && rava_network_policy_registration_is_accepted(registration_state);
}

bool rava_network_policy_registration_polling_allowed(int64_t now_us, int64_t deadline_us)
{
    return now_us < deadline_us;
}

bool rava_network_policy_requires_command_recovery(bool ppp_mode_may_be_active)
{
    return ppp_mode_may_be_active;
}

network_service_state_t rava_network_policy_on_ppp_event(rava_ppp_policy_event_t event)
{
    switch (event) {
    case RAVA_PPP_POLICY_GOT_IP:
        return NETWORK_SERVICE_ONLINE;
    case RAVA_PPP_POLICY_LOST_IP:
    case RAVA_PPP_POLICY_ERROR:
        return NETWORK_SERVICE_CONNECTING;
    default:
        return NETWORK_SERVICE_FAILED;
    }
}

uint32_t rava_network_policy_next_backoff(uint32_t current_ms,
                                          uint32_t minimum_ms,
                                          uint32_t maximum_ms)
{
    if (minimum_ms == 0 || maximum_ms < minimum_ms) {
        return 0;
    }
    if (current_ms < minimum_ms) {
        current_ms = minimum_ms;
    }
    if (current_ms >= maximum_ms || current_ms > maximum_ms / 2U) {
        return maximum_ms;
    }
    return current_ms * 2U;
}
