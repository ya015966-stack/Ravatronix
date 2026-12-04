from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def test_pppos_test_profile_owns_uart_exclusively_and_preserves_camera():
    profile = (ROOT / "sdkconfig.pppos-test").read_text()
    assert "CONFIG_RAVA_ENABLE_CELLULAR=y" in profile
    assert "CONFIG_RAVA_ENABLE_NETWORK_PROBE=y" in profile
    assert "CONFIG_MBEDTLS_HAVE_TIME=y" in profile
    assert "CONFIG_MBEDTLS_HAVE_TIME_DATE=y" in profile
    assert "CONFIG_LWIP_SNTP_MAX_SERVERS=2" in profile
    assert "CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED=y" in profile
    assert "CONFIG_RAVA_ENABLE_MODEM_AT_DIAGNOSTIC=n" in profile
    assert 'CONFIG_RAVA_MODEM_APN="RighTel.MNC020.MCC432.GPRS"' in profile


def test_pppos_build_workflow_checks_effective_profile_and_keeps_nvs():
    workflow = (ROOT.parents[1] / ".github" / "workflows" / "build-a7670e-pppos-test.yml").read_text()
    assert "sdkconfig.pppos-test" in workflow
    assert 'CONFIG_RAVA_ENABLE_CELLULAR=y' in workflow
    assert 'CONFIG_RAVA_ENABLE_MODEM_AT_DIAGNOSTIC is not set' in workflow
    assert r'CONFIG_RAVA_MODEM_APN=\"RighTel.MNC020.MCC432.GPRS\"' in workflow
    assert "0x0000 bootloader.bin" in workflow
    assert "0x8000 partition-table.bin" in workflow
    assert "0x10000 ravatronix_firmware.bin" in workflow
    assert "Do not use erase_flash" in workflow
    assert "Ravatronix-ESP32S3-N16R8-A7670E-PPPoS-Test-Flash-Parts" in workflow
