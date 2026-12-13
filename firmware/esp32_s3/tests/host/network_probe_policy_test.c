#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#if defined(__GNUC__)
#define WEAK_SYMBOL __attribute__((weak))
#else
#define WEAK_SYMBOL
#endif

extern bool network_probe_policy_should_start(bool ppp_ready, bool already_running) WEAK_SYMBOL;
extern bool network_probe_policy_https_url_is_valid(const char *url) WEAK_SYMBOL;
extern bool network_probe_policy_http_status_is_success(int status_code) WEAK_SYMBOL;
extern bool network_probe_policy_clock_is_valid(long long unix_time_seconds) WEAK_SYMBOL;

#define CHECK(expression, message) do { \
    if (!(expression)) { \
        fprintf(stderr, "ASSERTION FAILED: %s\\n", message); \
        return 1; \
    } \
} while (0)

int main(void)
{
    CHECK(network_probe_policy_should_start != NULL,
          "PPP readiness policy implementation is missing");
    CHECK(network_probe_policy_https_url_is_valid != NULL,
          "HTTPS URL validation implementation is missing");
    CHECK(network_probe_policy_http_status_is_success != NULL,
          "HTTP success classification implementation is missing");
    CHECK(network_probe_policy_clock_is_valid != NULL,
          "TLS clock-validity policy implementation is missing");

    CHECK(!network_probe_policy_should_start(false, false),
          "probe must not start before PPP is ready");
    CHECK(!network_probe_policy_should_start(true, true),
          "probe must not start while another probe is running");
    CHECK(network_probe_policy_should_start(true, false),
          "probe should start when PPP is ready and no probe is active");

    CHECK(network_probe_policy_https_url_is_valid("https://example.com/"),
          "valid HTTPS URL should be accepted");
    CHECK(!network_probe_policy_https_url_is_valid("http://example.com/"),
          "plain HTTP must be rejected");
    CHECK(!network_probe_policy_https_url_is_valid("https:///path"),
          "HTTPS URL without a hostname must be rejected");
    CHECK(!network_probe_policy_https_url_is_valid("https://user@example.com/"),
          "URL user-info must be rejected");
    CHECK(!network_probe_policy_https_url_is_valid("https://example.com/a b"),
          "whitespace in URL must be rejected");
    CHECK(!network_probe_policy_https_url_is_valid(NULL),
          "NULL URL must be rejected");

    CHECK(network_probe_policy_http_status_is_success(200),
          "HTTP 200 should be successful");
    CHECK(network_probe_policy_http_status_is_success(204),
          "HTTP 204 should be successful");
    CHECK(!network_probe_policy_http_status_is_success(302),
          "HTTP redirects must not count as a successful probe");
    CHECK(!network_probe_policy_http_status_is_success(404),
          "HTTP client errors must not count as a successful probe");

    CHECK(!network_probe_policy_clock_is_valid(0),
          "unset system time must not be trusted for TLS certificate checks");
    CHECK(!network_probe_policy_clock_is_valid(1735689599LL),
          "time before the configured validity floor must be rejected");
    CHECK(network_probe_policy_clock_is_valid(1735689600LL),
          "time at the configured validity floor should be accepted");
    CHECK(network_probe_policy_clock_is_valid(1760000000LL),
          "current-era system time should be accepted");

    puts("network_probe_policy_test: PASS");
    return 0;
}
