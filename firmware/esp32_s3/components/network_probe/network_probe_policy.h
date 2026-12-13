#pragma once

#include <stdbool.h>
#include <stdint.h>

bool network_probe_policy_should_start(bool ppp_ready, bool already_running);
bool network_probe_policy_https_url_is_valid(const char *url);
bool network_probe_policy_http_status_is_success(int status_code);
bool network_probe_policy_clock_is_valid(int64_t unix_time_seconds);
