from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def test_udp_ntp_diagnostic_contract_is_present():
    source = (ROOT / "components" / "network_probe" / "ntp_probe.c").read_text()
    runner = (ROOT / "components" / "network_probe" / "network_probe.c").read_text()

    # Each candidate must be resolved separately and queried over UDP/123.
    for hostname in ("pool.ntp.org", "time.cloudflare.com", "time.google.com"):
        assert f'"{hostname}"' in source
    assert "SOCK_DGRAM" in source
    assert "htons(NTP_PORT)" in source
    assert "SO_RCVTIMEO" in source

    # Capture the actual local endpoint selected by lwIP for the PPP route.
    assert "getsockname(socket_fd" in source
    assert "UDP socket local endpoint=" in source

    # Reject unrelated/invalid datagrams before accepting a clock update.
    assert "memcmp(&packet[24], request_cookie, 8U)" in source
    assert "mode != 4U" in source
    assert "stratum == 0U || stratum > 15U" in source
    assert "settimeofday(&new_time, NULL)" in source
    assert "network_probe_policy_clock_is_valid(unix_time)" in source

    # UDP fallback is only attempted after SNTP fails; TLS remains date-gated.
    assert "Starting independent UDP/123 diagnostics after SNTP failure" in runner
    assert "const bool https_attempted = (clock_err == ESP_OK)" in runner
