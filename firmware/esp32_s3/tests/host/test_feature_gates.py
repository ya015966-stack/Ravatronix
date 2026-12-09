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


def test_camera_and_confirmed_audio_are_enabled_while_cellular_transport_stays_gated():
    defaults = (ROOT / "sdkconfig.defaults").read_text()
    assert "CONFIG_RAVA_ENABLE_CAMERA=y" in defaults
    assert "CONFIG_RAVA_CAMERA_PINMAP_CONFIRMED=y" in defaults
    assert "CONFIG_RAVA_ENABLE_AUDIO=y" in defaults
    assert "CONFIG_RAVA_AUDIO_WIRING_CONFIRMED=y" in defaults
    assert "CONFIG_RAVA_MIC_FORMAT_CONFIRMED=y" in defaults
    assert "CONFIG_RAVA_ENABLE_CELLULAR=n" in defaults


def test_managed_dependencies_are_declared_in_their_component_manifests():
    main_manifest = (ROOT / "main" / "idf_component.yml").read_text()
    camera_manifest = (ROOT / "components" / "camera_service" / "idf_component.yml").read_text()
    network_manifest = (ROOT / "components" / "network_service" / "idf_component.yml").read_text()
    assert 'idf: ">=5.3.2,<5.4.0"' in main_manifest
    assert 'espressif/esp32-camera: "2.1.9"' in camera_manifest
    assert 'espressif/esp_modem: "1.4.0"' in network_manifest
    assert not (ROOT / "idf_component.yml").exists()



def test_modem_stage_profile_builds_cellular_path_without_opening_hardware_gate():
    defaults = (ROOT / "sdkconfig.defaults.modem_stage").read_text()
    assert "CONFIG_LWIP_PPP_SUPPORT=y" in defaults
    assert "CONFIG_RAVA_ENABLE_CELLULAR=y" in defaults
    assert "# CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED is not set" in defaults
    assert 'CONFIG_RAVA_MODEM_APN=""' in defaults
    assert "# CONFIG_RAVA_ENABLE_CAMERA is not set" in defaults
    assert "# CONFIG_RAVA_ENABLE_AUDIO is not set" in defaults


def test_modem_stage_workflow_uses_dedicated_safe_profile():
    workflow = (ROOT.parents[1] / ".github" / "workflows" / "build-ravatronix-firmware.yml").read_text()
    assert 'SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.modem_stage"' in workflow
    assert 'grep "^CONFIG_RAVA_ENABLE_CELLULAR=y$" sdkconfig' in workflow
    assert 'grep "^# CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED is not set$" sdkconfig' in workflow


def test_firmware_workflow_has_no_trailing_duplicate_steps():
    workflow = (ROOT.parents[1] / ".github" / "workflows" / "build-ravatronix-firmware.yml").read_text()
    assert workflow.rstrip().endswith("exit 1")
    assert workflow.count("name: Upload test and build reports") == 1
    assert workflow.count("name: Upload firmware binary") == 1


def test_modem_transport_compiles_but_runtime_startup_is_electrically_gated():
    source = (ROOT / "components/network_service/network_service.c").read_text()
    assert "#if CONFIG_RAVA_ENABLE_CELLULAR" in source
    assert "esp_modem_new(&dte, &dce_cfg, s_ppp_netif)" in source
    assert '#include "esp_netif_defaults.h"' in source
    assert "#ifndef CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED" in source
    assert "#define CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED 0" in source
    assert "if (!CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED)" in source
    gate = source.index("if (!CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED)")
    modem_create = source.index("esp_modem_new(&dte, &dce_cfg, s_ppp_netif)")
    assert gate < modem_create


def test_firmware_builds_are_serialized_per_branch():
    workflow = (ROOT.parents[1] / ".github" / "workflows" / "build-ravatronix-firmware.yml").read_text()
    assert "group: ravatronix-firmware-${{ github.ref }}" in workflow
    assert "cancel-in-progress: true" in workflow


def test_failed_ppp_mode_transition_destroys_uncommitted_dce_and_allows_retry():
    source = (ROOT / "components/network_service/network_service.c").read_text()
    create = source.index("esp_modem_new(&dte, &dce_cfg, s_ppp_netif)")
    transition = source.index("esp_modem_set_mode(dce, ESP_MODEM_MODE_DATA)", create)
    destroy = source.index("esp_modem_destroy(dce)", transition)
    publish = source.index("s_dce = dce", transition)
    failure_path = source.index("goto startup_failed;", transition)
    rollback = source.index("startup_failed:", publish)
    assert transition < destroy < failure_path < publish < rollback



def test_network_start_rolls_back_every_owned_resource_after_partial_initialization():
    source = (ROOT / "components/network_service/network_service.c").read_text()
    assert "static void rollback_startup_resources(void)" in source
    assert "esp_event_handler_unregister(IP_EVENT, ESP_EVENT_ANY_ID, on_ip_event)" in source
    assert "esp_netif_destroy(s_ppp_netif)" in source
    assert "vEventGroupDelete(s_events)" in source
    assert source.count("goto startup_failed;") >= 3
    assert "startup_failed:" in source
