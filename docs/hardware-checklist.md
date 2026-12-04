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
- [x] Earlier user-provided carrier-board photo/wiring discussion recorded these labels: DTR, NET, 3.8EN, RX, TX, GND, and a 5–12V input. The earlier pin description mapped RX=pin 4, TX=pin 5, GND=pin 6, and 5–12V=pin 7.
- [x] Earlier discussion recorded crossed UART wiring between the modem and ESP32, and successful AT-command interaction was reported in a prior session.
- [ ] Reconcile the exact module marking: an earlier discussion referred to A7670SA, while the current project target is A7670E. Confirm the printed module/carrier revision before applying model-specific electrical limits.
- [ ] Treat the carrier-board 5–12V marking as its stated input range only; verify the exact carrier-board documentation and supply-current requirement before selecting or connecting a supply.
- [ ] Verify UART logic-level tolerance and whether level shifting is present. The carrier-board input-voltage marking does not establish UART logic voltage.
- [ ] Confirm common ground, modem supply polarity, antenna connection, and SIM seating.
- [ ] After the preceding electrical checks, run a controlled AT-only test and capture the serial response.
- [ ] After AT/SIM/network checks pass, enable the cellular gates in a dedicated test build and verify PPP IPv4, DNS, and HTTPS separately.

**Current firmware safety state:** the normal `sdkconfig.defaults` keeps `CONFIG_RAVA_ENABLE_CELLULAR=n`. The electrical confirmation gate also remains disabled. CI's gated cellular profile is compile-only and is not a modem-enabled flash image. Do not enable either gate or flash a modem-enabled image until the exact carrier-board revision, supply requirements, and UART logic levels are verified.

## Power and safety
- [ ] Keep the modem supply separate from weak MCU regulator outputs.
- [ ] Verify polarity before connecting the battery.
- [ ] Do not connect/disconnect FFC or wiring while powered.
- [ ] Add a hardware motor-disable/stop path before enabling remote drive commands.

## Network and security
- [ ] Keep secrets in local environment variables or a secret manager.
- [ ] Require authentication for camera and control APIs.
- [ ] Do not publish raw modem/SIM identifiers or access tokens in repository logs.


## A7670E carrier-board electrical findings (2026-12-02)

- The recorded carrier labels (DTR, NET, 3.8EN, RX, TX, GND, 5–12V) are consistent with a carrier design that accepts a higher input voltage and regulates the modem rail; this is a board-family clue, not proof of the exact PCB revision or its circuit.
- SIMCom A7670-series Hardware Design V1.03 specifies the bare module VBAT operating range as 3.4–4.2 V (typical 3.8 V). Its power section describes transmit bursts up to about 2 A and recommends a supply able to support that peak while keeping VBAT droop within the stated limit. The carrier's 5–12V input must not be confused with the bare module VBAT pins.
- SIMCom A7670-series Hardware Design V1.03 specifies 1.8 V logic for the main UART signals (RXD/TXD) and a 1.8 V digital-I/O domain. Therefore, a bare A7670 UART must not be assumed 3.3 V tolerant.
- A carrier-board listing/manual for a different A7670E carrier can advertise 3.3 V TTL UART, demonstrating that carrier boards may include level conversion. That does not establish that this user's board includes it. No matching schematic or exact manufacturer/revision has yet been identified for the recorded DTR/NET/3.8EN/5–12V board.
- Previously reported successful AT-command exchange is evidence that UART communication worked in that earlier setup; it does not identify the logic voltage, prove level-shifter protection, or establish safe operation across all power states.
- **Decision:** retain the cellular and electrical-confirmation gates disabled in the normal firmware. Do not change UART wiring or flash a modem-enabled build based only on generic A7670 documentation. The remaining hardware evidence needed is the exact PCB/module marking or a legible view of both PCB sides/components/schematic, especially the UART level-shifter and regulator path. The owner has already supplied a prior board photo; do not request it again unless the existing image becomes available for direct inspection and proves unreadable.


## Software-only network diagnostics and staged acceptance plan (2026-12-02)

- [x] Add a read-only PPP link snapshot API exposing IPv4 address, gateway, netmask, and best-effort primary/backup DNS addresses.
- [ ] Verify on the actual board that PPP obtains a non-zero IPv4 address and that the reported DNS entries are plausible. A populated DNS field alone does not prove name resolution.
- [ ] Run a bounded DNS lookup for the configured backend hostname and record success/failure plus elapsed time; do not log SIM identifiers, tokens, or private host credentials.
- [ ] Run an HTTPS request using the ESP certificate bundle with hostname verification enabled. Record TLS result, HTTP status, and bounded timeout; do not bypass certificate validation.
- [ ] Test the backend snapshot POST with a small JPEG and a short-lived runtime token. Confirm the server response and reject non-2xx status codes.
- [ ] Disconnect/reconnect the data session under controlled conditions and verify the supervisor returns to ONLINE, IPv4/DNS are refreshed, and a subsequent HTTPS request succeeds.
- [ ] Run camera capture independently before attempting remote upload; record frame dimensions/length and camera errors such as FB-OVF separately from network failures.

**Acceptance boundaries:** host tests and CI compilation verify software contracts only. DNS, TLS, HTTP, camera upload, and reconnect acceptance require the exact carrier-board electrical gate to be cleared and tests on the physical board. The normal flash profile remains cellular-disabled.
