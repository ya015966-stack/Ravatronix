# ESP32-S3 Firmware Bring-up

Target reported by the project owner: ESP32-S3-N16R8, with OV3660 camera connected by FFC. Cellular modem A7670E is a separate module.

## Virtual baseline: `rava_s3_core`

A separate ESP-IDF 5.3.2 baseline profile is available in [`rava_s3_core/`](rava_s3_core/). It targets the observed 16MB DIO/40MHz flash and 8MB OPI/40MHz PSRAM configuration, tests a PSRAM allocation/readback, and intentionally excludes camera, modem, Wi-Fi and audio. The [GitHub Actions simulator workflow](../../.github/workflows/rava-s3-core-sim.yml) builds the unmodified ESP-IDF image and boots it in pinned esp32sim 0.4.0. Simulator success is only a virtual baseline; it does not certify the physical board or external peripherals.

## Virtual modem test: `rava_modem_mock`

The isolated [`rava_modem_mock/`](rava_modem_mock/) profile uses ESP-IDF 5.3.2 and UART1 on TX GPIO48 / RX GPIO47, matching the current AT-diagnostic firmware mapping documented in the build workflow. It talks to a deterministic esp32sim Socket Board peer at 115200 baud. Because Socket Board support landed after the 0.4.0 release, this workflow builds esp32sim from pinned source commit `dbd421aef19322325c9a2def1774826ffce27e1b` instead of using the 0.4.0 binary release. The peer returns two `+CPIN: NOT READY` responses before `+CPIN: READY`, then two `+CEREG: 0,2` searching responses before `+CEREG: 0,1`, followed by a fixed signal-quality response.

Run the host-side scenario tests with `python3 -m unittest discover -s tests/esp32sim -v`. The [GitHub Actions workflow](../../.github/workflows/rava-modem-mock-sim.yml) builds and boots the isolated image and verifies retry-state markers. This validates UART framing, AT parsing and the test firmware's retry state machine against a mock peer only. It does **not** emulate a physical A7670E, SIM/eSIM, LTE registration, RF conditions, PPP/PPPoS, power behavior or carrier network. No production firmware or hardware configuration is changed by this profile.

## Head control core: `rava_head_control`

The reusable [`rava_head_control`](components/rava_head_control/) component contains hardware-independent state logic for the planned two-axis SG90 head. It clamps target angles to caller-provided limits and advances motion by bounded logical steps. Host tests run through [`rava-head-control-tests.yml`](../../.github/workflows/rava-head-control-tests.yml).

This is **not yet integrated** into `app_main` or the production firmware. It does not assign GPIOs, configure LEDC/PWM, select servo pulse widths, or define servo power wiring. The 0..180 degree range is only a nominal software domain; actual SG90 and mechanism limits must be calibrated before hardware control is designed.

## Phase 1 — safe baseline
- [ ] Confirm exact board manufacturer/revision and pinout.
- [ ] Select ESP32-S3 in the build environment; use 16 MB flash only if confirmed by the module/board specification.
- [ ] Confirm PSRAM type and enable the matching setting only when supported by this board.
- [ ] Build a serial-only test before adding camera or modem libraries.
- [ ] Flash through the correct USB connector and save the serial boot log.

## Phase 2 — camera
- [ ] Confirm the OV3660 sensor is supported by the selected camera driver/version.
- [ ] Obtain the exact camera GPIO map from the board schematic; do not copy pin maps from unrelated ESP32-S3 camera boards.
- [ ] Inspect/reseat the FFC with power disconnected.
- [ ] Test camera initialization and one frame before enabling networking.

## Phase 3 — modem
- [ ] Identify the A7670E carrier-board power input and UART logic levels from its documentation.
- [ ] Use a suitable supply with adequate current headroom; share ground with the ESP32-S3.
- [ ] Confirm UART pins and baud rate from the actual wiring.
- [ ] Test basic AT responses, SIM registration, APN, and data connection separately.

## Build environment
Use Arduino IDE-compatible tooling or PlatformIO. On Android, browser-based compilers may have limited board-menu and USB options; if a build cannot expose the required settings, use a reproducible cloud build rather than guessing configuration.

## Current status
No new firmware is assumed to be installed. GPIO mapping, camera detection, modem wiring, and successful compilation are **not yet verified**.
