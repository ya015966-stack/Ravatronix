# A7670E Network Service Behavioral Tests Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add repeatable behavioral tests for the real A7670E network supervisor without changing production hardware defaults.

**Architecture:** Port the reviewed `network_service` component from the legacy feature branch into a branch based on current `main`. Extract a narrow modem/network operations seam used by the production supervisor, then drive that production policy from deterministic host tests. Keep ESP-Modem transport and PPP framing outside the host fake and label those as hardware acceptance gates.

**Tech Stack:** C, ESP-IDF 5.3.2, `espressif/esp_modem 2.0.2`, pytest/host C test runner, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-10-a7670e-network-service-test-seam-design.md`

## Global Constraints

- Do not merge the legacy feature branch wholesale.
- Preserve production cellular/electrical gates and do not produce a flashable image.
- UART mapping is GPIO48 TX -> modem RX; GPIO47 RX <- modem TX; 115200 baud; electrical voltage still unverified.
- Keep AT diagnostic and PPP from sharing UART1 concurrently.
- Do not choose between `rightel` and `RighTel.MNC020.MCC432.GPRS` without physical known-good evidence.
- A host fake is not proof of PPP framing, LTE, DNS, TLS, or sustained connectivity.

## Review Focus

- SIM reports not-ready transiently: supervisor must retry without guessing/logging a PIN.
- Registration states 1 and 5 are accepted; searching, denied, and query errors must not enter PPP.
- Registration deadline expires: service must back off and retry.
- PPP IP arrives: service becomes online and reports readiness.
- PPP loss/error occurs: readiness clears and command-mode recovery precedes AT polling/reconnect.

---

### Task 1: Port the production service without importing the legacy branch wholesale

**Files:**
- Create/modify: `firmware/esp32_s3/components/network_service/**`
- Modify: `firmware/esp32_s3/main/CMakeLists.txt`, `main/app_main.c`, relevant component manifests and gated sdkconfig options only as required.
- Modify: cellular compile workflow to compile this exact main-based integration.

- [ ] Compare all required production component/config files against current main and port only the minimum dependency closure.
- [ ] Keep default cellular/electrical gates closed; retain the current main baseline and mock profiles.
- [ ] Run the ESP-IDF 5.3.2 compile workflow and inspect the resulting run.

### Task 2: Add a production supervisor test seam (TDD)

**Files:**
- Create: a small policy/operations interface under `firmware/esp32_s3/components/network_service/`
- Modify: `network_service.c` to call the seam while preserving the ESP-Modem production adapter.
- Test: `tests/host/test_network_service_policy.c` (or repository-consistent host test path).

- [ ] Write a test for delayed SIM readiness and verify the test fails because production policy has no injectable boundary.
- [ ] Add the smallest operations seam; production adapter must call the existing ESP-Modem APIs.
- [ ] Run the identical test and confirm it passes.
- [ ] Add registration acceptance tests for home (1), roaming (5), and non-registered/query-error states.
- [ ] Add retry/deadline tests with literal expected state transitions and operation order.

### Task 3: Cover PPP readiness and recovery policy

**Files:**
- Test: extend the same host behavioral test suite.
- Modify: production supervisor/event integration only where tests expose a real defect.

- [ ] Test that PPP IP acquisition transitions to online/readiness.
- [ ] Test that PPP lost-IP and non-zero PPP error clear readiness.
- [ ] Test that a possibly active data mode is returned to command mode before SIM/registration AT operations.
- [ ] Test failed command-mode recovery and bounded retry behavior.

### Task 4: CI and acceptance boundaries

**Files:**
- Modify: `.github/workflows/compile-cellular-ci.yml`
- Modify: `docs/engineering/a7670e-driver-source-audit-2026-12-10.md`
- Modify: `firmware/esp32_s3/README.md`

- [ ] Run host tests and ESP-IDF 5.3.2 compile in CI.
- [ ] Keep the existing AT peer tests and simulator workflow green.
- [ ] Document that PPP transport, carrier registration, IP, DNS, HTTPS, and sustained-link recovery still require separate physical acceptance.
- [ ] Verify the branch diff against main; do not merge PR #14 or the legacy feature branch.

## Verification

- Focused host test command: `python -m pytest tests/host -q` (or the final repository-defined host test command).
- Firmware build: existing cellular compile-only workflow with ESP-IDF v5.3.2.
- Existing regression: `rava-modem-mock-sim.yml` and `rava-s3-core-sim.yml`.
- Completion requires observed red then green for each new behavior, full host suite green, ESP-IDF build green, and explicit hardware-only limitations in docs.
