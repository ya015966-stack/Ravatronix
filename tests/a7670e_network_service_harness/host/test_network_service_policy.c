#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "../components/network_service/include/network_service_policy.h"

static void test_sim_readiness_retry(void)
{
    assert(rava_network_policy_sim_requires_retry(false, false));
    assert(rava_network_policy_sim_requires_retry(true, false));
    assert(!rava_network_policy_sim_requires_retry(true, true));
    assert(rava_network_policy_sim_requires_retry(false, true));
}

static void test_registration_acceptance(void)
{
    assert(rava_network_policy_registration_is_accepted(1));
    assert(rava_network_policy_registration_is_accepted(5));
    assert(!rava_network_policy_registration_is_accepted(0));
    assert(!rava_network_policy_registration_is_accepted(2));
    assert(!rava_network_policy_registration_is_accepted(3));
    assert(!rava_network_policy_registration_is_accepted(4));
    assert(!rava_network_policy_registration_is_accepted(-1));
    assert(rava_network_policy_registration_result_is_accepted(true, 1));
    assert(rava_network_policy_registration_result_is_accepted(true, 5));
    assert(!rava_network_policy_registration_result_is_accepted(false, 1));
    assert(!rava_network_policy_registration_result_is_accepted(true, 2));
    assert(!rava_network_policy_registration_polling_allowed(99, 100));
    assert(!rava_network_policy_registration_polling_allowed(100, 100));
    assert(rava_network_policy_registration_polling_allowed(99, 101));
}

static void test_command_mode_recovery_gate(void)
{
    assert(!rava_network_policy_requires_command_recovery(false));
    assert(rava_network_policy_requires_command_recovery(true));
}

static void test_ppp_state_transitions(void)
{
    assert(rava_network_policy_on_ppp_event(RAVA_PPP_POLICY_GOT_IP) ==
           NETWORK_SERVICE_ONLINE);
    assert(rava_network_policy_on_ppp_event(RAVA_PPP_POLICY_LOST_IP) ==
           NETWORK_SERVICE_CONNECTING);
    assert(rava_network_policy_on_ppp_event(RAVA_PPP_POLICY_ERROR) ==
           NETWORK_SERVICE_CONNECTING);
    assert(rava_network_policy_on_ppp_event((rava_ppp_policy_event_t)99) ==
           NETWORK_SERVICE_FAILED);
}

static void test_retry_backoff(void)
{
    assert(rava_network_policy_next_backoff(0, 5000, 60000) == 5000);
    assert(rava_network_policy_next_backoff(5000, 5000, 60000) == 10000);
    assert(rava_network_policy_next_backoff(10000, 5000, 60000) == 20000);
    assert(rava_network_policy_next_backoff(30000, 5000, 60000) == 60000);
    assert(rava_network_policy_next_backoff(60000, 5000, 60000) == 60000);
    assert(rava_network_policy_next_backoff(0, 0, 60000) == 0);
    assert(rava_network_policy_next_backoff(1, 5000, 1000) == 0);
}

int main(void)
{
    test_sim_readiness_retry();
    test_registration_acceptance();
    test_command_mode_recovery_gate();
    test_ppp_state_transitions();
    test_retry_backoff();
    puts("A7670E_NETWORK_POLICY_TESTS=PASS");
    return 0;
}
