# Hardware-Matched Firmware Research — ESP32-S3, OV3660 and A7670x

**Research batch:** 1 — exact camera matches and cellular subsystem references  
**Research date:** 2026-12-10  
**Ravatronix baseline:** ESP32-S3-N16R8, ESP-IDF 5.3.2, OV3660, SIMCom A7670E (A7670SA references where transferable), 16 MB flash, 8 MB OPI PSRAM.  
**Status:** Reviewed discovery batch. Candidates retained for further compatibility assessment. No source imported into firmware and no device flashed.

## Executive summary

This batch found several unusually close public projects. The strongest camera references are Mi-Bee Studio's N16R8 camera family, Dyringer's ESP32S3_CAM, Badhusha8's OV3660 ESP-IDF stream, and smaller OV3660 implementations. The strongest modem references are LilyGO's A7670X series documentation/examples, K-I-H/KihMMS, mhmdrameez/TinyGsmA7670E, WilsonNedanhe/A7670E-ESP32-Library, and an ESP-IDF PPPoS example for the Waveshare SIM7670G board.

No single reviewed repository is a drop-in replacement for Ravatronix. Camera repositories generally assume Wi-Fi and may use different board pin maps or ESP-IDF versions. Modem repositories generally use Arduino/PlatformIO or a different modem carrier board. The recommended path is to extract and compare narrowly scoped patterns, not replace the current firmware wholesale.

## Hardware baseline and matching rules

The current Ravatronix baseline is:
- ESP32-S3-N16R8: 16 MB flash and 8 MB OPI/Octal PSRAM.
- OV3660 DVP camera. The user's current camera log reports PID 0x3660 and SCCB address 0x3c, with SCCB SDA=GPIO4 and SCL=GPIO5.
- SIMCom A7670E modem on UART; A7670SA references are useful only after checking exact modem suffix, RF bands, firmware and board wiring.
- ESP-IDF 5.3.2 / FreeRTOS.
- Cellular PPP and HTTPS have already succeeded in the user's own tests; modem power reliability and camera frame errors remain relevant debugging topics.

A repository is rated as:
1. Near-exact camera match: same ESP32-S3-N16R8 + OV3660, with pin map and PSRAM details explicitly documented.
2. Camera-family reference: OV3660 + ESP32-S3 but a different carrier board, sensor connector or ESP-IDF version.
3. Modem-family reference: A7670E/A7670SA or A76xx with ESP32; board/framework differences documented.
4. Transferable PPP reference: another cellular modem on ESP32-S3 using ESP-IDF/lwIP PPPoS.
5. Unverified lead: search result found, but repository access or source evidence is incomplete.

## A. Camera firmware candidates

### A1. Mi-Bee Studio — esp32s3-n16r8
- Repository: https://github.com/Mi-Bee-Studio/esp32s3-n16r8
- Camera project: https://github.com/Mi-Bee-Studio/esp32s3-n16r8/tree/main/cam
- Hardware notes: https://github.com/Mi-Bee-Studio/esp32s3-n16r8/blob/main/cam/docs/hardware.md
- Project-specific notes: https://github.com/Mi-Bee-Studio/esp32s3-n16r8/blob/main/cam/AGENTS.md
- Review: **High-value reference; do not adopt unchanged.**
- Why it matters: organized around ESP32-S3-N16R8, 16 MB flash and 8 MB Octal PSRAM; nested camera project describes an OV3660 target. It has an ESP-IDF application with MJPEG, RTSP, ONVIF, web API/UI, AI detection, NVS configuration, UART command interface, watchdog and OTA. It provides hardware, architecture, API and pitfalls documentation.
- Useful areas: OPI PSRAM configuration and cache-line settings; frame buffers in PSRAM; camera PSRAM DMA disabled in its defaults; camera task/frame broadcaster/MJPEG architecture; camera reinitialization; REST contracts; watchdog and OTA sequencing; incident notes.
- Material inconsistencies:
  - Root README says the board currently has an OV5640 fitted and is only designed to be compatible with OV3660, while nested cam/AGENTS.md describes OV3660 as the target.
  - Nested notes report OV3660 sensor ID 0x77, while Ravatronix's current camera log reports PID 0x3660. Do not copy its sensor-ID assumptions without checking the actual driver and raw SCCB reads.
  - Camera project pins ESP-IDF v6.0.1. Ravatronix currently uses ESP-IDF 5.3.2; component APIs, Kconfig and build changes require a deliberate port.
  - Documented pin map is GOOUUU-specific. Do not copy GPIO assignments to a different carrier board without verifying the schematic and continuity.
  - The repository includes a published default web password in its documentation/config history. Never reuse upstream credentials; generate unique secrets and keep them out of source control.
  - "Production-ready" is an upstream claim, not independent validation or a security audit.
- Decision: highest-priority camera architecture and debugging reference. No dependency, web UI, RTSP, ONVIF, AI or OTA code approved for import.

### A2. Dyringer — ESP32S3_CAM
- Repository: https://github.com/Dyringer/ESP32S3_CAM
- Review: **Near-exact camera candidate; compatibility build still required.**
- Public README describes ESP32-S3 N16R8 + OV3660, ESP-IDF, browser MJPEG live view, web panel/log console, Wi-Fi provisioning, OTA with rollback and optional periodic JPEG upload.
- Value: compact reference for camera bring-up, web serving and OTA rollback.
- Caution: README states ESP-IDF 6.0.1 is required/known and other versions are untested. Ravatronix's ESP-IDF 5.3.2 baseline is not confirmed. Verify exact pin map, sensor ID, component versions, partition table, authentication and upload behavior before reuse.
- Decision: retain as a strong camera candidate, not an approved firmware base.

### A3. Badhusha8 — ov3660_stream
- Repository: https://github.com/Badhusha8/ov3660_stream
- Review: **Small, focused ESP-IDF reference.**
- Public README describes ESP32-S3 DevKit N16R8 + OV3660, HTTP MJPEG stream, JPEG snapshot, Wi-Fi reconnect and sensor tuning.
- Documented SCCB SDA=4 and SCL=5 match Ravatronix's logged SCCB pins; the rest of the camera bus still needs a board-level match.
- Value: small codebase to compare camera initialization, pin mapping and frame acquisition.
- Caution: repository is very small with only a few commits; treat its claims as an example, not proof of long-term reliability. Wi-Fi is its transport, not cellular PPP.
- Decision: retain as a focused OV3660 initialization and MJPEG comparison source.

### A4. stepanburmistrov — ESP32_S3_CAM
- Repository: https://github.com/stepanburmistrov/ESP32_S3_CAM
- Review: **Camera-family reference with a promising pin-map match.**
- Public README describes Freenove ESP32-S3 WROOM, 8 MB OPI PSRAM and OV3660; documents DVP GPIO, NVS settings, UART text commands and MJPEG HTTP streaming.
- Listed camera pins include XCLK=15, SCCB SDA=4, SCL=5, VSYNC=6, HREF=7, PCLK=13 and data pins 11,9,8,10,12,18,17,16. This overlaps strongly with some N16R8 camera boards, but does not prove identical carrier wiring.
- Caution: Arduino IDE rather than ESP-IDF; quick-start mentions an 8 MB flash setting that must not be copied to Ravatronix's 16 MB module. Wi-Fi-only and one-client stream.
- Decision: retain as a pin-map and simple UART/NVS/MJPEG design reference; verify hardware mapping before GPIO reuse.

### A5. manjotkhangura — ESP32S3-Sense-OV3660
- Repository: https://github.com/manjotkhangura/ESP32S3-Sense-OV3660
- Review: **OV3660/PSRAM troubleshooting reference; different board.**
- Public README describes XIAO ESP32S3 Sense + OV3660, ESP-IDF v5.5.2+, Octal PSRAM, MJPEG and PSRAM frame buffers.
- Potential comparisons: disabling camera PSRAM DMA, placing frame buffers in PSRAM, adjusting frame-buffer count, pacing stream clients, reducing resolution and investigating JPEG marker/overflow errors.
- Caution: XIAO camera GPIOs are not Ravatronix's camera GPIO map. README claims such as a required two-frame-buffer configuration are project-specific and must be validated on Ravatronix. Requires a newer ESP-IDF baseline than 5.3.2.
- Decision: retain as a camera stability troubleshooting reference, not a pin-map or build-template source.

### A6. jaysuk — M5Stack-Unit-CamS3-5MP
- Repository: https://github.com/jaysuk/M5Stack-Unit-CamS3-5MP
- Review: **Secondary camera architecture reference.**
- Supports a PY260 M5Stack camera and an alternate OV3660 generic ESP32-S3-CAM board profile. Documents MJPEG, snapshots, MQTT telemetry, OTA integrity checks and recovery behavior.
- Value: compare zero-copy stream fan-out, telemetry, update integrity and reboot/recovery sequencing.
- Caution: much of the primary implementation is PY260-specific, and its documentation describes camera timing and flash/PSRAM cache hazards. Use only its OV3660-specific board path after checking the pin map. Do not generalize PY260 timing limits to OV3660.
- Decision: retain as a secondary architecture reference.

### A7. Espressif — esp32-camera
- Repository: https://github.com/espressif/esp32-camera
- Review: **Core upstream driver reference.**
- Official driver supports ESP32-S3 and lists OV3660. Documentation warns that frame buffers, pixel formats, PSRAM bandwidth, Wi-Fi load and multi-buffer capture have important memory/performance trade-offs. PSRAM DMA is configurable and documented as disabled by default.
- Value: authoritative baseline when comparing forks and camera behavior. Verify the exact managed component version in Ravatronix before changing it.
- Decision: core reference; do not replace the current component blindly.

## B. A7670E / A7670SA / A76xx modem candidates

### B1. Xinyuan-LilyGO — LilyGo-Modem-Series
- Repository: https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series
- A7670 ESP32 guide: https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/docs/en/esp32/a7670-esp32/README.MD
- A7670 ESP32-S3 guide: https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/docs/en/esp32s3/a7670x-s3-standard/README.MD
- Review: **High-value vendor modem reference.**
- Covers A7670E, A7670SA and A7670G variants, hardware SKU differences, RF bands, GNSS/SMS/voice variations, AT debugging, firmware updates, board examples and a TinyGSM fork with A7670-family support.
- T-A7670X-S3-Standard uses ESP32-S3 and 16 MB flash but documents 2 MB Quad-SPI PSRAM, not Ravatronix's 8 MB Octal PSRAM. It is a modem/AT/power reference, not a matching camera board.
- Vendor explicitly warns its TinyGSM fork is required for its examples; upstream TinyGSM master may not compile for those board examples.
- Value: inspect exact A7670E/SA SKU identification, AT initialization, power control, UART handling, firmware version checks and vendor-known modem issues. Exact modem suffix matters; A7670E and A7670SA have different band sets.
- Decision: primary modem-family reference. No vendor firmware binary or library installed.

### B2. K-I-H — KihMMS
- Repository: https://github.com/K-I-H/KihMMS
- Review: **Strong A76xx PPP and non-blocking AT architecture reference.**
- MIT-licensed Arduino library for SIMCom A76xx, including A7670E/G/SA. Uses arduino-esp32 3.x built-in PPP support. Author reports real-board tests on a LilyGO T-A7670G R2 with a Norwegian SIM; A7670SA-FASE is also listed among modem variants.
- Relevant modules include queued AT commands, URC handling, modem power sequencing, PPP, SMS/MMS, GNSS and signed-update concepts. README says the modem may draw up to 2 A and recommends a capable supply.
- Value: non-blocking command queue and URC design, safe power-state handling, PPP transitions and practical A76xx behavior.
- Caution: Arduino core 3.x, board pins and runtime differ from ESP-IDF 5.3.2 and Ravatronix wiring. MMS is not a current Ravatronix requirement. Do not import its update path without a separate security review.
- Decision: retain for modem architecture and A76xx behavior; no integration.

### B3. mhmdrameez — TinyGsmA7670E
- Repository: https://github.com/mhmdrameez/TinyGsmA7670E
- Review: **Direct A7670E-specific driver and power-diagnostics reference.**
- Addresses A7670E-specific timing around NETOPEN/CIPOPEN, retries, LTE/2G mode selection and raw HTTP behavior. Documents a modem power diagnostic approach that monitors VBAT and restart/undervoltage indications.
- Relevant as a source of hypotheses for Ravatronix's intermittent modem supply behavior and for understanding why A7670E TCP/IP may need settling time after NETOPEN.
- Critical limitation: README states plain HTTP only; SSL/HTTPS is not implemented. It is based on TinyGSM's SIM7600 driver and declares LGPL-3.0. Ravatronix has already achieved HTTPS through its current PPP/lwIP path, so this library is not a replacement.
- Decision: retain as a focused A7670E troubleshooting reference; do not import without license and architecture review.

### B4. WilsonNedanhe — A7670E-ESP32-Library
- Repository: https://github.com/WilsonNedanhe/A7670E-ESP32-Library
- Review: **Early-stage A7670E driver candidate.**
- MIT-licensed Arduino/PlatformIO library with modular AT client, polling model, examples and architecture documentation.
- README identifies v0.2.0 and three previously fixed defects, including watchdog reset, SMS buffer overflow and URC reentrancy.
- Maturity warning: UART/network/SMS hardware-in-the-loop tests are placeholders/ignored; README says native AT tests with fake serial are the only tests actually running in CI.
- Decision: retain as an implementation-pattern reference, not a tested modem driver.

### B5. Makerfabs — ESP32-S3-4G-LTE-CAT1-A7670X (unverified access lead)
- Search surfaced a Makerfabs ESP32-S3/A7670X repository and A7670SA-FASE AT command examples.
- Indexed description includes ESP32-S3, OPI PSRAM and modem AT/TCP demonstrations. However, the GitHub repository could not be retrieved through the connected GitHub repository/file API during this batch.
- Decision: unverified lead only; do not rely on its contents or count it as a confirmed implementation until repository access and source files can be checked.

## C. Transferable ESP-IDF PPP reference

### C1. rashidvali — waveshare-esp32-s3-sim7670g-ppp
- Repository: https://github.com/rashidvali/waveshare-esp32-s3-sim7670g-ppp
- Review: **High-value ESP-IDF PPPoS reference; different modem and board.**
- Provides an ESP-IDF 5.4.1 + lwIP PPPoS example for Waveshare ESP32-S3-SIM7670G. Documents AT initialization, APN setup, ATD*99#, CONNECT transition, UART switch from AT text to PPP framing, IPv4 assignment and standard TCP/IP APIs.
- Author reports successful PPP internet connectivity on the target Waveshare board. UART1 pins are GPIO18/17 on that board and must not be copied to Ravatronix.
- Value: compare PPP startup state machine, UART ownership transition, network interface lifecycle, DNS/routing and error recovery. Close to Ravatronix's existing ESP-IDF PPP approach, though it targets SIM7670G rather than A7670E.
- Decision: retain as a high-value PPP architecture reference. No code copied.

## D. Regional search notes: India and Iran

The first regional search pass did not establish a verifiable Iranian repository with the exact ESP32-S3-N16R8 + OV3660 + A7670E combination. It also did not establish a repository's national origin merely from a developer's name or language. One OV3660 example by sanasolanki was found, but its README says the work is in progress and the author's location was not verified. Regional discovery remains open and should be expanded through public GitHub profiles, Hackster, Instructables, vendor forums, local maker communities, university repositories, public video descriptions and indexed social posts.

A Thai-language Cybertice tutorial surfaced for an ESP32-S3 + A7670E + OV5640 camera board. It is not a direct match: the article describes an N8R2 board with only 2 MB PSRAM, an OV5640 sensor, and an Arduino/TinyGSM-style workflow. Its setup text also mixes Wi-Fi configuration with cellular transport, so it is a low-confidence tutorial lead, not a ready-made Ravatronix design.

## E. Compatibility and adoption matrix

| Source | Camera match | Modem match | Framework | Main value | Decision |
|---|---|---|---|---|---|
| Mi-Bee esp32s3-n16r8 | Very high, with OV3660/OV5640 documentation conflict | None | ESP-IDF 6.0.1 | Camera architecture, PSRAM, streaming, OTA, diagnostics | High-value reference |
| Dyringer ESP32S3_CAM | Very high per README | None | ESP-IDF 6.0.1 | Compact camera + web + OTA | Candidate |
| Badhusha8 ov3660_stream | High | None | ESP-IDF | Focused OV3660 MJPEG example | Candidate |
| stepanburmistrov ESP32_S3_CAM | High sensor/module family | None | Arduino | Pin-map/UART/NVS/MJPEG | Candidate; verify carrier |
| manjotkhangura ESP32S3-Sense-OV3660 | High sensor family, different board | None | ESP-IDF 5.5.2+ | PSRAM/FB overflow troubleshooting | Reference |
| jaysuk Unit-CamS3 | Alternate OV3660 profile | None | ESP-IDF | Stream/OTA/recovery patterns | Secondary reference |
| Espressif esp32-camera | Driver-level | None | ESP-IDF/Arduino | Authoritative camera driver | Core upstream reference |
| LilyGO Modem Series | No matching OV3660 camera | Very high A7670E/SA | Arduino/PlatformIO | Vendor AT/power/modem behavior | Primary modem reference |
| KihMMS | None | High A76xx | Arduino ESP32 3.x | PPP, AT queue, power sequencing | Modem architecture reference |
| TinyGsmA7670E | None | Exact A7670E | Arduino/PlatformIO | A7670E timing and diagnostics | Troubleshooting reference |
| Wilson A7670E library | None | Exact A7670E | Arduino/PlatformIO | Modular AT client | Early-stage reference |
| Rashidvali PPPoS | None | SIM7670G, transferable | ESP-IDF 5.4.1 | PPPoS state machine | High-value PPP reference |

## F. Priority reading plan for Ravatronix

1. Camera stability: compare Ravatronix camera config against Espressif esp32-camera, Mi-Bee N16R8 defaults, Badhusha8 and manjotkhangura. Focus on actual PID, frame-buffer count/location, grab mode, XCLK, PSRAM DMA, JPEG format, task pacing and concurrent Wi-Fi/PPP load.
2. Pin verification: compare only camera pins physically present on the Ravatronix board. Never copy a complete pin table just because the module name matches.
3. A7670E state machine: compare current modem initialization with LilyGO vendor docs and the A7670E-specific TinyGSM driver. Preserve the existing successful PPP/HTTPS path unless controlled comparison demonstrates a defect.
4. PPP design: compare current ESP-IDF PPP lifecycle with Rashidvali's ESP-IDF 5.4.1 PPPoS example and KihMMS Arduino PPP state management. Keep modem AT ownership and PPP UART ownership explicit.
5. Power reliability: use A7670E-specific diagnostics as hypotheses, but do not assume software can compensate for an inadequate supply. Hardware power changes require a separately reviewed, correctly rated design.
6. Only then consider integration: create a small isolated branch and test one subsystem at a time; keep rollback and record exact toolchain, board, modem firmware and test evidence.

## G. Safety, security, licensing and research limitations

- Repository README claims are not independent verification. A public project may be incomplete, abandoned, board-specific or inaccurate.
- Do not flash prebuilt binaries from unrelated repositories onto Ravatronix. Inspect source, partition offsets, target, board wiring and release provenance first.
- Do not expose camera, serial AT console, OTA, RTSP, ONVIF, MQTT or debug endpoints publicly without authentication, TLS where appropriate, network restrictions and a threat review.
- Never reuse default passwords, API keys, Wi-Fi credentials, APN credentials, certificates or tokens from public examples.
- Treat camera frames, HTTP input, AT input, OTA payloads and cloud messages as untrusted. Validate sizes, state transitions and authorization.
- Check licenses at the exact source path and version before copying code. Relevant examples in this batch include MIT, LGPL-3.0 and GPL-3.0-or-later; mixed repositories and bundled libraries may carry separate licenses. This record is engineering triage, not legal advice.
- Search engines and GitHub search are incomplete. This batch does not claim to cover all GitHub repositories, all forks, private repositories, social media, video platforms or regional forums. The India/Iran pass remains incomplete.
- No repository was cloned, built, flashed, benchmarked or tested on the physical Ravatronix board in this batch. No firmware, Android app, Supabase service, Termux bridge or hardware setting was changed.

## H. Primary source links

- Mi-Bee Studio N16R8 camera firmware: https://github.com/Mi-Bee-Studio/esp32s3-n16r8
- Dyringer ESP32S3_CAM: https://github.com/Dyringer/ESP32S3_CAM
- Badhusha8 OV3660 stream: https://github.com/Badhusha8/ov3660_stream
- stepanburmistrov ESP32_S3_CAM: https://github.com/stepanburmistrov/ESP32_S3_CAM
- manjotkhangura OV3660: https://github.com/manjotkhangura/ESP32S3-Sense-OV3660
- jaysuk Unit-CamS3: https://github.com/jaysuk/M5Stack-Unit-CamS3-5MP
- Espressif camera driver: https://github.com/espressif/esp32-camera
- LilyGO modem series: https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series
- KihMMS: https://github.com/K-I-H/KihMMS
- TinyGsmA7670E: https://github.com/mhmdrameez/TinyGsmA7670E
- A7670E-ESP32-Library: https://github.com/WilsonNedanhe/A7670E-ESP32-Library
- ESP-IDF PPPoS example: https://github.com/rashidvali/waveshare-esp32-s3-sim7670g-ppp

**Final batch status:** Reviewed discovery batch 1. Retain the candidates above as references; no dependency is approved or imported into Ravatronix firmware.


## I. Supplemental discoveries from the regional and cross-platform pass

These sources were found after the first draft of this batch. They are added here to preserve the discovery trail and prevent overclaiming.

### I1. sajidrahii — ESP32-S3-N16R8-CameraStream
- Repository: https://github.com/sajidrahii/ESP32-S3-N16R8-CameraStream
- README explicitly identifies ESP32-S3-N16R8, 16 MB flash, 8 MB PSRAM and an OV3660 camera interface; it provides an Arduino BasicStream example and OPI PSRAM setup.
- Author self-identifies as a student at the University of Frontier Technology in Bangladesh. This is a verified Bangladesh attribution from the README, not an India/Iran result.
- Review: **Additional exact-board discovery lead.** It may help compare camera bring-up and OPI settings, but the README is brief and does not provide strong evidence of stable operation, a complete ESP-IDF project or cellular integration.
- Decision: retain as a low-to-medium confidence exact-board camera reference; no import.

### I2. SensMonitor — smonitor-iot (repository access not confirmed)
- Search result: https://github.com/sensmonitor/smonitor-iot
- Search-indexed README describes ESP-IDF/PlatformIO cellular firmware with PPPoS and profiles for SIM7000G, SIM7080, SIM7670G and a generic ESP32-S3 UART modem profile that lists A7670E compatibility.
- The README distinguishes build-tested profiles from hardware-tested profiles; its first hardware-tested profile is LilyGO T-SIM7000G/SIM7000. The A7670E profile is described as build-tested and using a SIM7670-compatible modem profile rather than a dedicated A7670 driver.
- The connected GitHub repository API did not return this repository during this pass, so its current visibility, source tree, license file and latest commit could not be independently confirmed.
- Decision: **unverified lead only**. Do not treat A7670E support as hardware-tested until repository access and source/CI evidence are verified.

### I3. Waveshare — ESP32-S3-A7670E-4G official documentation
- Documentation: https://docs.waveshare.com/ESP32-S3-A7670E-4G/Arduino
- The vendor documentation includes ESP32-S3 camera examples and a cellular modem board with A7670E. It documents camera pin maps for board revisions and a camera web-server example.
- Camera sensor and board configuration differ from Ravatronix: the example is based on the common CameraWebServer flow and uses board-specific camera wiring; it is not evidence of OV3660 compatibility with Ravatronix's FFC.
- Value: official A7670E board power, modem and camera coexistence reference, plus a warning that V1/V2 camera GPIO maps differ.
- Decision: retain as a vendor board-family reference only; never copy its pin map to Ravatronix.

### I4. Regional attribution update
- The additional source above establishes one Bangladesh student project, not an Indian or Iranian project.
- No exact Indian or Iranian repository was verified in this supplemental pass. This is a search-coverage limitation, not evidence that such projects do not exist. Continue searching public GitHub profiles, Hackster, Instructables, local-language technical blogs, vendor forums, university repositories and publicly indexed videos/posts.
