# Hardware-matched firmware research — batch 3

**Review date:** 2026-12-10  
**Project baseline:** ESP32-S3-N16R8, ESP-IDF 5.3.2, 8 MB OPI PSRAM, OV3660 (PID 0x3660), A7670E on UART, current PPP path already demonstrated working in Ravatronix logs.  
**Status:** Reviewed — diagnostic and architecture references; no code imported, built, flashed, or tested on the physical Ravatronix board.

## Executive findings

This batch adds three useful points to the engineering record:

1. Espressif's current `esp32-camera` repository still lists ESP32-S3 and OV3660 support, but recent OV3660 reports expose distinct JPEG/PSRAM failure modes. They must not be collapsed into one root cause.
2. An upstream OV3660 + PSRAM-DMA report documents a JPEG end-marker scan-window defect on ESP-IDF 5.4.2 / camera v2.1.7 and provides a candidate patch. This is relevant to future controlled diagnostics, but **does not explain Ravatronix's current `NO-SOI` log directly**: that report is `NO-EOI`, with valid SOI at offset zero, while Ravatronix previously logged PSRAM DMA disabled.
3. The Waveshare ESP32-S3-A7670E-4G documentation independently confirms USB and serial PPP paths, but its USB/TinyUSB example is not a reason to replace Ravatronix's working UART PPP transport.

No exact Indian- or Iranian-origin repository with the complete Ravatronix combination (ESP32-S3-N16R8 + OV3660 + A7670E + ESP-IDF 5.x PPP) was verified in this search batch. Repository owner names or usernames are not reliable evidence of nationality.

## 1. Official Espressif camera driver

Source: https://github.com/espressif/esp32-camera

The upstream driver lists ESP32-S3 and OV3660 among supported SoCs/sensors. This confirms nominal driver-family support, not that every camera carrier pinout, PSRAM mode, sensor revision, or ESP-IDF combination is validated. The repository should remain the primary upstream reference for the current camera component and issue tracker.

**Ravatronix relevance:** keep the currently pinned component/version and configuration recorded before changing anything. Do not update the driver merely because a newer release exists; reproduce the same capture test against a separately built candidate first.

## 2. OV3660 JPEG/PSRAM incident reports — distinct symptoms

### 2.1 Issue #853 — NO-EOI with PSRAM DMA

Source: https://github.com/espressif/esp32-camera/issues/853  
Reported environment: ESP32-S3, 8 MB octal PSRAM, OV3660, ESP-IDF 5.4.2, esp32-camera v2.1.7, JPEG and PSRAM DMA enabled.

The report describes valid JPEG payloads being rejected because the driver's PSRAM-DMA path inspected only a narrow tail window for the JPEG EOI marker. The OV3660 padded the DMA buffer with zeros after the EOI marker, placing the marker outside that window. The report's full-buffer diagnostic found the EOI marker earlier in the buffer, and a proposed patch changes the search to inspect the written frame range.

Candidate patch linked from the issue: https://github.com/JohannYellow/esp32-camera/commit/235b62383b9684d062f3a50779659094f00a7e68

**Important distinction:** this is a `NO-EOI` report, not a `NO-SOI` report. The issue author explicitly reports a valid JPEG start marker at offset zero. Ravatronix's recorded logs showed `NO-SOI - JPEG start marker missing` and `PSRAM DMA mode disabled`. Therefore this patch is **not a diagnosis or direct fix** for the current Ravatronix symptom. Keep it as a narrowly scoped test candidate only if the actual Ravatronix camera configuration later enables PSRAM DMA and produces the matching `NO-EOI` symptom. Do not cherry-pick blindly.

### 2.2 Issue #857 — concatenated JPEG frames and FB-OVF

Source: https://github.com/espressif/esp32-camera/issues/857  
Reported environment: OV3660 on XIAO ESP32S3 Sense, ESP-IDF 5.5.2, esp32-camera 1.3.1.

The report describes occasional frame buffers containing multiple concatenated JPEG images, followed by `FB-OVF` and unusually long capture calls. It reports that the symptom persisted across multiple tested frame sizes and several camera settings, and that enabling PSRAM DMA caused a different `NO-EOI` failure in that test environment. In the issue discussion, an Espressif maintainer attributed that particular XIAO board's behavior mainly to overheating and missed VSYNC events; that is a board-specific diagnosis, not a general OV3660 rule.

**Ravatronix relevance:** useful diagnostic precedent because Ravatronix has previously logged `FB-OVF`. It is not proof of the same defect: board, driver version, IDF version, camera setup, and observed sequence differ. Preserve raw JPEG bytes and count SOI/EOI markers in a diagnostic build before attributing the issue to sensor timing, PSRAM, or the driver.

### 2.3 Diagnostic interpretation for Ravatronix

Treat these as three separate classes:

- `NO-SOI`: start marker absent where the driver expects it; investigate capture start, synchronization, buffer contents/cache visibility, pin mapping and the exact driver path.
- `NO-EOI`: start exists but the expected end marker was not found; the issue #853 scan-window/padding case may be relevant only when its configuration and symptom match.
- `FB-OVF` / merged frames: buffer accumulation/overflow or frame-boundary behavior; issue #857 is a precedent, not a confirmed root cause.

Before changing the driver, record the exact component version/commit, camera config, XCLK, frame size, JPEG quality, fb_count, grab mode, fb_location, PSRAM-DMA setting, camera pin map, and whether the raw returned buffer begins with `FF D8` and contains `FF D9`. A controlled comparison should change one variable at a time and preserve the known-good modem/PPP firmware path.

## 3. Espressif esp-video-components: future driver family

Source: https://github.com/espressif/esp-video-components/tree/master/esp_cam_sensor

Espressif's newer camera-sensor component documents LCD_CAM DVP support on ESP32-S3 and explicitly lists OV3660 as a DVP sensor. Its README notes that ESP32-S3 can reach 2 MP only for still images using JPEG output with OV2640/OV3660/OV5640. The repository recommends using the sensor component within the esp-video framework.

**Decision:** monitor as a credible future camera-stack direction, not a drop-in replacement for the existing `esp32-camera` component. The README establishes sensor/interface support but does not state the ESP-IDF minimum version in the reviewed section. Before considering migration, verify the exact component release's ESP-IDF compatibility, OV3660 DVP driver maturity, JPEG path, board pin compatibility, and memory/DMA requirements. The current Ravatronix baseline is ESP-IDF 5.3.2; no compatibility with that exact baseline is claimed here.

## 4. Waveshare ESP32-S3-A7670E-4G — independent transport reference

Sources:
- https://docs.waveshare.com/ESP32-S3-A7670E-4G
- https://docs.waveshare.com/ESP32-S3-A7670E-4G/FAQ
- https://github.com/espressif/esp-iot-solution/tree/master/examples/usb/host/usb_cdc_4g_module

Waveshare's FAQ states that its ESP32-S3 example uses TinyUSB and PPP over the modem's USB interface, and that serial PPP is also possible. It points developers to Espressif's official USB-host 4G modem example. Espressif's current USB-PPP documentation lists A7670E-FASE with a specific firmware revision (A7670M7_V1.11.1) as supported on ESP32-S3.

**Ravatronix relevance:** confirms a credible alternate transport architecture for a compatible A7670E variant. However, the modem USB interface is a peripheral and needs USB-host support and correct D+/D− wiring. The current Ravatronix hardware uses UART and has already achieved PPP, DNS, SNTP and HTTPS 200 in recorded tests. Keep UART as the baseline. Do not migrate to USB unless the exact A7670E suffix/firmware, USB descriptors, board routing, power behavior and host stack are all verified.

## 5. New exact-hardware discovery leads

- Mi-Bee Studio ESP32-S3-N16R8 + OV3660: https://github.com/Mi-Bee-Studio/esp32s3-n16r8  
  Strong camera-family reference, but its published pin map is for a GOOUUU carrier and must not be copied to Ravatronix. Its stated build baseline is ESP-IDF 6.0.1 and its license is GPL-3.0-or-later; not a direct ESP-IDF 5.3.2 import.
- Dyringer ESP32S3_CAM: https://github.com/Dyringer/ESP32S3_CAM  
  N16R8 + OV3660 camera firmware with MJPEG/web/OTA, but its README requires ESP-IDF 6.0.1 and says other versions are untested. Camera-only reference; no A7670E PPP integration established.
- Sljivoa14 ESP32-S3: https://github.com/Sljivoa14/ESP32-S3  
  N16R8 + OV3660 Wi-Fi camera/edge-AI learning project. Its stated camera carrier is Freenove ESP32-WROVER CAM and its framework is Arduino/PlatformIO, so it is not the same board or ESP-IDF stack.
- Waveshare integrated ESP32-S3-A7670E-4G: https://docs.waveshare.com/ESP32-S3-A7670E-4G  
  Closest combined vendor platform reference, but the carrier's pin map, USB modem transport and board-level power design differ from Ravatronix.

## 6. Region and attribution audit

Searches in this batch did not verify an Indian- or Iranian-origin project that demonstrably combines the exact Ravatronix board, OV3660, A7670E and ESP-IDF 5.x PPP. A repository username, surname, avatar, or language is not sufficient to assign a developer's nationality. Regional discovery remains open; this report records only verifiable hardware/software facts.

## 7. Adoption and safety decision

- Keep current UART PPP and current ESP-IDF 5.3.2 firmware baseline unchanged.
- Keep Espressif `esp32-camera` as the current camera driver reference; do not upgrade or patch production firmware based solely on issue reports.
- Retain issue #853's patch as a conditional diagnostic lead for a matching `NO-EOI` + PSRAM-DMA reproduction only.
- Retain issue #857 as a diagnostic precedent for `FB-OVF`/concatenated JPEG frames, not a proven Ravatronix root cause.
- Monitor esp-video-components, but do not assume compatibility with ESP-IDF 5.3.2.
- Do not copy GPIO assignments from other N16R8 carriers without matching the actual Ravatronix schematic.
- No firmware, Android app, Supabase/backend, Termux bridge, credentials, or physical hardware were changed. No upstream code was vendored, built, or flashed.

## Source list

1. Espressif camera driver: https://github.com/espressif/esp32-camera
2. Espressif issue #853: https://github.com/espressif/esp32-camera/issues/853
3. Espressif issue #857: https://github.com/espressif/esp32-camera/issues/857
4. Espressif camera sensor components: https://github.com/espressif/esp-video-components
5. Espressif USB PPP documentation: https://docs.espressif.com/projects/esp-iot-solution/en/latest/usb/usb_host/usb_ppp.html
6. Waveshare A7670E board FAQ: https://docs.waveshare.com/ESP32-S3-A7670E-4G/FAQ
