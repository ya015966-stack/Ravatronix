# Ravatronix Remote Device Control Implementation Plan

> **For agentic workers:** Use the host's available task-by-task implementation workflow. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Enable secure remote ownership enrollment and cellular command delivery between the Android app, Supabase, and the ESP32-S3/A7670E device.

**Architecture:** The Android app uses Supabase Auth and authenticated Edge Functions to enqueue owner-authorized commands. The ESP32-S3 initiates outbound HTTPS requests over A7670E/PPP, authenticates with an on-device ECDSA P-256 key, polls a Postgres-backed queue, and acknowledges execution. HTTPS polling is authoritative; Realtime may later be an app refresh hint only.

**Tech Stack:** Kotlin/Android, Jetpack Compose, Supabase Auth/Postgres/Edge Functions, TypeScript/Deno, ESP-IDF 5.3.2, FreeRTOS, mbedTLS, A7670E PPP.

## Global Constraints

- Preserve Build10 commit `b9c14efb60896f3d1572556f311afa48488e3f2d` as the firmware baseline; do not overwrite or merge it.
- Do not merge any open PR without explicit user approval.
- Keep `register-device` fail-closed until secure owner-authenticated provisioning is complete.
- Never put service-role keys, device private keys, claim credentials, or signing secrets in Android assets, firmware source, GitHub, or logs.
- Device UID is an identifier, not an authenticator.
- BLE bonding and BOOT-window activation do not by themselves prove ownership.
- Device requests must use HTTPS certificate validation and signed requests with replay protection.
- Keep existing `ingest-telemetry` v3 and `upload-camera-snapshot` v2 compatible until a staged migration is reviewed.
- v1 command allowlist is `get_status` and `capture_snapshot` only. No motor or actuator command.
- No production database migration or Edge Function deployment until the migration and authorization tests pass and are explicitly reviewed.

---

### Task 1: Secure device identity and owner claim

**Files:**
- Create: `firmware/esp32_s3/components/device_identity/CMakeLists.txt` (proposed)
- Create: `firmware/esp32_s3/components/device_identity/include/device_identity.h` (proposed)
- Create: `firmware/esp32_s3/components/device_identity/device_identity.c` (proposed)
- Modify: `firmware/esp32_s3/main/CMakeLists.txt` (observed)
- Modify: `firmware/esp32_s3/main/Kconfig.projbuild` (observed)
- Create: `supabase/functions/claim-device/index.ts` (proposed in the backend source repository; repository path must be confirmed before implementation)
- Test: device identity unit tests and Edge Function claim tests (proposed)

**Interfaces:**
- Produces `device_identity_init()`, `device_identity_get_uid()`, `device_identity_get_public_key()`, and `device_identity_sign()`.
- Device key algorithm: ECDSA P-256/SHA-256; public key encoded as DER SubjectPublicKeyInfo.
- Claim flow consumes an authenticated user JWT, a one-time claim credential or local enrollment state, and a server challenge; produces a single owner/device binding.

- [ ] Add failing tests for UID formatting, keypair creation, public-key export, challenge signature verification, one-time claim replay, expired claim, and already-owned device.
- [ ] Run focused tests and confirm missing identity/claim behavior fails.
- [ ] Implement key generation and key storage behind explicit hardware-security configuration gates. Require Secure Boot v2 and flash/NVS encryption verification before production key persistence is enabled.
- [ ] Implement claim validation so only a valid authenticated owner plus a one-time claim credential and valid device proof can bind a device. Reject UID-only claims and any attempt to overwrite an existing owner.
- [ ] Verify all identity and claim tests pass; verify private key bytes never appear in logs or exported firmware diagnostics.
- [ ] Run ESP-IDF component build and Edge Function tests.
- [ ] Commit this independently passing deliverable.

### Task 2: Device signed HTTPS client and command polling

**Files:**
- Modify: `firmware/esp32_s3/components/backend_client/CMakeLists.txt` (observed)
- Modify: `firmware/esp32_s3/components/backend_client/backend_client.c` (observed)
- Modify: `firmware/esp32_s3/components/backend_client/include/backend_client.h` (observed)
- Create: `firmware/esp32_s3/components/command_client/command_client.c` (proposed)
- Create: `firmware/esp32_s3/components/command_client/include/command_client.h` (proposed)
- Modify: `firmware/esp32_s3/main/app_main.c` (observed)

**Interfaces:**
- `command_client_poll(command_batch_t *out, int timeout_ms)`
- `command_client_ack(const command_result_t *result, int timeout_ms)`
- Signed request headers and canonical signing bytes are defined in `docs/remote-control-protocol-v1.md`.
- The existing JPEG upload interface remains compatible during v1.

- [ ] Add golden-vector tests for canonical request bytes and ECDSA signatures, including empty body, JSON body, newline/path encoding, and SHA-256 digest.
- [ ] Add parser tests for empty queue, two allowed commands, unknown command, malformed JSON, oversized response, expired command, and duplicate command UUID.
- [ ] Confirm the tests fail before implementation.
- [ ] Implement bounded HTTPS POST, certificate-bundle validation, signed headers, strict response parsing, and idempotent command dispatch. Use a bounded response buffer and never log credentials/signatures.
- [ ] Integrate a command task only when cellular and device-identity configuration gates are enabled; preserve safe defaults.
- [ ] Verify signature vectors match the TypeScript verifier and run `idf.py build`.
- [ ] Run a board test proving PPP reconnect, SNTP gating, signed poll, and acknowledgement without heap growth.
- [ ] Commit this independently passing deliverable.

### Task 3: Supabase command queue and authenticated endpoints

**Files:**
- Create: the migration file returned by `supabase migration new device_commands` (proposed; use the exact CLI-generated path and timestamp rather than hand-authoring either)
- Create: `supabase/functions/_shared/device-signature.ts` (proposed)
- Create: `supabase/functions/enqueue-device-command/index.ts` (proposed)
- Create: `supabase/functions/device-command-poll/index.ts` (proposed)
- Create: `supabase/functions/device-command-ack/index.ts` (proposed)
- Modify: `supabase/functions/ingest-telemetry/index.ts` only in a separately reviewed compatibility migration, not as part of the initial queue change.

**Interfaces:**
- App enqueue endpoint requires user JWT and checks `devices.owner_id == auth.uid()`.
- Device poll and ack endpoints set `verify_jwt=false` but independently validate ECDSA signature, timestamp, nonce, device state, and command/device relationship.
- Queue fields, status transitions, idempotency, and expiry are defined in `docs/remote-control-protocol-v1.md`.

- [ ] Add tests for invalid signature, stale timestamp, duplicate nonce, unknown device, revoked key, wrong owner, unsupported command, malformed payload, and body-size limit.
- [ ] Add queue tests for atomic claim under concurrent polls, lease timeout, command expiration, duplicate idempotency key, duplicate acknowledgement, and wrong-device acknowledgement.
- [ ] Confirm the security tests fail against the missing endpoints/schema.
- [ ] Implement migration with RLS enabled, unique constraints, indexes, a private replay-nonce store, and atomic command leasing. Deny direct client writes to the queue.
- [ ] Implement app and device endpoints with strict request/response schemas and bounded results. Use service-role access only inside Edge Functions after authorization checks.
- [ ] Run Deno tests, apply the migration only in an isolated/test database, then run Supabase security/performance checks.
- [ ] Verify owner A cannot enqueue, poll, inspect, or acknowledge owner B's commands.
- [ ] Commit this independently passing deliverable.

### Task 4: Android remote-control UI and integration

**Files:**
- Modify: `app/src/main/AndroidManifest.xml` (observed)
- Modify: `app/build.gradle.kts` (observed)
- Modify: `app/src/main/java/com/rava/assistant/ui/RavaApp.kt` (observed)
- Modify: `app/src/main/java/com/rava/assistant/MainActivity.kt` (observed)
- Create: `app/src/main/java/com/rava/assistant/data/DeviceCommandRepository.kt` (proposed)
- Create: `app/src/main/java/com/rava/assistant/ui/DeviceControlViewModel.kt` (proposed)

**Interfaces:**
- `enqueueCommand(deviceId, commandType, payload, idempotencyKey)`
- `observeCommand(commandId)`
- `refreshDeviceStatus(deviceId)`
- UI exposes only `get_status` and `capture_snapshot` in v1.

- [ ] Add repository/ViewModel tests for signed-out state, non-owner device, offline device, command queued, success, failure, expiry, retry, and duplicate tap/idempotency.
- [ ] Confirm tests fail before repository/UI integration.
- [ ] Implement repository calls using the signed-in Supabase session; do not place a service-role key or device credential in the app.
- [ ] Add status, connection freshness, pending-command, success/failure, and camera-snapshot actions to the existing robot dashboard.
- [ ] Disable commands while ownership is unverified, the device is offline/stale, or a previous non-idempotent action is pending.
- [ ] Run `./gradlew testDebugUnitTest` and the existing Android CI build; verify the application ID remains `com.rava.assistant.control.v2` and signing fingerprint is unchanged.
- [ ] Commit this independently passing deliverable.

## Open decisions that affect rollout

- Whether the device will ship with a one-time QR claim credential, or the first claim will require a local BOOT enrollment window. A remote first claim without a pre-issued credential is not secure.
- Exact ESP32-S3 Secure Boot v2, flash encryption, and NVS encryption state on the supplied board must be verified before production device-key storage is approved.
- Poll interval, command lifetime, and lease timing are initial engineering recommendations in the protocol document and must be tuned against the SIM/data plan and real-board latency.
- The current backend source repository and its migration/test conventions must be confirmed before adding the proposed Supabase source files.


## Security design checkpoint (completed research; implementation blocked on hardware)

- ESP32-S3 supports dedicated ECDSA signing for P-256 through mbedTLS when `CONFIG_MBEDTLS_HARDWARE_ECDSA_SIGN` is enabled. It requires the private key in an eFuse key block with purpose `ECDSA_KEY`; this is an irreversible provisioning decision. The separate Digital Signature (DS) peripheral is RSA-based. Do not conflate the two.
- The two P-256 candidates are therefore: hardware ECDSA signing with a provisioned eFuse key, or software ECDSA with the private key stored in encrypted NVS. The first requires a reviewed eFuse provisioning and recovery process; the second protects at rest but does not make the key non-exportable while firmware is running.
- ESP-IDF 5.3.2 also documents HMAC-peripheral NVS encryption. It uses an eFuse HMAC key block, so key-block availability, provisioning, and recovery must be reviewed before activation.
- Secure Boot v2, Flash Encryption release mode, NVS encryption, OTA signing, and recovery must be evaluated as one production lifecycle. Do not change sdkconfig, partitions, bootloader settings, or eFuses as part of this software-only stage.
- Hardware is currently unavailable. Therefore no actual eFuse report, key generation, QR issuance, device registration, firmware modification, Supabase migration, or deployment is included in this checkpoint.

### Software verification delivered separately
- A non-deployed P-256 verifier and tests are being added in `ya015966-stack/Rava_smartbot_agent`, PR #11.
- Canonical signing bytes bind the device UID, uppercase HTTP method, exact path/query, Unix timestamp, 16-byte nonce, and SHA-256 digest of the exact body bytes.
- Device-side DER ECDSA signatures are converted to WebCrypto's 64-byte P1363 representation before signature verification.
- Timestamp-window and nonce-replay behavior are tested. The nonce callback remains an adapter seam; production requires an atomic persistent insert with a unique `(device_id, nonce)` constraint.
- The helper is not imported into a deployed Edge Function. `register-device` remains fail-closed and `ingest-telemetry` remains unchanged.

### Next hardware-dependent work
- [ ] Inspect the exact board schematic and read-only eFuse state when the board is physically available.
- [ ] Decide between eFuse-backed hardware ECDSA signing and encrypted-NVS software P-256; document recovery before provisioning.
- [ ] Implement a persistent atomic nonce store and connect the verifier to a new device-authenticated endpoint only after the backend migration and authorization tests are reviewed.
- [ ] Keep production claim and command endpoints disabled until trusted public-key registration and hardware key protection are demonstrated on the actual board.
