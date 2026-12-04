from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
KCONFIG = ROOT / "main" / "Kconfig.projbuild"


def test_project_kconfig_is_discovered_from_main_directory():
    assert KCONFIG.is_file(), "ESP-IDF project options must live in main/Kconfig.projbuild"
    assert not (ROOT / "Kconfig.projbuild").exists(), (
        "root-level Kconfig.projbuild is not discovered for this project layout"
    )


def test_kconfig_safety_gates_default_to_closed():
    config = KCONFIG.read_text()
    for option in (
        "RAVA_ENABLE_CAMERA",
        "RAVA_CAMERA_PINMAP_CONFIRMED",
        "RAVA_ENABLE_AUDIO",
        "RAVA_AUDIO_WIRING_CONFIRMED",
        "RAVA_MIC_FORMAT_CONFIRMED",
        "RAVA_ENABLE_CELLULAR",
        "RAVA_MODEM_ELECTRICAL_CONFIRMED",
    ):
        block = re.search(
            rf"config {option}\b(.*?)(?=\n\s*config |\nendmenu)",
            config,
            re.S,
        )
        assert block is not None, f"missing safety gate: {option}"
        assert re.search(r"\bdefault n\b", block.group(1)), option


def test_apn_is_not_assumed_for_an_unconfirmed_sim_operator():
    config = KCONFIG.read_text()
    block = re.search(r'config RAVA_MODEM_APN\b(.*?)(?=\n\s*config |\nendmenu)', config, re.S)
    assert block is not None
    assert re.search(r'default ""', block.group(1))


def test_known_good_camera_boot_stays_enabled_but_unverified_services_stay_off():
    defaults = (ROOT / "sdkconfig.defaults").read_text()
    board = (ROOT / "components" / "board_config" / "include" / "board_config.h").read_text()
    smoke = (ROOT.parents[1] / "docs" / "hardware-validation" / "2026-12-02-esp32s3-ov3660-smoke-test.md").read_text()

    assert "CONFIG_RAVA_ENABLE_CAMERA=y" in defaults
    assert "CONFIG_RAVA_CAMERA_PINMAP_CONFIRMED=y" in defaults
    assert "CONFIG_RAVA_CAMERA_STRESS_TEST=y" not in defaults
    assert "CONFIG_RAVA_ENABLE_AUDIO=n" in defaults
    assert "CONFIG_RAVA_ENABLE_CELLULAR=n" in defaults
    assert "initial OV3660 physical-board smoke test" in board
    assert "7,127 bytes" in smoke
    assert "640 × 480" in smoke


def test_managed_dependencies_are_declared_in_their_component_manifests():
    main_manifest = (ROOT / "main" / "idf_component.yml").read_text()
    camera_manifest = (ROOT / "components" / "camera_service" / "idf_component.yml").read_text()
    network_manifest = (ROOT / "components" / "network_service" / "idf_component.yml").read_text()
    assert 'idf: ">=5.3.2,<5.4.0"' in main_manifest
    assert 'espressif/esp32-camera: "2.1.9"' in camera_manifest
    assert 'espressif/esp_modem: "2.0.2"' in network_manifest
    assert not (ROOT / "idf_component.yml").exists()



def test_cellular_ci_profile_compiles_gated_code_without_changing_flash_defaults():
    normal_defaults = (ROOT / "sdkconfig.defaults").read_text()
    ci_defaults = (ROOT / "sdkconfig.ci-cellular").read_text()
    workflow = (ROOT.parents[1] / ".github" / "workflows" / "compile-cellular-ci.yml").read_text()

    assert "CONFIG_RAVA_ENABLE_CELLULAR=n" in normal_defaults
    assert "CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED" not in normal_defaults
    assert "CONFIG_RAVA_ENABLE_CELLULAR=y" in ci_defaults
    assert "CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED=y" in ci_defaults
    assert 'CONFIG_RAVA_MODEM_APN="rightel"' in ci_defaults
    assert "sdkconfig.ci-cellular" in workflow
    assert "idf.py -B build-cellular-ci" in workflow
    assert " reconfigure" in workflow
    assert " build\n" in workflow
    assert "upload-artifact" not in workflow


NETWORK_SERVICE_SOURCE = (
    ROOT / "components" / "network_service" / "network_service.c"
)


def test_cellular_supervisor_recovers_after_ppp_loss_and_uses_wall_clock_deadline():
    source = NETWORK_SERVICE_SOURCE.read_text()
    assert "static void modem_supervisor_task" in source
    assert re.search(r"#define\s+PPP_LOST_BIT\s+BIT1", source)
    assert "ESP_MODEM_MODE_COMMAND" in source
    assert "esp_timer_get_time()" in source
    assert "PPP_LOST_BIT" in source
    assert "volatile network_service_state_t" not in source
    assert "portENTER_CRITICAL(&s_state_mux)" in source
    assert "portEXIT_CRITICAL(&s_state_mux)" in source


def test_cellular_startup_cleanup_releases_resources_in_dependency_order():
    source = NETWORK_SERVICE_SOURCE.read_text()
    match = re.search(
        r"static void cleanup_resources\(void\)\s*\{(.*?)\n\}",
        source,
        re.S,
    )
    assert match is not None, "partial startup failures must have one cleanup path"
    cleanup = match.group(1)
    unregister_ip = cleanup.index("esp_event_handler_unregister(IP_EVENT")
    unregister_ppp = cleanup.index("esp_event_handler_unregister(NETIF_PPP_STATUS")
    destroy_dce = cleanup.index("esp_modem_destroy(s_dce)")
    destroy_netif = cleanup.index("esp_netif_destroy(s_ppp_netif)")
    delete_events = cleanup.index("vEventGroupDelete(s_events)")
    assert unregister_ip < destroy_dce < destroy_netif < delete_events
    assert unregister_ppp < destroy_dce


def test_modem_apn_help_matches_confirmed_project_default():
    config = KCONFIG.read_text()
    block = re.search(r'config RAVA_MODEM_APN\b(.*?)(?=\n\s*config |\nendmenu)', config, re.S)
    assert block is not None
    assert "confirmed by the SIM operator" in block.group(1)
    assert "rightel" in block.group(1)


def test_ppp_recovery_uses_bounded_exponential_retry_backoff():
    source = NETWORK_SERVICE_SOURCE.read_text()
    assert "#define MODEM_MAX_RETRY_DELAY_MS 60000" in source
    assert "static void retry_backoff_wait(uint32_t *delay_ms)" in source
    assert "retry_backoff_wait(&retry_delay_ms)" in source
    assert "retry_delay_ms = MODEM_RETRY_DELAY_MS" in source


def test_ppp_recovery_falls_back_through_undefined_and_detect_modes():
    source = NETWORK_SERVICE_SOURCE.read_text()
    assert "esp_modem_set_mode(s_dce, ESP_MODEM_MODE_UNDEF)" in source
    assert "esp_modem_set_mode(s_dce, ESP_MODEM_MODE_DETECT)" in source


def test_ppp_detect_recovery_confirms_command_mode_before_at_preflight():
    source = NETWORK_SERVICE_SOURCE.read_text()
    detect = source.index("esp_modem_set_mode(s_dce, ESP_MODEM_MODE_DETECT)")
    mode_check = source.index("esp_modem_get_mode(s_dce)", detect)
    command_fallback = source.index("esp_modem_set_mode(s_dce, ESP_MODEM_MODE_COMMAND)", mode_check)
    assert detect < mode_check < command_fallback
    assert "if (detected_mode == ESP_MODEM_MODE_DATA)" in source


def test_network_diagnostics_expose_ppp_ipv4_and_dns_without_opening_safety_gates():
    header = (
        ROOT / "components" / "network_service" / "include" / "network_service.h"
    ).read_text()
    source = NETWORK_SERVICE_SOURCE.read_text()
    defaults = (ROOT / "sdkconfig.defaults").read_text()

    assert "network_service_get_link_info" in header
    assert "ipv4" in header and "dns_main" in header and "dns_backup" in header
    assert "esp_netif_get_ip_info" in source
    assert "esp_netif_get_dns_info" in source
    assert "CONFIG_RAVA_ENABLE_CELLULAR=n" in defaults


def test_backend_upload_rejects_non_success_http_status():
    source = (
        ROOT / "components" / "backend_client" / "backend_client.c"
    ).read_text()
    assert "*http_status = esp_http_client_get_status_code(client);" in source
    assert "if (*http_status < 200 || *http_status >= 300)" in source
    assert "err = ESP_FAIL;" in source


def test_backend_upload_handles_partial_http_body_writes():
    source = (
        ROOT / "components" / "backend_client" / "backend_client.c"
    ).read_text()
    assert "size_t total_written = 0;" in source
    assert "while (total_written < frame->length)" in source
    assert "esp_http_client_write(" in source



def test_ppp_error_status_events_wake_supervisor_for_recovery():
    source = NETWORK_SERVICE_SOURCE.read_text()
    callback = re.search(
        r"static void on_ppp_changed\([^;]*int32_t id,\s*void \*data\)\s*\{(.*?)\n\}",
        source,
        re.S,
    )
    assert callback is not None
    body = callback.group(1)
    assert "id < NETIF_PP_PHASE_OFFSET" in body
    assert "id != NETIF_PPP_ERRORNONE" in body
    assert "xEventGroupClearBits(s_events, PPP_READY_BIT)" in body
    assert "xEventGroupSetBits(s_events, PPP_LOST_BIT)" in body



def test_normal_build_publishes_separate_nvs_preserving_flash_parts():
    workflow = (ROOT.parents[1] / ".github" / "workflows" / "build-ravatronix-firmware.yml").read_text()
    packager = ROOT / "tools" / "package_flash_parts.py"
    assert packager.is_file()
    assert "Ravatronix-ESP32S3-N16R8-Flash-Parts" in workflow
    assert "path: firmware/esp32_s3/build/flash-parts/" in workflow
    assert "tools/package_flash_parts.py --build-dir build" in workflow
    source = packager.read_text()
    assert "bootloader.bin" in source
    assert "partition-table.bin" in source
    assert "ravatronix_firmware.bin" in source
    assert "0x8000  partition-table.bin" in source
    assert "0x10000 ravatronix_firmware.bin" in source
    assert "Do not use erase_flash or full-chip erase." in source



def test_modem_at_diagnostic_keeps_uart_open_and_enters_interactive_passthrough():
    source = (
        ROOT / "components" / "modem_at_diagnostic" / "modem_at_diagnostic.c"
    ).read_text()
    header = (
        ROOT / "components" / "modem_at_diagnostic" / "include" / "modem_at_diagnostic.h"
    ).read_text()

    assert "modem_at_passthrough_start" in source
    assert "xTaskCreate" in source
    assert "getchar()" in source
    assert "uart_read_bytes" in source
    assert "uart_write_bytes" in source
    assert "uart_driver_delete" not in source
    assert "modem_at_passthrough_start" in header


def test_modem_at_diagnostic_retries_initial_at_without_disabling_passthrough():
    source = (
        ROOT / "components" / "modem_at_diagnostic" / "modem_at_diagnostic.c"
    ).read_text()
    assert "MODEM_AT_STARTUP_DELAY_MS" in source
    assert "MODEM_AT_MAX_AT_ATTEMPTS" in source
    assert "AT passthrough remains available" in source
    assert "CONFIG_RAVA_ENABLE_CELLULAR" not in source
