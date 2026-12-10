# A7670E Network Service Behavioral Harness — Implementation Plan

> Execute task-by-task on the isolated branch. Keep current `main` and production firmware untouched.

**Goal:** Add repeatable behavioral tests for the real A7670E network supervisor.

**Approved architecture:** A standalone ESP-IDF project under `tests/a7670e_network_service_harness/` containing the reviewed production `network_service`, its minimal `board_config` dependency, and a pure-C policy module shared with host tests. No legacy app startup, camera, audio, backend, or diagnostic component is imported.

**Spec:** `docs/superpowers/specs/2026-12-10-a7670e-network-service-test-seam-design.md`

## Global constraints

- Do not merge the legacy feature branch or copy its full application.
- Do not edit the production firmware tree, default hardware gates, pin map, APN, or flash workflows.
- UART mapping: GPIO48 TX -> modem RX; GPIO47 RX <- modem TX; 115200 baud. Electrical level remains unverified.
- Keep AT diagnostic and PPP from sharing UART1 concurrently.
- Do not choose between `rightel` and `RighTel.MNC020.MCC432.GPRS` without known-good hardware evidence.
- User's battery observation (series Li-ion source around 8 V, stated 3 A instantaneous capability, still intermittent SIM-not-ready) is diagnostic context only; it does not prove voltage quality at modem pins.

## Task 1 — Create isolated ESP-IDF harness

- [ ] Create harness project CMake files and minimal `main/app_main.c`.
- [ ] Copy the reviewed production `network_service.c`, public header, CMake manifest, and ESP-Modem component manifest from the legacy branch.
- [ ] Copy only the minimal `board_config` header/CMake component.
- [ ] Add harness defaults with cellular/electrical gates disabled; add a CI-only sdkconfig overlay that enables them for compile coverage only.
- [ ] Verify the harness is not referenced by the production firmware build.

## Task 2 — Extract a shared pure-C policy seam (TDD)

- [ ] Add host tests first for SIM retry classification, registration acceptance (home=1, roaming=5 only), PPP state transitions, and command-mode recovery requirement.
- [ ] Run tests and capture the expected initial failure because the policy module does not yet exist.
- [ ] Implement the smallest pure-C policy module.
- [ ] Wire production `network_service.c` to call the same policy functions at SIM, registration, PPP event, and recovery decision points.
- [ ] Run host tests and confirm green.

## Task 3 — CI compile and regression

- [ ] Add a workflow that runs host behavioral tests and builds the isolated harness with ESP-IDF v5.3.2 and `espressif/esp_modem 2.0.2`.
- [ ] Do not upload build artifacts and do not run flash commands.
- [ ] Ensure current AT mock and S3 core simulator workflows are untouched.
- [ ] Run existing host tests and inspect all changed paths against `main`.

## Task 4 — Document acceptance boundaries

- [ ] Document that policy tests do not prove UART electrical compatibility, SIM detection on the physical carrier, PPP framing, LTE registration, IP, DNS, TLS, or sustained reconnect.
- [ ] Record the unresolved APN discrepancy.
- [ ] Keep the user's power-supply observation as a separate field note, not a root-cause conclusion.

## Verification

- Host tests compile the same policy C file included by the production component.
- ESP-IDF 5.3.2 compile succeeds with CI-only gates.
- Existing project tests/workflows remain unchanged.
- Diff contains only `tests/a7670e_network_service_harness/**`, the dedicated workflow, and the two planning/design docs.
- No flashable artifact is created or published.
