# A7670E Production Driver Source Audit — 2026-12-10

## Purpose

Compare the isolated `rava_modem_mock` test with the production ESP-IDF cellular service found on the legacy feature branches. This is a source review only. No production firmware was changed, built, flashed, or tested on physical hardware during this audit.

## Repositories and revisions reviewed

- Current `main`: `f368112d760bcdcd14b6b60e2cdaa5f469f28f2a`.
- Production service source: branch `feat/a7670e-uart-pppos-hardening`.
- Hardware PPP test profile: branch `feat/a7670e-pppos-test-firmware`.
- The hardening branch compares as 182 commits ahead and 74 behind `main`; the PPP test branch compares as 205 ahead and 74 behind. These branches are substantially diverged and must not be merged wholesale without reconciliation.
- The production branch declares `espressif/esp_modem: 2.0.2` and ESP-IDF `>=5.3.2,<5.4.0`.

## Production architecture found

The feature branch contains:

- `components/modem_at_diagnostic`: UART AT preflight / passthrough code.
- `components/network_service`: ESP-Modem DTE/DCE, ESP-NETIF PPP interface, event handlers and a FreeRTOS supervisor task.
- `main/app_main.c`: feature-gated startup; AT diagnostic and cellular networking are separate compile-time paths.
- `sdkconfig.ci-cellular`: CI-only compile profile.
- `sdkconfig.pppos-test`: hardware PPP test profile; it disables the interactive AT diagnostic so PPP owns UART1 exclusively.

The production service configures UART1, TX GPIO48, RX GPIO47, 115200 baud, and supplies the configured APN to `ESP_MODEM_DCE_DEFAULT_CONFIG`. It waits for SIM readiness, polls network registration, switches the modem to data mode, waits for `IP_EVENT_PPP_GOT_IP`, and monitors PPP loss/error events.

## Positive findings

1. SIM readiness is checked through the ESP-Modem API. A not-ready SIM causes a retry; the implementation does not guess or log a SIM PIN.
2. Registration accepts home and roaming states (1 and 5) and uses a bounded registration deadline with periodic polling.
3. PPP startup has a bounded IP-acquisition timeout.
4. Retry delay grows from 5 seconds to a 60-second cap and resets after a successful PPP connection.
5. The supervisor attempts to return the modem to command mode before issuing SIM/registration queries after a failed or lost PPP session.
6. PPP error events and lost-IP events wake the supervisor for recovery.
7. The service exposes a small state API and a snapshot of IPv4, gateway, netmask and DNS values.
8. The CI cellular profile is explicitly described as compile-only and does not publish a flash artifact.

## Important gaps and risks

### 1. The successful mock does not execute the production driver

The current `rava_modem_mock` firmware implements its own small AT state machine. It does not link `network_service`, `esp_modem`, or exercise the production supervisor. Its PASS result proves the isolated UART/AT mock path only. It does not prove that ESP-Modem 2.0.2 handles the A7670E's actual command responses or that PPP negotiation succeeds.

### 2. UART pin mapping is still provisional

The feature-branch board profile defines TX GPIO48 / RX GPIO47, but its own comment says modem UART GPIOs and carrier electrical levels remain provisional. The mock and CI tests reuse those constants; that is not physical pinout validation. Do not treat the mapping as hardware-confirmed or flash a PPP image on that assumption.

The carrier-board UART voltage must also be verified independently. A raw module UART must not be connected directly to ESP32 GPIO unless the carrier board provides the required level conversion.

### 3. APN differs between profiles

The general defaults and AT diagnostic workflow use `rightel`, while the dedicated PPP hardware-test profile uses `RighTel.MNC020.MCC432.GPRS`. This audit does not establish which value is correct for the user's active SIM and carrier configuration. Preserve the APN from a known successful physical PPP run; do not silently replace it based on a profile file.

### 4. CI coverage is compile-time, not behavioral

The cellular CI workflow compiles the production source with modem feature gates enabled, but the inspected workflow does not run the production supervisor against a modem peer. The isolated mock tests are separate. A successful compile therefore does not validate retry sequencing, mode recovery, PPP events, IP acquisition, or reconnect behavior in `network_service`.

### 5. AT diagnostic and PPP UART ownership must remain exclusive

The PPP test profile correctly disables the AT diagnostic/passthrough path. Keep that separation: the diagnostic UART reader and ESP-Modem DTE must never own UART1 simultaneously.

### 6. PPP online state is not an end-to-end internet health check

The service marks the link online after the PPP IP event. That is a valid link-layer milestone, but it does not by itself prove DNS, TLS/HTTPS, or sustained connectivity. Keep those as separate acceptance checks.

## Comparison: current mock versus production service

| Behavior | Current mock | Production service source | Evidence status |
|---|---|---|---|
| UART framing and AT request/response | Yes | Uses ESP-Modem DTE | Mock tested; production not peer-tested |
| SIM not-ready retry | Hand-written scenario | `esp_modem_read_pin` + supervisor retry | Separate implementations |
| Registration polling | Hand-written scenario | ESP-Modem registration API | Separate implementations |
| PPP data-mode transition | No | `esp_modem_set_mode(DATA)` | Not simulated |
| PPP IP acquisition | No | `IP_EVENT_PPP_GOT_IP` | Compile path only |
| PPP loss/error recovery | No | Event-driven supervisor | Source-reviewed only |
| DNS/HTTPS | No | Not part of this service's online transition | Must be separately verified |

## Recommended next stage

Do not merge either legacy feature branch wholesale and do not produce a new flashable PPP image yet.

1. Reconcile the production component files against current `main`, preserving newer core-baseline and modem-mock work.
2. Add a test seam or a dedicated integration profile that exercises the actual production `network_service` code, rather than duplicating its retry logic in a mock-only application.
3. Extend the deterministic modem peer to cover the ESP-Modem initialization commands, delayed SIM readiness, registration, data-mode transition, PPP negotiation/disconnect, and reconnect. If the simulator cannot faithfully model PPP framing, explicitly stop at the highest validated boundary and keep PPP hardware validation separate.
4. Add behavioral assertions for SIM retry, registration timeout, PPP IP timeout, PPP loss/error, command-mode recovery, and retry backoff.
5. Verify the real carrier UART pin map, UART voltage, carrier power-input specification and the APN from known-good hardware evidence before enabling a flashable profile.
6. On hardware, record separate evidence for SIM readiness, registration, PPP IPv4, DNS, HTTPS and sustained operation. Do not infer one layer from another.

## Decision

**Status: source reviewed; integration not approved yet.** The production service has a reasonable recovery-oriented structure and is worth retaining, but the branch divergence, provisional UART mapping, APN discrepancy, and absence of behavioral tests against the actual production service must be resolved first.


## Hardware clarification recorded after source audit

The user confirmed the current ESP32-S3 UART wiring as:

- ESP32-S3 GPIO48 (TX) -> modem/carrier RX.
- ESP32-S3 GPIO47 (RX) <- modem/carrier TX.
- UART speed used by the current diagnostic/mock profile: 115200 baud.

This confirms the user's stated signal mapping and matches the isolated mock profile. It does **not** independently verify carrier-board electrical levels, level shifting, connector pin labels, or the raw module UART voltage. Keep those as separate hardware checks before enabling a flashable PPP profile.
