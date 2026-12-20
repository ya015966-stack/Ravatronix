# A7670E Network Service Behavioral Test Design

Date: 2026-12-10
Status: Approved for implementation on an isolated branch

## Intent

Add repeatable behavioral coverage for the reviewed production A7670E `network_service` without importing legacy application startup, camera, audio, backend, or modem-diagnostic components into current `main`.

## Approved architecture

Create a self-contained ESP-IDF test project under `tests/a7670e_network_service_harness/`. It contains:
- the reviewed production `network_service` source and public header, copied from the legacy review branch;
- only the minimal `board_config` dependency;
- the exact `esp_modem 2.0.2` component manifest and ESP-IDF 5.3.2 project configuration;
- a minimal test `app_main.c` that does not start or access physical hardware;
- a small, pure-C policy module used by the production service and compiled by host behavioral tests.

The harness is isolated from the main firmware build. CI may enable compile-time gates solely to compile the gated production code, but it must not create, publish, or flash a firmware artifact.

## Goals

- Test production policy decisions, not a separately reimplemented mock state machine.
- Cover delayed SIM readiness/retry decision, home and roaming registration acceptance, registration timeout/query failures, PPP IP acquisition, PPP loss/error, and command-mode recovery ordering.
- Compile the real ESP-IDF service using ESP-IDF 5.3.2 and `espressif/esp_modem 2.0.2`.
- Preserve current `main`, existing simulator profiles, and the existing AT peer tests.

## Non-goals

- No merge of the legacy feature branch.
- No changes to the production firmware app or hardware defaults.
- No flashable PPP image or hardware flashing.
- No claim that host tests prove PPP framing, LTE registration, IP, DNS, TLS, or sustained connectivity.

## Constraints

- User-confirmed signal mapping: ESP GPIO48 TX -> modem RX; GPIO47 RX <- ESP modem TX; 115200 baud. This does not prove carrier-side voltage compatibility.
- UART1 must have one owner; AT diagnostics cannot concurrently own the UART while ESP-Modem PPP is active.
- APN discrepancy remains unresolved: `rightel` versus `RighTel.MNC020.MCC432.GPRS`. Do not choose based on guesswork.
- User reports that a two-cell series Li-ion source around 8 V with stated 3 A instantaneous current capability (and higher short bursts) did not eliminate intermittent `SIM is not ready`. Treat this as a field observation, not proof that the modem input voltage/current is clean at the device pins. Keep SIM detection and supply integrity as separate diagnostic tracks. No battery wiring instructions belong in this harness.

## Design

A pure-C policy module is shared by the real ESP-IDF service and host tests. It provides the decision points used by production code (registration-state acceptance, SIM readiness retry classification, PPP event-to-service-state transitions, and whether command-mode recovery is required before AT polling). Host tests compile this exact module and assert decisions and transitions. ESP-IDF CI compiles the full production component and its ESP-Modem adapter.

This boundary deliberately does not emulate ESP-Modem transport or PPP. Those remain hardware acceptance tests.

## Acceptance

- Host tests compile and exercise the same policy source included by production `network_service`.
- ESP-IDF 5.3.2 build compiles the real service and ESP-Modem dependency.
- Existing host tests and simulator workflows remain unaffected.
- Documentation clearly distinguishes policy tests from modem/PPP/hardware acceptance.
- Diff against `main` contains only the isolated harness and its documentation/workflow; no production app or hardware defaults are modified.
