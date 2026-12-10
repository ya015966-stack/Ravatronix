# Global Ravatronix hardware and failure-analysis research — batch 4

**Review date:** 2026-12-10  
**Scope:** Worldwide public sources; camera capture failures on ESP32-S3/OV3660, camera driver behavior, A7670 power integrity and PPP transport.  
**Ravatronix baseline:** ESP32-S3-N16R8, ESP-IDF 5.3.2, 8 MB OPI PSRAM, OV3660 PID 0x3660, A7670E on UART. Prior Ravatronix logs include `NO-SOI`, `FB-OVF`, PPP connectivity, DNS/SNTP and a successful HTTPS 200.  
**Status:** Reviewed — high-priority diagnostic references; no firmware change, dependency import, build, flash, or physical test performed.

## Executive summary

This batch changes the investigation priorities in two important ways:

1. Espressif camera issue #775 contains a highly relevant report from an ESP32-S3 N16R8 + OV3660 user: JPEG capture reportedly failed in bright scenes under ESP-IDF 5.5 while working in darker scenes, with a different outcome under Arduino. The user reported success after rolling back to esp32-camera v2.0.4, but the maintainer explained that PSRAM-DMA activation semantics changed across versions. This is a strong reproduction lead, not a confirmed fix for Ravatronix.
2. SIMCom's A7670 hardware design documentation specifies a 3.4–4.2 V VBAT range, 3.8 V typical, and RF burst-current requirements that can reach 2.8 A in the cited design. It emphasizes keeping transient VBAT drop below 300 mV. This makes modem power integrity a high-priority audit area, especially given Ravatronix's power-bank auto-off symptom. It does not prove that the power bank is the root cause; auto-shutoff and voltage droop are separate failure modes.

The global search also found NiusCam, a small but unusually well-documented camera project. It deliberately vetoes PSRAM DMA for its verified OV3660 path and publishes hardware/endurance evidence. Its OV3660 hardware verification is on Seeed XIAO ESP32-S3 Sense, not Ravatronix's exact carrier; its Arduino-oriented API is not a drop-in ESP-IDF component.

## 1. High-priority match: Espressif issue #775

Source: https://github.com/espressif/esp32-camera/issues/775

A commenter reports:
- ESP32-S3 N16R8 with OV3660.
- JPEG capture worked in dark conditions but failed in bright scenes.
- The same code reportedly behaved differently under Arduino and ESP-IDF 5.5.
- The commenter said rolling back to v2.0.4 made it work.

The issue maintainer then clarified an important version distinction:
- Before esp32-camera v2.1.1, the PSRAM-DMA path was implicitly coupled to a 16 MHz XCLK condition.
- From v2.1.1, an explicit `CONFIG_CAMERA_PSRAM_DMA` flag was introduced and could enable/disable that path independently of XCLK.
- Therefore, setting the newer flag on v2.0.4 does not reproduce the same configuration. A version comparison must record both the component version and the effective DMA/XCLK behavior.
- The maintainer expressed concern that PSRAM DMA had produced corrupt JPEGs in their testing; later comments were not unanimous, so hardware-specific evidence matters.

The issue's later history references commits reverting PSRAM DMA as known-broken for JPEG capture and changing the default resolution to VGA while DMA was off.

**Ravatronix interpretation:** this is one of the closest public reproductions found so far. However, the reported failure is `NO-EOI`/JPEG integrity behavior, whereas Ravatronix's saved log specifically recorded `NO-SOI` and also showed PSRAM DMA disabled. These are not interchangeable. The bright/dark dependence is a strong clue worth testing in a controlled diagnostic build, but the issue does not establish that it is the cause of Ravatronix's `NO-SOI`.

**Recommended diagnostic record (not yet run):**
- Record exact esp32-camera component version/commit and ESP-IDF version.
- Record effective PSRAM-DMA setting, XCLK, frame size, JPEG quality, fb_count, fb_location and grab mode.
- Capture the same test under stable low and normal room lighting.
- Preserve the first bytes and full raw JPEG buffer from a successful/failed capture, then distinguish SOI absence, EOI absence, buffer overflow and multiple concatenated frames.
- Change one variable at a time; do not downgrade production firmware as an exploratory shortcut.

## 2. NiusCam — evidence-rich camera reference

Repository: https://github.com/dunknowcoding/NiusCam  
Hardware notes: https://github.com/dunknowcoding/NiusCam/blob/main/docs/HARDWARE.md  
Verified results: https://github.com/dunknowcoding/NiusCam/blob/main/docs/VERIFIED.md  
License: Apache-2.0.

NiusCam provides typed camera capture/control, optional microSD storage, HTTP MJPEG and CRC-protected UDP frame transport. It wraps Espressif's camera driver rather than replacing or vendoring it. Its hardware notes separate board GPIO profiles from sensor capability metadata.

Important OV3660 policy:
- OV3660 was hardware-verified on Seeed Studio XIAO ESP32-S3 Sense.
- JPEG and grayscale capture are documented from QQVGA through QXGA.
- It deliberately vetoes PSRAM-DMA requests for its verified OV3660 path.
- Its published verified-results page reports sustained capture/endurance testing on that XIAO setup.

Limitations:
- This is not the Ravatronix carrier or exact camera wiring.
- The API is Arduino-oriented; it is not a ready-made ESP-IDF 5.3.2 component.
- Its test results are the project's own published observations, not independent certification.
- Its optional SD recording is not part of the current Ravatronix storage decision.

**Decision:** retain as a strong camera policy, capability-table and test-evidence reference. Do not import its Arduino wrapper into the ESP-IDF firmware. The sensor-specific DMA veto is worth considering as a hypothesis only after matching the underlying camera driver version and confirming Ravatronix's actual DMA setting.

## 3. SIMCom A7670 power-integrity reference

Source: SIMCom A7670 & SIM7070 Series Compatible Design, v1.01:
https://www.cika.com/soporte/Information/GSMmodules/A76xx/A7670_SIM7070_Series_Compatible_Design_V1.01.pdf

The SIMCom document gives the A7670 VBAT operating range as 3.4–4.2 V, with 3.8 V typical. It describes RF transmission bursts that can reach approximately 2 A in the A7670/SIM7070 family design and recommends enough supply capability and capacitance to keep VBAT drop within 300 mV. The A7670 series hardware-design material also describes a 2.8 A peak-current case under GSM TX conditions.

**Ravatronix relevance:** a USB power bank's advertised average output rating does not establish that the modem's local VBAT rail remains within limits during RF bursts. A power bank turning off after several minutes may instead be its low-load auto-shutoff behavior. These must be diagnosed separately:
- Auto-shutoff: the power bank decides the load is too small or inactive.
- Supply droop: VBAT momentarily falls below the modem's allowed range during transmit bursts.
- Thermal/current protection: the source or converter limits output after sustained load.
- Cable/connector losses: voltage at the modem can differ from voltage at the source.

**Decision:** power integrity and power-bank auto-off should become explicit items in the modem test record. Confirm the exact A7670E board/carrier power input specification before applying the module-level VBAT figures to an external connector. Do not infer the board's input voltage from the bare modem's VBAT range.

## 4. Camera driver issue #853 — relation to #775

Source: https://github.com/espressif/esp32-camera/issues/853

Issue #853 reports ESP32-S3 + 8 MB OPI PSRAM + OV3660 + esp32-camera v2.1.4/v2.1.7 + PSRAM DMA enabled. The frames contain a valid JPEG EOI marker, but the driver's narrow tail probe misses it because the sensor pads zeros after the marker. The issue discussion explicitly links the bright-scene OV3660 report in #775 as a possibly related symptom.

This is strong evidence for an EOI-scanning defect under that particular PSRAM-DMA configuration. It still does not explain Ravatronix's previously recorded `NO-SOI` message when DMA was disabled.

Candidate patch: https://github.com/JohannYellow/esp32-camera/commit/235b62383b9684d062f3a50779659094f00a7e68

**Decision:** keep the patch as a conditional experiment only if Ravatronix can reproduce the same `NO-EOI` + PSRAM-DMA behavior. No patch should be applied to the current firmware based on a different error signature.

## 5. A7670 transport and firmware search status

The prior batches already retained:
- Espressif USB-host 4G modem PPP example and its A7670E-FASE support note.
- Waveshare ESP32-S3-A7670E-4G board documentation.
- LilyGO modem-series examples and A76xx PPP/AT references.
- KihMMS and other modem AT/URC/PPP architecture leads.

This batch did not verify a new independent repository that matches all of:
- A7670E exact suffix/firmware,
- ESP32-S3-N16R8,
- ESP-IDF 5.x,
- UART PPPoS with successful sustained data,
- measured power integrity under cellular transmission.

This remains an explicit search gap. Arduino/TinyGSM examples and SIM7670G projects are useful for concepts but are not evidence of a working ESP-IDF 5.3.2 A7670E UART PPP implementation.

## 6. Global search and geographic attribution

The search is now global and hardware-evidence-led. The relevant new sources in this batch are:
- Espressif issue discussion (global maintainer/community).
- NiusCam repository (hardware evidence, author nationality not inferred).
- SIMCom's own A7670 hardware-design documentation.

Country of origin is not used as a quality signal. A source is prioritized by exact sensor/modem, board, framework version, reproduced logs, test procedure and maintainability. No developer was labeled Chinese, American, Indian, Iranian, or otherwise without explicit reliable public attribution.

## 7. Priority list for the next diagnostic phase

1. **Camera signature matching:** compare the exact Ravatronix `NO-SOI` log path with the upstream driver's current source and the pinned component version. Keep `NO-SOI`, `NO-EOI`, `FB-OVF`, timeout and merged frames as separate signatures.
2. **Version/config provenance:** establish the exact esp32-camera version and effective PSRAM-DMA state in the currently flashed firmware.
3. **Light-condition reproduction:** only after preserving the current known-good firmware and logs, compare capture behavior under stable lighting without changing multiple settings at once.
4. **Modem power:** verify the exact carrier's input path and observe whether the power bank is auto-shutting off or the modem rail is drooping during network activity. The bare-module VBAT specification is not automatically the carrier-board input specification.
5. **Sustained PPP test:** separate modem registration, PPP link, DNS, HTTPS and camera streaming; success at one layer does not prove the next layer is stable.

## 8. Adoption and change control

- No source code or dependency imported.
- No firmware or camera driver changed.
- No ESP-IDF version changed.
- No modem transport changed; UART PPP remains the known-good baseline.
- No power circuit modified.
- No Android, Supabase/backend, Termux bridge or credentials changed.
- No physical board test was performed during this documentation review.

## Source list

1. Espressif issue #775: https://github.com/espressif/esp32-camera/issues/775
2. Espressif issue #853: https://github.com/espressif/esp32-camera/issues/853
3. NiusCam repository: https://github.com/dunknowcoding/NiusCam
4. NiusCam hardware evidence: https://github.com/dunknowcoding/NiusCam/blob/main/docs/HARDWARE.md
5. NiusCam verified results: https://github.com/dunknowcoding/NiusCam/blob/main/docs/VERIFIED.md
6. SIMCom A7670 & SIM7070 Series Compatible Design v1.01: https://www.cika.com/soporte/Information/GSMmodules/A76xx/A7670_SIM7070_Series_Compatible_Design_V1.01.pdf
