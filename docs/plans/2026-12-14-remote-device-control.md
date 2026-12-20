# Ravatronix Gateway-First Implementation Plan — Protocol v1.1.3

**Status:** Planning baseline only. No deployment, database migration, firmware flash, or merge is authorized by this plan.

## Goal

Deliver secure remote status, camera viewing, and carefully bounded command handling for Ravatronix across ESP32-S3/A7670E, Backend/Gateway, Supabase, and Android.

## Binding architecture

- Backend/Gateway is the only public Ravatronix application API and WSS surface.
- Android uses Supabase Auth for human sign-in/session refresh, then calls the gateway with the user access token.
- The gateway validates user identity and device ownership; Supabase remains a private backend dependency.
- ESP32 communicates only with the gateway over outbound HTTPS/WSS. It never calls Supabase directly.
- Local firmware retains basic control and safe-stop behavior without internet; advanced AI is online.
- Android is the primary UI; local Web UI is fallback.
- Video is recorded/stored on the phone only. The gateway relays live frames with bounded transient buffers and does not persist video.
- Initial remote command allowlist: `get_status`, `capture_snapshot`. No actuator commands.

## Global constraints

- Preserve stable firmware baseline and existing `network_service.c`.
- Do not alter eFuses, Secure Boot, Flash Encryption, NVS encryption, bootloader, or partition layout in this phase.
- Do not change Supabase Production schema, RLS, Edge Functions, or secrets.
- Do not deploy or activate Railway services.
- Do not put service-role credentials in firmware/APK or logs.
- Do not merge any open PR without explicit user approval.
- Work only in isolated feature/documentation branches; keep the known-good baseline intact.
- Treat all proposed API routes below as placeholders until reconciled with the actual backend source.

## Work sequence

### Phase 0 — Contract and repository reconciliation (current)

- [x] Correct the architecture from direct Supabase access to gateway-first.
- [x] Record that Android Auth is the only direct app-to-Supabase interaction; all device operations go through gateway.
- [x] Record phone-only video recording and no permanent gateway video storage.
- [x] Record that the device bootstrap must not require SNTP.
- [x] Record the SHA-256-hash/HMAC incompatibility as an unresolved design gate.
- [x] Audit the backend REST snapshot routes and Gateway WebSocket routes/authentication in source. Confirmed: `/v1/devices/{device_id}/snapshots`, `/v1/devices/{device_id}/snapshots/latest`, `/v1/camera/device`, and `/v1/camera/watch/{device_uid}`.
- [x] Inspect the Android camera/auth and local MP4 recorder source. Confirmed: Supabase sign-in, user-token WSS viewer handshake, JPEG frame validation, and local MediaCodec/MediaMuxer MP4 pipeline exist on `feat/android-foundation`; README still marks UI wiring and physical-device validation as pending.
- [x] Inspect the camera publisher source on the open camera-stream branch. Its WSS route, device auth JSON, JPEG SOI/EOI checks, 98,304-byte frame ceiling, and start/stop flow match the current Gateway contract; the stream is feature-gated and disabled by default.
- [x] Inspect the stable network service boundary without editing it: readiness currently means PPP/IP only, not trusted system time. The camera WSS client uses certificate-bundle validation, while the optional one-shot network probe owns SNTP/UDP-NTP; a cold-boot trusted-time gate is missing from the stream startup path.
- [ ] Resolve the plaintext-NVS device-key storage blocker and define rotation/recovery. The reviewed firmware feature branch writes the 64-hex device key to NVS, while the default sdkconfig does not enable NVS encryption. Do not treat this as production-secure or alter hardware security settings in this phase.
- [ ] Publish the final three-repository route/schema compatibility matrix with exact source paths, commit SHAs, and test evidence.

**Exit gate:** No implementation begins until the three repositories agree on exact routes, payloads, authentication, session expiry, and error semantics.

### Phase 1 — Device enrollment and authentication design

- [ ] Trace existing device UID, key-hash, provisioning, and fail-closed registration behavior.
- [ ] Choose a device proof primitive compatible with the actual storage/recovery constraints.
- [ ] Define challenge generation, one-time nonce consumption, expiry, replay protection, rate limiting, and error responses.
- [ ] Define device credential provisioning, rotation, revocation, and recovery without irreversible hardware changes.
- [ ] Test initial challenge/session acquisition without relying on SNTP.
- [ ] Define short-lived device session issuance and separate camera/control capabilities.

**Exit gate:** Security review and cross-language golden vectors pass; no plaintext persistent secret is represented as production-secure.

### Phase 2 — Backend/Gateway authorization and session lifecycle

- [ ] Validate human Supabase access tokens server-side.
- [ ] Enforce owner-to-device authorization from trusted database state.
- [ ] Enforce an explicit device-status allowlist. Live schema allows `unregistered`, `offline`, `online`, and `maintenance`; reviewed Gateway code rejects only `unregistered`, so `maintenance` is currently not blocked.
- [ ] Add/verify short-lived viewer and control capabilities.
- [x] Revalidate viewer authorization during long-lived WebSocket sessions (viewer token recheck every 300 seconds is present in PR #4 head).
- [ ] Revalidate device credentials/status during long-lived device sockets; current device key is checked only at connection time, so key rotation/status changes do not terminate an already-open socket.
- [ ] Revoke sessions on user-token expiry, ownership change, device disablement, or key-version change.
- [ ] Keep service-role credentials server-side and redact secrets from logs.
- [ ] Add tests for owner A/B isolation, invalid/expired/revoked sessions, capability mismatch, and rate limits.

**Exit gate:** Gateway authorization tests pass; no client or device direct access to privileged Supabase routes is required.

### Phase 3 — Command broker and local safety contract

- [ ] Define exact command schemas, unique IDs, per-device sequence, expiry, idempotency, lease, retry, and acknowledgement.
- [ ] Verify atomic leasing and duplicate-ack behavior.
- [ ] Start with `get_status` and `capture_snapshot` only.
- [ ] Confirm firmware validates capability, sequence, expiry, and local safety state before any remote command.
- [ ] Confirm reconnect never replays expired or acknowledged commands.
- [ ] Keep local safe-stop and basic control independent of the cloud.

**Exit gate:** Backend, firmware host tests, and Android repository tests prove rejection of unknown, malformed, expired, duplicate, or unauthorized commands.

### Phase 4 — Camera gateway and phone-side recording

- [ ] Verify ESP32-to-gateway WSS authentication and viewer authorization.
- [ ] Verify gateway relays frames using bounded memory and does not persist video.
- [ ] Verify viewer revalidation and stream stop on auth loss.
- [ ] Implement/verify Android manual recording to phone storage only.
- [ ] Define final container/muxing behavior, initially targeting a playable MP4 if supported by the Android implementation.
- [ ] Test interrupted recording, reconnect segmentation, storage exhaustion, and file finalization on a real Android device.
- [ ] Keep snapshot response transient unless a separate storage policy is explicitly approved.

**Exit gate:** A real device stream can be viewed and manually recorded to a playable phone-local file; server storage inspection confirms no permanent video object is created.

### Phase 5 — Cross-repository verification

- [ ] Run backend unit/integration tests.
- [ ] Run Android unit tests and CI build.
- [ ] Run ESP-IDF host tests and safe-profile build without changing hardware gates.
- [ ] Validate exact commit SHAs and workflow conclusions.
- [ ] Perform a staged test-environment review before proposing any Production migration/deployment.
- [ ] Prepare a hardware test plan separately; no flash is performed by CI.

**Exit gate:** Exact-head CI is green across affected repositories, security tests pass, and the remaining physical-board tests are clearly listed.

## Known design blockers

1. **HMAC/hash mismatch:** a SHA-256 hash alone is not the HMAC secret. Select a verifier/storage model before defining device proof.
2. **Device credential storage:** current board security state is unknown. No eFuse, Secure Boot, Flash Encryption, NVS encryption, or partition changes are allowed in this phase.
3. **Challenge without SNTP:** use server-side expiry and a one-time nonce; do not require device wall-clock time for the first challenge exchange.
4. **Short-lived sessions:** device, viewer, and control capabilities must be separate, revocable, and expire.
5. **Gateway route compatibility:** proposed v1.1.3 paths are not assumed to exist. Audit the backend before implementation.
6. **Phone-side MP4:** do not call recording complete until a playable file is finalized and verified on a physical Android device.

## Safety and change policy

Documentation and isolated branch changes are reversible. Keep Production, mainline merges, firmware flashing, hardware security fuses, and persistent database changes outside this plan until separately reviewed and explicitly authorized.
