# A7670E Network Service Behavioral Harness — Implementation Plan

> Executed on isolated branch `test/a7670e-network-service-behavior-2026-12-10`. Current firmware `main` remains untouched.

**Goal:** Add repeatable behavioral tests for the real A7670E network supervisor.

**Approved architecture:** A standalone ESP-IDF 5.3.2 project under `tests/a7670e_network_service_harness/` containing the reviewed production `network_service`, its minimal `board_config` dependency, and a pure-C policy module shared with host tests. No legacy app startup, camera, audio, backend, or diagnostic component is imported.

**Spec:** `docs/superpowers/specs/2026-12-10-a7670e-network-service-test-seam-design.md`

## Global constraints

- [x] Do not merge the legacy feature branch or copy its full application.
- [x] Do not edit the production firmware tree, default hardware gates, pin map, APN, or flash workflows.
- [x] Preserve GPIO48 TX -> modem RX; GPIO47 RX <- modem TX; 115200 baud. Electrical level remains unverified.
- [x] Keep AT diagnostic and PPP from sharing UART1 concurrently.
- [x] Do not choose between `rightel` and `RighTel.MNC020.MCC432.GPRS` without known-good hardware evidence.
- [x] Record the user's battery observation as diagnostic context only, not as proof of clean modem-rail power.

## Task 1 — Create isolated ESP-IDF harness

- [x] Create harness project CMake files and minimal `main/app_main.c`.
- [x] Copy the reviewed production `network_service.c`, public header, CMake manifest, and ESP-Modem component manifest from the legacy branch.
- [x] Copy only the minimal `board_config` dependency.
- [x] Add harness defaults with cellular/electrical gates disabled; add a CI-only sdkconfig overlay that enables them for compile coverage only.
- [x] Verify the harness is not referenced by the production firmware build; the branch diff contains only the isolated harness, its workflow, and plan/spec docs.

## Task 2 — Extract a shared pure-C policy seam

- [x] Add host tests for SIM retry classification, home/roaming registration acceptance, query failures, registration deadline, PPP state transitions, command-mode recovery requirement, and retry backoff.
- [x] Implement the pure-C policy module.
- [x] Wire production `network_service.c` to call the same policy functions at SIM, registration, PPP event, recovery, and retry decision points.
- [x] Run the host behavioral tests successfully in GitHub Actions.

**TDD note:** A strict red-first cycle was not recorded before the initial implementation. The observed failed CI runs were caused by a missing include path and then an incorrect deadline assertion; they were corrected. The final green run is verified, but this work is not represented as a recorded red-green TDD cycle.

## Task 3 — CI compile and regression boundary

- [x] Add a workflow that runs host behavioral tests and builds the isolated harness with ESP-IDF v5.3.2 and `espressif/esp_modem 2.0.2`.
- [x] Do not upload build artifacts and do not run flash commands.
- [x] Keep current AT mock and S3 core simulator workflows untouched.
- [x] Inspect the branch diff against `main`.

## Task 4 — Document acceptance boundaries

- [x] Document that policy tests do not prove UART electrical compatibility, physical SIM detection, PPP framing, LTE registration, IP, DNS, TLS, or sustained reconnect.
- [x] Record the unresolved APN discrepancy.
- [x] Record the user's power-supply observation as a field note, separate from root-cause conclusions.

## Verification record

- GitHub Actions run: https://github.com/ya015966-stack/Ravatronix/actions/runs/48527875658
- Host marker: `A7670E_NETWORK_POLICY_TESTS=PASS`.
- ESP-IDF marker: `A7670E_NETWORK_SERVICE_IDF_COMPILE=PASS`.
- Logs confirm both `network_service.c` and `network_service_policy.c` compiled and linked under ESP-IDF v5.3.2.
- The workflow explicitly confirms no firmware artifact is uploaded and no flash command is run.
- Branch comparison: 0 commits behind `main`; 19 changed files, all added under the isolated harness, dedicated workflow, and planning/spec documentation.

## Remaining hardware acceptance

This software harness does not prove carrier-side voltage compatibility, SIM detection on the physical carrier, network registration, PPP framing/IP, DNS, HTTPS, or sustained reconnect. Those remain separate physical acceptance gates. The harness must not be flashed to the device.
