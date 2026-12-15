from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]


def test_remote_camera_stream_is_opt_in_and_requires_verified_hardware():
    config = (ROOT / "main" / "Kconfig.projbuild").read_text()
    block = re.search(
        r"config RAVA_ENABLE_CAMERA_STREAM\\b(.*?)(?=\\n\\s*config |\\nendmenu)",
        config,
        re.S,
    )
    assert block is not None
    assert "default n" in block.group(1)
    for gate in (
        "RAVA_ENABLE_CAMERA",
        "RAVA_CAMERA_PINMAP_CONFIRMED",
        "RAVA_ENABLE_CELLULAR",
        "RAVA_MODEM_ELECTRICAL_CONFIRMED",
    ):
        assert gate in block.group(1)


def test_publisher_requires_wss_and_device_activation_and_waits_for_viewer_command():
    source = (
        ROOT / "components" / "camera_stream_service" / "camera_stream_service.c"
    ).read_text()
    assert "strncmp(CONFIG_RAVA_CAMERA_STREAM_URL, \\"wss://\\" , 6)" not in source
    assert 'strncmp(CONFIG_RAVA_CAMERA_STREAM_URL, "wss://", 6)' in source
    assert "esp_crt_bundle_attach" in source
    assert "device_identity_get" in source
    assert "if (err != ESP_OK || !active)" in source
    assert 'strstr(message, "\\"type\\":\\"start\\"")' in source
    assert 'strstr(message, "\\"type\\":\\"stop\\"")' in source
    assert "STREAM_READY_BIT | STREAM_ACTIVE_BIT" in source
    assert "esp_websocket_client_send_bin" in source
    assert "camera_service_release(&frame)" in source


def test_camera_stream_is_registered_after_existing_network_start_without_uart_changes():
    main = (ROOT / "main" / "app_main.c").read_text()
    cmake = (ROOT / "main" / "CMakeLists.txt").read_text()
    stream = (
        ROOT / "components" / "camera_stream_service" / "camera_stream_service.c"
    ).read_text()
    assert "camera_stream_service" in cmake
    assert main.index("network_service_start()") < main.index("camera_stream_service_start()")
    assert "esp_modem" not in stream
    assert "uart_" not in stream
    assert "device_key" not in stream.split("static esp_err_t authenticate_publisher")[0]
