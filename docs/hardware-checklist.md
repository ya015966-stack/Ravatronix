# RAVA Hardware Verification Checklist

## Controller
- [ ] Photograph/record the exact ESP32-S3-N16R8 board label and both USB port labels.
- [x] Firmware target is ESP32-S3; project configuration selects 16 MB flash and 8 MB octal PSRAM.
- [ ] Record the working flash method, selected board, partition scheme, and serial log.

## Camera
- [ ] Confirm the sensor marking and FFC orientation.
- [ ] Confirm the OV3660 GPIO map against the exact board schematic. The firmware currently carries the previously used ESP32-S3-EYE-style map; the Kconfig confirmation flag is not proof of this board's physical wiring.
- [ ] Run a camera-only initialization/capture test on the actual board and retain the serial log.

## A7670E modem — activation gate
- [x] SIM operator confirmed by project owner: Rightel.
- [x] APN configured in the project as `rightel`.
- [x] Firmware integration includes UART DCE setup, SIM readiness, network registration, PPP/IP wait, and reconnect supervision.
- [ ] Identify the exact A7670E carrier-board model/revision and its printed input-voltage range.
- [ ] Verify the carrier board's required supply voltage/current capability from its own documentation. Do not infer this from the A7670E module name or power it from an ESP32 GPIO/weak 3.3 V rail.
- [ ] Verify the carrier board's UART logic-level tolerance and whether level shifting is present.
- [ ] Confirm the physical UART wiring end-to-end. Firmware README lists ESP32 TX GPIO48 and RX GPIO47 as candidates; these are not treated as electrically verified.
- [ ] Confirm common ground, modem supply polarity, antenna connection, and SIM seating.
- [ ] Only after the preceding electrical checks, run a controlled AT-only test and capture the serial response.
- [ ] After AT/SIM/network checks pass, enable the cellular gates in a dedicated test build and verify PPP IPv4, DNS, and HTTPS separately.

**Current firmware safety state:** the normal `sdkconfig.defaults` keeps `CONFIG_RAVA_ENABLE_CELLULAR=n`. The electrical confirmation gate also remains disabled. CI's gated cellular profile is compile-only and is not a modem-enabled flash image. Do not enable either gate or flash a modem-enabled image until the carrier-board power and UART logic levels are verified.

## Power and safety
- [ ] Keep the modem supply separate from weak MCU regulator outputs.
- [ ] Verify polarity before connecting the battery.
- [ ] Do not connect/disconnect FFC or wiring while powered.
- [ ] Add a hardware motor-disable/stop path before enabling remote drive commands.

## Network and security
- [ ] Keep secrets in local environment variables or a secret manager.
- [ ] Require authentication for camera and control APIs.
- [ ] Do not publish raw modem/SIM identifiers or access tokens in repository logs.
