from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def test_telemetry_checks_http_response_headers_and_flushes_response():
    source = (ROOT / "components/telemetry_client/telemetry_client.c").read_text()
    assert "const int64_t header_result = esp_http_client_fetch_headers(client);" in source
    assert "if (header_result < 0)" in source
    assert "ESP_ERR_HTTP_FETCH_HEADER" in source
    assert "esp_http_client_flush_response(client, &discarded_len)" in source
    assert "if (connection_open)" in source
    assert "(void)esp_http_client_fetch_headers" not in source


def test_telemetry_does_not_log_or_persist_device_credentials():
    source = (ROOT / "components/telemetry_client/telemetry_client.c").read_text()
    header = (ROOT / "components/telemetry_client/include/telemetry_client.h").read_text()
    assert "ESP_LOG" not in source
    assert "nvs_" not in source
    assert "device_key" in header
