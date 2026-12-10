# A7670E Network Service Behavioral Test Design

Date: 2026-12-10
Status: Proposed implementation on an isolated branch

## Intent

Add meaningful automated behavioral coverage for the real ESP-IDF `network_service` used by the A7670E PPP path. The current main branch contains an AT mock, but does not contain the production `network_service`; the legacy service exists only on `feat/a7670e-uart-pppos-hardening`.

## Goals

- Bring only the reviewed production network-service component and its required configuration/dependency declarations into an isolated integration branch.
- Introduce the smallest explicit seam around modem/network operations so tests exercise the production supervisor decisions rather than a parallel reimplementation.
- Cover delayed SIM readiness, home/roaming registration acceptance, registration timeout/retry, PPP IP acquisition, PPP loss, and reconnect sequencing.
- Keep CI tests separate from hardware acceptance tests.

## Non-goals

- Do not merge the legacy feature branch wholesale.
- Do not change the default production hardware gates, UART pins, baud, APN, or flash behavior.
- Do not claim that a simulated PPP session proves real LTE, carrier registration, DNS, TLS, or sustained connectivity.
- Do not create or publish a flashable PPP image as part of this test work.

## Constraints

- Target ESP-IDF 5.3.2 and the reviewed `espressif/esp_modem 2.0.2` dependency.
- Preserve the user-confirmed signal mapping: ESP GPIO48 TX -> modem RX; ESP GPIO47 RX <- modem TX; 115200 baud. This does not prove carrier-side voltage compatibility.
- Keep UART1 exclusively owned by ESP-Modem while PPP is active; AT diagnostics must not run concurrently.
- Preserve the unresolved APN discrepancy until the known-good physical APN is established.

## Approaches

1. Keep extending the standalone AT peer. Rejected: it would still test a separate state machine, not production `network_service`.
2. Build a full ESP-Modem/PPP emulator immediately. Rejected for the first iteration: the existing simulator's PPP framing and network fidelity are not established.
3. Add a narrow dependency seam to the real service and test the production supervisor policy through it. Recommended: it gives deterministic behavioral coverage while leaving PPP transport acceptance explicitly on hardware.

## Proposed implementation

Port the production service to a branch based on current `main`, without merging the legacy branch. Extract only the supervisor's decision boundary into a small injectable operations interface. Host tests use a deterministic fake at the external modem/network boundary; production builds bind that interface to ESP-Modem and ESP-IDF. CI must compile the real ESP-IDF target and run host behavioral tests.

## Acceptance

- Tests demonstrate a red failure before implementation and green after.
- Tests exercise the production policy code and assert visible state/operation order, not merely fake call counts.
- ESP-IDF 5.3.2 build succeeds.
- Existing main-branch simulator and host tests remain green.
- Documentation clearly separates simulated supervisor behavior from hardware PPP/DNS/HTTPS acceptance.
