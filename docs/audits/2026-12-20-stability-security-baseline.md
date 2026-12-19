# Ravatronix stability and security baseline audit
Date: 2026-12-20
Scope: repository `ya015966-stack/Ravatronix`, default branch `main`, plus the isolated `feature/camera-apsta-wifi-setup` branch. This is an evidence-based audit snapshot, not a production-readiness declaration.

## Executive decision

Do not use either Arduino camera Wi-Fi sketch as a production or trusted-network firmware. Both expose camera routes without authentication. The AP-only sketch also prints its fixed AP password to Serial. The AP+STA sketch adds an unauthenticated Wi-Fi credential provisioning page and persists the supplied hotspot credentials in NVS. Keep these sketches isolated as development/diagnostic examples until a security-hardened replacement is implemented and tested.

The repository needs a single, evidence-backed capability matrix. Several existing README/checklist statements are stale relative to previously captured physical-board test logs; conversely, simulator results must not be presented as hardware validation.

## 1. Camera Wi-Fi security findings

Reviewed:
- `firmware/esp32_s3/camera_wifi_ap/camera_wifi_ap.ino` on `main`
- `firmware/esp32_s3/camera_wifi_ap_sta/camera_wifi_ap_sta.ino` on `feature/camera-apsta-wifi-setup`

### AP-only sketch — confirmed findings

- AP password is a source-code constant. It is not a build-time secret or provisioned per device.
- The AP password is printed to Serial during startup.
- `/stream` and `/capture` are registered without an authentication gate.
- The stream handler sets `Access-Control-Allow-Origin: *`. CORS is not authentication and does not prevent non-browser clients from requesting the endpoint.
- URI registration return values are ignored, so a partially registered server can be reported as ready.
- There is no explicit cap for concurrent stream clients in this sketch.

### AP+STA sketch — confirmed findings

- AP password remains a source-code constant.
- `/stream` and `/capture` remain unauthenticated; stream CORS is still `*`.
- `/wifi` and POST `/wifi-save` are unauthenticated. Any client able to reach the AP can attempt to replace the saved hotspot SSID/password.
- Supplied hotspot credentials are persisted in Preferences/NVS. This is expected for provisioning, but currently there is no authenticated provisioning session, ownership check, or explicit reset/re-provisioning gate.
- The AP+STA sketch checks URI registration results, unlike the AP-only sketch, but a registration failure returns false without stopping the already-started HTTP server.
- Internet reachability is checked using plain HTTP to example.com. This is a connectivity probe, not proof of secure backend connectivity.

### Required remediation before production

1. Remove all fixed credentials and never print secrets. Production builds must fail closed if required provisioning is missing.
2. Require authenticated, short-lived access for every camera and provisioning route; do not rely on CORS or AP password alone.
3. Restrict CORS to explicitly configured trusted origins where browser access is needed; otherwise omit CORS headers.
4. Add connection limits, bounded capture/stream lifetimes, and consistent cleanup on every error path.
5. Make Wi-Fi provisioning a deliberate physical/local onboarding flow with a time-limited provisioning window and authenticated writes.
6. Separate `dev`, `bench`, and `production` build profiles; make insecure development mode visibly explicit and impossible to select accidentally in release builds.
7. Add automated tests for unauthenticated rejection, valid authentication, invalid/expired credentials, provisioning lockout, and stream disconnect cleanup.

Do not simply add HTTP Basic authentication and call the device production-secure: the sketches serve plain HTTP. Authentication transport and threat model must be selected deliberately. The intended Ravatronix product path remains cellular-to-authenticated-backend, not a publicly reachable camera web server.

## 2. Evidence-based capability matrix

Statuses:
- `hardware-verified-limited`: a real-board test was recorded, but coverage is narrow and must not imply long-duration or production validation.
- `ci-verified`: automated build/test passed; this does not establish hardware behavior.
- `simulator-only`: verified only in a simulator/mock environment.
- `implemented-unverified`: code exists, but relevant test evidence is missing.
- `not-verified`: no sufficient evidence currently available.

| Capability | Current evidence/status | Remaining proof |
|---|---|---|
| ESP32-S3 boot | hardware-verified-limited; prior serial logs from the physical ESP32-S3-N16R8 | repeatable cold/warm boot and reset-cause soak |
| PSRAM | hardware-verified-limited; physical 8 MB PSRAM detected and allocation/readback previously passed | repeat under final integrated firmware and memory pressure |
| OV3660 identification | hardware-verified-limited; sensor PID 0x3660 observed on physical board | repeat after final pin-map/driver freeze |
| OV3660 JPEG capture | hardware-verified-limited; physical 640x480 JPEG captures recorded | sustained capture, buffer ownership, error/recovery tests |
| Camera Wi-Fi routes | implemented-unverified and security-incomplete | auth, concurrency, timeout, and disconnect tests; do not use in production |
| A7670E UART/AT | hardware-verified-limited; real modem AT/registration logs exist | repeat with recorded carrier-board revision and electrical-level evidence |
| LTE/PPP | hardware-verified-limited; previous PPP IPv4, DNS, SNTP and HTTPS 200 success recorded | long-duration session, power interruption, loss-of-signal and reconnect matrix |
| A7670E mock state machine | simulator-only; dedicated esp32sim workflow and deterministic AT peer | retain as regression coverage; never label as modem hardware validation |
| ESP32-S3 core simulator | simulator-only; dedicated esp32sim workflow | physical baseline remains separately required |
| Authenticated camera gateway | implemented in a feature branch; backend CI was not reliably verified in the latest private-repo attempts | passing backend CI, live deployment readiness, authenticated device/viewer E2E |
| Android viewer/recorder | ci-verified; unit tests and debug APK build passed in run 50536729610 | install on physical Android, live gateway stream and phone-only MP4 lifecycle |
| Android USB protocol | ci-verified at protocol/parser level | USB host transport, board console selection, permissions and physical pairing |
| Full device-to-phone stream | not-verified end-to-end | real board -> cellular -> gateway -> Android, including reconnect |
| Production release | not-verified / not-ready | complete hardware, security, CI, backend and mobile release gates |

The hardware evidence above is drawn from previously captured project test logs. Re-run the relevant checks when changing firmware, pin maps, modem power, camera driver, or build profile.

## 3. CI audit — confirmed issues on `main`

### Branch-coupled paths and package consistency

- The default `main` tree does not contain `firmware/esp32_s3/tests/host` or `firmware/esp32_s3/tools/package_flash_parts.py`. However, these paths do exist on the specific branches checked out by the existing workflows: `feat/firmware-integration` contains host tests, and `fix/a7670e-at-diagnostic-build` contains both host tests and its package script. Therefore, the original workflow references are **not unconditionally broken**; they are tightly coupled to those branches.
- `.github/workflows/build-ravatronix-firmware.yml` explicitly checks out `feat/firmware-integration` even when manually dispatched from another branch. This is a pinned-branch build, not a build of the selected branch. The workflow should be renamed/documented accordingly or expose the target ref as an explicit input.
- The AT diagnostic package script on `fix/a7670e-at-diagnostic-build` creates the ZIP before the workflow overwrites `FLASH-INSTRUCTIONS.txt` and regenerates `SHA256SUMS.txt` in the folder. The uploaded folder and ZIP can therefore contain different instructions/checksums. This is a confirmed packaging consistency defect.
- Manual dispatch from `main` is unsafe as a build assumption because the branch-specific source tree and helper paths are not present there. Dispatch should be limited/documented to the intended branch or use an explicit target ref.

These are branch-coupling and artifact-consistency issues, not evidence that the C firmware itself fails to compile. Keep the host tests; repair packaging order and make the target ref explicit rather than silently skipping validation.

### Workflow consistency and trigger gaps

- `build-idf-serial-test.yml` uses ESP-IDF v5.5.5, while the project's documented integrated baseline is v5.3.2. The difference must be intentional and documented, or aligned.
- The serial-test workflow packages QIO while the previously tested integrated board profile uses DIO. Keep profile-specific flash settings explicit; do not treat artifacts as interchangeable.
- `build-esp32s3.yml` has a push path filter and manual dispatch, but no pull-request trigger.
- The mock and simulator workflows are valuable separate checks. Preserve their labels as simulator-only.
- The diagnostic workflow's safety gate for UART electrical-level confirmation is valuable and should remain.

## 4. Configuration and release requirements

For every build artifact, record:
- repository, branch, commit SHA, workflow run URL;
- ESP-IDF or Arduino core version and toolchain version;
- target chip, flash size/mode/frequency, PSRAM mode/size;
- partition table and image offsets;
- profile name (`dev`, `bench`, `hardware-test`, or `production`);
- whether the result is host, simulator, or physical hardware validated.

Secrets (Wi-Fi passwords, device keys, SIM PINs, API tokens and private certificates) must never be committed or printed. Keep example configuration files non-secret and provide local-only secret provisioning.

## 5. Ordered work plan

1. Quarantine camera Wi-Fi sketches as development-only; implement route authentication and secure provisioning in a separate branch.
2. Repair the two workflows with missing `tests/host` and `tools/package_flash_parts.py` references, and make the integrated target ref explicit.
3. Publish and maintain this capability matrix from actual logs and workflow artifacts.
4. Separate host tests, simulator tests, firmware builds and physical hardware test records.
5. Repeat the physical board validation with one frozen firmware commit and a structured test record.
6. Only after these gates, validate the cellular gateway and Android viewer end-to-end.
7. Do not merge experimental branches into `main` or deploy services as part of this audit.

## 6. Current conclusion

Ravatronix is beyond a purely simulated prototype: physical ESP32-S3/PSRAM, OV3660 capture, and A7670E/PPP connectivity have previously been demonstrated in limited tests. It is not yet a production-ready integrated system. The highest-risk immediate issues are the unauthenticated legacy camera Wi-Fi routes, stale CI path references, and the absence of a repeatable full-chain hardware-to-Android validation.
