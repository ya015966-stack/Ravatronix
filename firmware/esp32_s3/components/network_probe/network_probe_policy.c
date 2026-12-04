#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "network_probe_policy.h"

bool network_probe_policy_should_start(bool ppp_ready, bool already_running)
{
    return ppp_ready && !already_running;
}

bool network_probe_policy_https_url_is_valid(const char *url)
{
    if (url == NULL || strncmp(url, "https://", 8) != 0) {
        return false;
    }

    /* Reject whitespace, control bytes, and backslashes anywhere in the URL. */
    for (const unsigned char *cursor = (const unsigned char *)url;
         *cursor != '\0'; ++cursor) {
        if (*cursor <= 0x20U || *cursor == 0x7fU || *cursor == '\\') {
            return false;
        }
    }

    const char *authority = url + 8;
    if (*authority == '\0') {
        return false;
    }

    const char *authority_end = authority;
    while (*authority_end != '\0' &&
           *authority_end != '/' &&
           *authority_end != '?' &&
           *authority_end != '#') {
        const unsigned char ch = (unsigned char)*authority_end;
        if (ch <= 0x20U || ch == 0x7fU || ch == '\\' || ch == '@') {
            return false;
        }
        ++authority_end;
    }

    if (authority_end == authority) {
        return false;
    }

    /* Reject an empty explicit port such as https://example.com:/ */
    if (authority_end > authority && authority_end[-1] == ':') {
        return false;
    }

    return true;
}

bool network_probe_policy_http_status_is_success(int status_code)
{
    return status_code >= 200 && status_code < 300;
}

bool network_probe_policy_clock_is_valid(int64_t unix_time_seconds)
{
    /* Reject unset clocks and dates before 2025-01-01 before TLS validation. */
    return unix_time_seconds >= 1735689600LL;
}
