#pragma once

#include <stdbool.h>

bool network_probe_policy_should_start(bool ppp_ready, bool already_running);
bool network_probe_policy_https_url_is_valid(const char *url);
bool network_probe_policy_http_status_is_success(int status_code);
