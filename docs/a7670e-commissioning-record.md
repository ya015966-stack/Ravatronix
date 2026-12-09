# A7670E Hardware Commissioning Record

**Purpose:** collect board-specific evidence before allowing firmware to start the modem. This is a documentation and review record, not a wiring guide.

> **Safety:** The user is a minor. Any electrical inspection or measurement must be performed by a qualified adult using suitable equipment and the exact carrier-board documentation. Do not probe a powered circuit, change wiring, or connect/disconnect the modem as part of this record unless the qualified adult has assessed the setup. Never use an ESP32 GPIO or an unverified USB/power-bank output as a modem supply.

## 1. Identification — do not infer from appearance

| Item | Recorded value |
|---|---|
| Modem module marking | |
| Carrier-board manufacturer / model / revision | |
| Carrier-board documentation URL or file | |
| ESP32-S3 board manufacturer / model / revision | |
| SIM operator (no SIM number or PIN) | |
| Antenna type and connector confirmed by documentation | |

Attach clear photos of the carrier-board front/back and its printed model markings. Cover or remove SIM identifiers, IMEI, phone numbers, QR codes, and any credentials before sharing.

## 2. Power compatibility evidence

Fill these from the exact carrier-board documentation. Do not substitute generic A7670E module specifications for carrier-board input specifications.

| Requirement | Source / page | Verified value |
|---|---|---|
| Carrier-board input voltage range | | |
| Required supply current capability / transmit peak | | |
| Connector polarity and pinout | | |
| On-board regulator / power-path details | | |
| Power-bank or adapter model and documented output mode | | |
| Whether the source supports the required load continuously | | |

**Review outcome:** [ ] documented and compatible  [ ] mismatch  [ ] unknown — keep modem disabled

A power bank shutting down after a few minutes is a failed stability observation. Do not treat it as evidence that the supply is suitable, and do not bypass its protection or auto-shutoff behavior.

## 3. UART electrical compatibility evidence

| Requirement | Source / page | Verified value |
|---|---|---|
| Carrier UART interface voltage / VIH / VIL | | |
| ESP32-S3 GPIO input/output voltage limits (board documentation) | | |
| Level shifting required? If yes, exact approved circuit/module | | |
| UART TX/RX pin mapping at both board connectors | | |
| Common reference/ground arrangement documented | | |
| Baud rate supported by both ends | | |

**Review outcome:** [ ] compatible without level shifting  [ ] approved level shifter documented  [ ] mismatch  [ ] unknown — keep modem disabled

Do not connect UART pins based only on labels such as RX/TX or on a pinout from a different carrier-board revision.

## 4. Firmware configuration gate

The modem-stage profile must continue to satisfy all of the following until Sections 2 and 3 have been reviewed and signed off:

- `CONFIG_RAVA_ENABLE_CELLULAR=y` may remain enabled for compilation.
- `CONFIG_RAVA_MODEM_ELECTRICAL_CONFIRMED` remains unset.
- `CONFIG_RAVA_MODEM_APN=""` remains empty.
- No modem UART, reset, PWRKEY, or supply-control pin is activated at boot.
- No credentials, SIM PIN, IMEI, IMSI, phone number, or device key are added to source control or logs.

## 5. Sign-off

| Review item | Name / role | Date | Result |
|---|---|---|---|
| Carrier-board documentation checked | | | |
| Power compatibility reviewed by qualified adult | | | |
| UART logic compatibility reviewed by qualified adult | | | |
| Firmware gate review | | | |

**Final decision:** [ ] keep locked  [ ] approved for a separately reviewed, supervised bench-test plan

Approval of this record does not by itself authorize enabling the firmware gate. Any future activation requires a separate code review, explicit test plan, and verification of the exact assembled hardware.
