# Hardware-Matched Firmware Research — Batch 2: OV3660 Driver Findings and Integrated LTE Boards

**Research date:** 2026-12-10  
**Ravatronix baseline:** ESP32-S3-N16R8, ESP-IDF 5.3.2, OV3660 (PID 0x3660), 8 MB OPI PSRAM, A7670E.  
**Status:** Reviewed discovery batch. No firmware imported, built or flashed.

## 1. Closest integrated camera + LTE reference: Waveshare ESP32-S3-A7670E-4G

Sources:
- Product overview: https://docs.waveshare.com/ESP32-S3-A7670E-4G
- Arduino examples: https://docs.waveshare.com/ESP32-S3-A7670E-4G/Arduino
- Firmware/PPP guide: https://docs.waveshare.com/ESP32-S3-A7670E-4G/Firmware
- Hardware wiki: https://www.waveshare.com/wiki/ESP32-S3-A-SIM7670X-4G_HAT

**Assessment: high-value integrated-system reference; not a drop-in board match.**

Vendor documentation describes ESP32-S3R8, 16 MB flash, 8 MB PSRAM, onboard A7670E, a 24-pin camera FPC, TF card, battery/power circuitry and a supported-camera list explicitly including OV3660. It documents camera/web-server examples and PPP dial-up through TinyUSB between ESP32-S3 and the modem.

Important mismatch: the Waveshare camera GPIO map differs from Ravatronix's current camera pins. Its V1/V2 variants also differ from each other. Do not copy its pin table. Its modem data path can use USB/TinyUSB + PPP, while Ravatronix currently uses a separate A7670E UART and ESP-IDF PPP/lwIP. This is a valuable overall architecture, coexistence and power reference, not proof of electrical or software interchangeability.

The vendor's prebuilt hotspot documentation publishes default Wi-Fi credentials. Never reuse them. Decision: retain as the closest integrated product reference for the camera + LTE concept. No hardware purchase or binary flashing.

## 2. New N16R8 / OV3660 camera repositories

### 2.1 ByronScottJones — esp32s3-n16r8-cam
https://github.com/ByronScottJones/esp32s3-n16r8-cam

README describes ESP32-S3-N16R8 + OV3660, MJPEG, AI detection, RTSP, ONVIF, web UI, AT command interface and dual OTA partitions. It identifies ESP-IDF v6.0.1 and GPL-3.0-or-later. The README directs users to clone Mi-Bee Studio's repository in its build instructions. Treat this as a family copy/mirror, not independent hardware validation.
**Decision:** related mirror; prefer canonical Mi-Bee Studio source.

### 2.2 stepw66 — Clone-esp32s3-n16r8-cam
https://github.com/stepw66/Clone-esp32s3-n16r8-cam

Another MiBee Cam family copy, with additional documentation navigation links for family contracts and pitfalls. Its README identifies GPL-3.0-or-later. It is not independent implementation evidence.
**Decision:** related mirror only.

### 2.3 sanasolanki — esp32-s3-camera
https://github.com/sanasolanki/esp32-s3-camera

README describes an OceanLabz ESP32-S3 WROOM N16R8 with onboard OV3660, physical capture button, JPEG and non-blocking Wi-Fi HTTP server. README explicitly says "Work in progress — camera initialisation being debugged." Arduino/PlatformIO, small source history. Account name alone does not establish nationality.
**Decision:** low-confidence learning lead, not a tested camera implementation.

### 2.4 zaborszky — ESP32-S3-Telegram-Security-Camera
https://github.com/zaborszky/ESP32-S3-Telegram-Security-Camera

README identifies an ESP32-S3-N16R8-M-OV3660 board, 16 MB flash, 8 MB PSRAM, OV3660, PIR, microSD and Wi-Fi photo notifications. Useful patterns include camera initialization retry, status reporting, PSRAM/partition settings and credential separation. Limitations: Arduino libraries, Wi-Fi/Telegram dependence, synchronous photo sending and temporary SD storage; no A7670E/PPP support. Ravatronix's current decision is phone-only recording, so its SD workflow is not an adoption target.
**Decision:** secondary exact-board application reference.

### 2.5 inventor7777 — ESPHome-Camera-Recorder
https://github.com/inventor7777/ESPHome-Camera-Recorder

ESPHome component for ESP32-S3 motion-triggered AVI recording, SD storage, browser playback and Home Assistant controls. Example pin configuration includes XCLK 15, SCCB 4/5, VSYNC 6, HREF 7, PCLK 13 and data pins 11/9/8/10/12/18/17/16. This is a strong pin-family overlap with some N16R8/OV3660 boards, but still must be checked against the exact Ravatronix schematic. Requires an SD-card/storage architecture not selected for Ravatronix.
**Decision:** pin-family and recorder architecture reference only.

## 3. Official esp32-camera driver issues directly relevant to OV3660

These are upstream issue records, not blanket diagnoses. Workarounds apply only when the exact conditions match.

### 3.1 Issue #853 — PSRAM DMA + OV3660 JPEG EOI probe
Issue: https://github.com/espressif/esp32-camera/issues/853  
Reported fix commit: https://github.com/JohannYellow/esp32-camera/commit/235b62383b9684d062f3a50779659094f00a7e68

Reproduction: ESP32-S3, 8 MB Octal PSRAM, OV3660 PID 0x3660, ESP-IDF 5.4.2, esp32-camera v2.1.7, JPEG and CONFIG_CAMERA_PSRAM_DMA enabled. The PSRAM-DMA path used a narrow tail probe for JPEG EOI (FF D9). OV3660 frames had over 2 KB trailing zero padding after EOI, placing the marker outside the probe window. A full-buffer fallback found the valid EOI marker; the issue author reports successful hardware capture after the patch.

**Ravatronix relevance:** our current log said PSRAM DMA was disabled, and our reported warning is NO-SOI, not NO-EOI. This issue does not directly explain the present failure. First verify the active component version and Kconfig before considering this patch.
**Decision:** high-value conditional driver reference.

### 3.2 Issue #857 — OV3660 concatenated JPEG frames and FB-OVF
https://github.com/espressif/esp32-camera/issues/857

Report describes OV3660 on XIAO ESP32S3 Sense, merged JPEGs and intermittent FB-OVF at some resolutions. It documents controlled tests across frame-buffer counts, grab modes, pixel clocks and PSRAM DMA. A maintainer comment attributes the observed behavior on that board to missing VSYNC events and board heating. PSRAM DMA was reported unusable in that setup due to NO-EOI and timeouts.

**Ravatronix relevance:** avoid assuming that changing fb_count, delay or DMA alone fixes every OV3660 overflow. XIAO-specific thermal/VSYNC behavior is not automatically transferable.
**Decision:** diagnostic case study.

### 3.3 Issue #862 — init succeeds but no frame buffer is allocated
https://github.com/espressif/esp32-camera/issues/862

Report describes esp_camera_init() returning success while frame-buffer allocation is absent and every esp_camera_fb_get() times out. The same OV3660 board worked with a minimal sketch but failed when a larger HTTP application registered multiple handlers. Reducing XCLK and starting at SVGA removed FB-OVF spam in that setup, but did not solve the separate allocation failure.

**Ravatronix relevance:** check actual PSRAM allocations and largest free block after all services/tasks initialize. Camera init success alone does not prove a frame buffer exists.
**Decision:** diagnostic reference.

### 3.4 Issue #825 — persistent FB-OVF after changing resolution
https://github.com/espressif/esp32-camera/issues/825

Maintainer guidance says initialize the sensor at the maximum resolution expected, then lower it after startup; changing above the initially configured maximum is not supported.
**Decision:** configuration guardrail; verify against the exact driver version.

### 3.5 Issue #220 — OV3660 high-quality JPEG timing
https://github.com/espressif/esp32-camera/issues/220

Historical report about OV3660 behavior at very high JPEG quality and sensor register adjustments. Historical context only; do not copy sensor register writes without validating against the current driver and sensor module.
**Decision:** low-priority historical reference.

## 4. Driver-level interpretation for Ravatronix

Ravatronix's reported camera messages include FB-OVF and NO-SOI - JPEG start marker missing. The newly found issues establish different failure classes:
- Frame-buffer capacity/overflow or capture timing.
- Missing VSYNC or merged frames.
- Frame-buffer allocation failure despite successful camera initialization.
- JPEG EOI marker detection failure specifically under PSRAM DMA.
- Exposure/frame-period interactions that can cause incomplete JPEG capture.

These are not interchangeable. In particular, issue #853 is an EOI/PSRAM-DMA case and does not directly explain a missing SOI at the beginning of a frame. Issue #857 includes a board-specific VSYNC/thermal investigation. Any change to XCLK, frame count, frame size or PSRAM DMA should follow recording the exact component version, full camera_config_t, Kconfig, heap/PSRAM allocation and raw capture diagnostics.

Recommended next engineering step, if separately authorized: a controlled camera-only diagnostic build that records exact driver version/configuration, validates SOI/EOI positions and frame lengths, and changes one variable at a time. No firmware change was made in this research batch.

## 5. India and Iran discovery status

This batch added one small project whose account name appears South Asian, but no repository README, public profile evidence or external source verified the author's country. Do not label it Indian solely from a name. No Iranian-origin exact-hardware project was verified in this pass. Continue through GitHub topic pages/forks, Hackster, Instructables, Espressif and Arduino forums, public university repositories, local-language technical blogs and public video descriptions. Record nationality only where the author or project page explicitly confirms it.

## 6. Compatibility matrix

| Source | Match | Useful scope | Main caveat | Status |
|---|---|---|---|---|
| Waveshare ESP32-S3-A7670E-4G | Integrated ESP32-S3 + A7670E + 8 MB PSRAM + OV3660 supported | Overall architecture, coexistence, power, PPP | Different camera GPIO and USB/TinyUSB modem path | High-value integrated reference |
| ByronScottJones MiBee Cam copy | N16R8 + OV3660 claimed | Documentation navigation | Mirrors Mi-Bee family; GPL-3.0-or-later | Related mirror |
| stepw66 MiBee Cam clone | N16R8 + OV3660 claimed | Family pitfalls/contracts | Not independent implementation | Related mirror |
| sanasolanki ESP32-S3 camera | N16R8 + OV3660 | Simple capture/HTTP learning | WIP; camera init debugging; location unverified | Low-confidence lead |
| zaborszky Telegram camera | N16R8 + OV3660 | Camera retry/status/SD application | Arduino/Wi-Fi; no LTE PPP | Secondary reference |
| ESPHome Camera Recorder | ESP32-S3 camera, pin-family overlap | Camera pin/config and recording architecture | ESPHome + SD, not phone-only storage plan | Conditional reference |
| esp32-camera #853 | OV3660 + PSRAM DMA | EOI probe defect and reported patch | Only if DMA enabled; not NO-SOI | Conditional driver issue |
| esp32-camera #857 | OV3660 + ESP32-S3 | FB-OVF, merged frames, VSYNC case | XIAO-specific findings | Diagnostic case study |
| esp32-camera #862 | OV3660 + ESP32-S3 | Frame-buffer allocation failure | Larger application interaction | Diagnostic case study |
| esp32-camera #825 | ESP32-S3 camera overflow | Resolution initialization rule | Different sensor/board | Configuration reference |

## 7. Security, licensing and scope

- Waveshare is not the same electrical design as Ravatronix. Do not transplant its camera pin table, USB routing, battery circuit or prebuilt binaries.
- Never reuse default credentials published in vendor examples.
- Camera and notification projects may upload images to third-party services. Ravatronix's current data-ownership decision is phone-only recordings; no automatic upload is approved here.
- Check exact component versions, transitive licenses and release provenance before copying code. MiBee family README says GPL-3.0-or-later; other repositories may have separate or missing license declarations.
- Search results and README claims are not hardware validation. No code was cloned, built, flashed, benchmarked or tested on the physical Ravatronix board.
- No firmware, Android app, Supabase service, Termux bridge or hardware setting was changed.

## 8. Sources
- Waveshare product overview: https://docs.waveshare.com/ESP32-S3-A7670E-4G
- Waveshare Arduino camera example: https://docs.waveshare.com/ESP32-S3-A7670E-4G/Arduino
- Waveshare firmware/PPP guide: https://docs.waveshare.com/ESP32-S3-A7670E-4G/Firmware
- Waveshare hardware wiki: https://www.waveshare.com/wiki/ESP32-S3-A-SIM7670X-4G_HAT
- ByronScottJones MiBee Cam copy: https://github.com/ByronScottJones/esp32s3-n16r8-cam
- stepw66 MiBee Cam clone: https://github.com/stepw66/Clone-esp32s3-n16r8-cam
- sanasolanki ESP32-S3 camera: https://github.com/sanasolanki/esp32-s3-camera
- zaborszky Telegram camera: https://github.com/zaborszky/ESP32-S3-Telegram-Security-Camera
- ESPHome Camera Recorder: https://github.com/inventor7777/ESPHome-Camera-Recorder
- Espressif camera issue #853: https://github.com/espressif/esp32-camera/issues/853
- Espressif camera issue #857: https://github.com/espressif/esp32-camera/issues/857
- Espressif camera issue #862: https://github.com/espressif/esp32-camera/issues/862
- Espressif camera issue #825: https://github.com/espressif/esp32-camera/issues/825
- Espressif camera issue #220: https://github.com/espressif/esp32-camera/issues/220

**Batch 2 conclusion:** retain Waveshare as an integrated architecture reference and OV3660 upstream issues as diagnostic references. No dependency or workaround is approved for active Ravatronix firmware until its exact driver/Kconfig/camera configuration is compared.


## 9. Official Espressif USB-host PPP support explicitly lists A7670E

### Espressif — esp-iot-solution / iot_usbh_modem
- Source repository: https://github.com/espressif/esp-iot-solution
- Example: https://github.com/espressif/esp-iot-solution/tree/master/examples/usb/host/usb_cdc_4g_module
- Example main source: https://github.com/espressif/esp-iot-solution/blob/master/examples/usb/host/usb_cdc_4g_module/main/app_main.c
- Component README: https://github.com/espressif/esp-iot-solution/blob/master/components/usb/iot_usbh_modem/README.md
- Official USB PPP documentation: https://docs.espressif.com/projects/esp-iot-solution/en/latest/usb/usb_host/usb_ppp.html
- Component registry: https://components.espressif.com/components/espressif/iot_usbh_modem

**Assessment: high-confidence official reference for an alternate USB modem transport.**

The official Espressif USB PPP documentation lists A7670E-FASE with firmware revision A7670M7_V1.11.1 as a supported module on ESP32-S3. The example's modem VID/PID table includes SIMCom USB VID 0x1E0E and PID 0x9011 for A7670E. The component metadata targets ESP32-S3 and declares ESP-IDF >=5.1. The example source initializes USB host CDC, installs the modem, waits for PPP IP, then performs network tests. A public issue #534 also records a user report of A7670E USB working with ESP32-S3 and the official example, although that issue concerns an ESP32-P4-specific failure.

**Why it matters:** this is a stronger and more authoritative A7670E/ESP-IDF PPP reference than Arduino-only examples. It demonstrates that A7670E can expose a USB modem interface suitable for USB-host PPP on a supported firmware/hardware configuration.

**Important boundary:** Ravatronix currently uses the modem UART path and has already achieved PPP + HTTPS. USB-host PPP is an alternative architecture, not a reason to replace the working UART implementation. Before even considering it, confirm the exact A7670E suffix, modem firmware revision, USB VID/PID and whether the physical module/carrier exposes the USB D+/D- lines to ESP32-S3 USB host. Do not assume every A7670E board routes USB or has the same USB descriptors. The official support entry is specifically A7670E-FASE / A7670M7_V1.11.1.

**Decision:** retain as a primary official PPP/USB-host reference and a possible future alternative transport. No USB wiring, component dependency or firmware changes made.

