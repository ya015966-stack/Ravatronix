# Ravatronix Gateway Protocol v1.1.3

**Status:** Architecture and contract proposal; not deployed or approved for production.  
**Supersedes:** The direct-to-Supabase topology in protocol v1.  
**Firmware baseline:** Preserve the known stable firmware and `network_service.c`; do not change the baseline as part of this document revision.  
**Scope:** Device enrollment/authentication, gateway sessions, Android authorization, remote commands, live camera transport, and failure behavior.

## 1. Binding architecture decisions

1. **Backend/Gateway is the only public Ravatronix application surface.** Supabase remains a private data/auth dependency behind the backend. Do not expose Supabase Edge Function routes as the device or app command API.
2. **Android is the primary UI.** The Android app authenticates the human with Supabase Auth, then calls the Ravatronix Backend/Gateway using the user's access token. The gateway validates the token and enforces device ownership/capabilities.
3. **ESP32-S3 communicates only with the Backend/Gateway** over outbound HTTPS and WSS through the A7670E cellular link. It does not call Supabase directly and never receives a Supabase service-role key.
4. **Supabase is not a public device endpoint.** The backend uses its server-side credentials to access database/auth services after authorization. Service-role credentials stay server-side.
5. **Hybrid local-first behavior:** local firmware retains basic control, monitoring, and safe-stop behavior. Remote AI and advanced services are online capabilities, not prerequisites for safe local operation.
6. **Camera privacy:** live frames are relayed to the authenticated phone. Video recording is performed and stored on the phone only. The gateway must not persist video files; any in-memory relay buffers are bounded and short-lived.
7. No production deployment, database migration, firmware flash, merge, or irreversible hardware-security change is authorized by this document.

## 2. Topology and trust boundaries

```text
Human
  |
  v
Ravatronix Android app
  |  Supabase Auth: sign-in / refresh identity token
  |  HTTPS + user access token
  v
Ravatronix Backend / Gateway  <---- HTTPS / WSS ---- ESP32-S3 + A7670E
  |                                                (outbound cellular only)
  | server-side authorization, sessions,
  | command broker, stream relay
  v
Supabase Auth + Postgres
(private backend dependency; never a device endpoint)
```

- The gateway is the only public Ravatronix API/WebSocket boundary.
- The gateway validates user JWTs with Supabase Auth and checks the authoritative device-owner relationship before issuing viewer or control capabilities.
- Database access is server-side. The client must not submit an owner ID as proof of ownership.
- The device initiates all network connections. No inbound cellular port, router port-forwarding, or direct phone-to-device connection is required.
- The Android app may contact Supabase Auth for login/session refresh only. Device operations go through the gateway.
- The local Web UI is a fallback interface on the local device/network and must use the same authorization and command-safety contract where applicable. It is not a public gateway replacement.

## 2.1 Repository-observed implementation (not a production deployment)

The following source-level state was checked during this review. Some code is on open feature/review branches and must not be mistaken for merged or deployed functionality.

| Area | Observed source behavior | Status / gap |
|---|---|---|
| REST snapshot upload | `POST /v1/devices/{device_id}/snapshots`; device bearer token is SHA-256 hashed and compared with `DEVICE_TOKEN_HASHES_JSON`; JPEG is limited to 2 MiB and stored in private S3-compatible object storage | Exists in the Backend REST source. This is a still-image feature, not live-video recording. Retention depends on storage lifecycle configuration. |
| REST latest snapshot | `GET /v1/devices/{device_id}/snapshots/latest`; returns a short-lived signed object URL | Device-token protected; not yet a complete Android user-facing ownership API. |
| Device live-camera socket | `WSS /v1/camera/device`; first message contains `device_uid` and a 64-hex-character `device_key`; Gateway hashes the supplied key with SHA-256 and compares it with `public.devices.device_key_hash` | Present in the Gateway implementation branch. This is static bearer authentication over WSS, not HMAC and not a challenge/session protocol. |
| Phone live-camera socket | `WSS /v1/camera/watch/{device_uid}`; Supabase user access token is sent in the Authorization header; Gateway validates the user and checks `devices.owner_id` | Present in the Gateway implementation branch. Viewer authorization is revalidated every 300 seconds in the PR #4 head. |
| Live frame relay | Binary JPEG frames up to 98,304 bytes are forwarded in memory; no queue or object-storage write in the live Gateway | One process-local device socket and one viewer per device; one Gateway replica is assumed. |
| Android preview | `CameraGatewayClient` opens the viewer WSS route with the Supabase access token and validates JPEG markers/size | Source exists on `feat/android-foundation`; README says the services are not yet wired into the main screen. Physical-device integration remains unverified. |
| Android MP4 recording | `LocalMp4Recorder` uses MediaCodec, MediaMuxer, and MediaStore to write MP4 locally; CameraViewModel feeds received JPEG frames to it | Local recording code exists. A playable file and interruption/reconnect behavior have not yet been verified on the target phone. Session tokens are currently held in memory in the MVP. |

| Firmware camera publisher | The feature branch uses ESP-IDF WebSocket client with `wss://`, certificate bundle validation, and the same `/v1/camera/device` route. It sends the current `device_uid` + `device_key` auth message, then JPEG binary frames after `ready` and viewer `start`. | Code exists on the open camera-stream feature branch; default firmware config keeps cellular/streaming disabled. No physical WSS stream test is claimed. |
| Firmware credential storage | The USB provisioning component writes the 64-hex-character device key into NVS; `sdkconfig.defaults` does not enable NVS encryption. | Critical production blocker: do not merge/flash/activate this credential path as production-secure until storage, rotation, and recovery are reviewed. No eFuse or encryption configuration is changed here. |
| Firmware TLS time readiness | `network_service_is_ready()` means PPP has an IP address; it does not mean system time is valid. The optional network-probe task performs SNTP and then an independent UDP/NTP fallback, but the camera stream task does not itself wait for a trusted-time-ready signal. | Cold-boot WSS/TLS may fail certificate validity checks if the system clock is unset. Do not disable certificate validation. Add an explicit trusted-time readiness gate or a separately reviewed time-bootstrap design before relying on WSS after cold boot. |

| Device lifecycle status | Live `public.devices.status` constraint permits `unregistered`, `offline`, `online`, and `maintenance`. Current Gateway source rejects only `unregistered`. | Security gap: a device marked `maintenance` can still pass device-key authentication. The Gateway needs an explicit allowlist (`offline` / `online`) and must fail closed for `maintenance` or unknown values. Existing project rows were observed as one `offline` and one `online`; no row contents or credentials were changed. |

### Current device-authentication limitation

The current Gateway implementation sends a reusable device bearer key in the first WebSocket application message, protected in transit by WSS, then verifies its SHA-256 digest against the stored hash. This is not HMAC. The device credential is checked at connection time; the current implementation does not yet issue a short-lived device session or periodically revalidate the device key while the socket remains open. Credential rotation/revocation therefore needs a defined active-socket invalidation path before production use.

### Media distinction

- **Live video:** transient Gateway relay only; no live frames are persisted by the Gateway.
- **Recorded video:** Android-side MP4 pipeline writes to phone storage; source implementation exists, physical playback validation remains pending.
- **Still snapshots:** the separate REST snapshot API currently stores JPEG objects in private S3-compatible storage and returns a signed URL. This existing photo behavior is not the video-recording path. Retention and deletion policy must be confirmed before treating snapshot storage as production-ready.

The proposed challenge/session routes in section 4 are a future contract and do not describe the current WebSocket routes. They must be reconciled with the existing routes through a staged compatibility plan; do not silently replace the current device handshake.

## 3. Identity, enrollment, and ownership

### Identity is not authentication

- `device_uid` is a stable identifier, not a secret or proof of ownership.
- SIM identity, IMEI, MAC address, QR contents, and a public chip identifier are not sufficient device authentication on their own.
- The existing `register-device` function remains fail-closed until a reviewed enrollment flow exists.
- A device can be bound to one owner at a time. Ownership transfer/recovery is a separate, explicitly authorized workflow; a new claim must never silently overwrite an existing owner.

### Enrollment direction

The product direction remains a device-specific QR enrollment label, scanned by a signed-in Android user. The QR may carry a one-time claim credential and a non-secret device identifier; it must never contain a JWT, service-role key, device private key, reusable API token, Wi-Fi password, or personal owner data.

The QR proves possession of the label, not by itself the authenticity of the ESP32 board. The backend must also establish that the connecting device is the intended physical device before binding ownership.

### Authentication design gate — unresolved

The device-authentication primitive is intentionally **not frozen** in v1.1.3.

- A stored SHA-256 hash of a device secret cannot be used as the HMAC key. A verifier holding only `SHA256(secret)` cannot calculate/verify `HMAC(secret, message)`.
- Do not describe the existing `device_key_hash` as an HMAC key or silently change its meaning.
- Candidate designs must be evaluated against the actual ESP32-S3 hardware, the current firmware baseline, secret storage/recovery, TLS, replay resistance, rotation, and loss-of-device recovery.
- Do not require or perform eFuse programming, Secure Boot activation, Flash Encryption activation, NVS encryption activation, partition changes, or bootloader changes in this software/documentation stage.
- Do not persist a new production private key or reusable secret in plaintext NVS and call the result production-secure.
- Until a device proof mechanism and its storage/recovery lifecycle are approved and tested, production enrollment and remote control remain disabled. A development-only test identity must be clearly separated from production identity.

## 4. Device challenge and short-lived session contract

The gateway owns the challenge/session lifecycle. The initial exchange must not depend on the device having a correct wall clock or SNTP.

### Proposed endpoints (not deployed)

| Method and route | Purpose | Authentication |
|---|---|---|
| `POST /v1/device/challenge` | Request a one-time challenge for a known device identity | TLS; rate-limited bootstrap request |
| `POST /v1/device/session` | Submit the challenge response and request a device session | Approved device-proof adapter; not yet selected |
| `POST /v1/device/heartbeat` | Report bounded device health/capabilities | Short-lived device session |
| `POST /v1/device/commands/poll` | Lease eligible commands | Short-lived device session |
| `POST /v1/device/commands/{id}/ack` | Acknowledge command result | Short-lived device session |
| `POST /v1/camera/session` | Start/authorize a camera stream session | Device session plus viewer authorization |
| `WSS /v1/camera/stream` | Relay live camera frames | Short-lived stream capability |

These paths are a proposed gateway contract, not claims about existing deployed routes. The implementation must reconcile them with the current backend router before coding.

### Challenge properties

- Generate a cryptographically random, single-use nonce on the server.
- Bind it to the device identity, challenge ID, intended operation, and server-side expiry.
- Use a short expiry (initial design target: 60 seconds; tune and test before implementation).
- Atomically consume the challenge on successful proof. Reject expired, reused, unknown, or mismatched challenges.
- The device returns the challenge ID/nonce and proof; the gateway checks expiry using server time. The device need not have SNTP for this first exchange.
- **Important TLS distinction:** server-side challenge expiry removes the need for a device timestamp in the challenge protocol, but it does not remove TLS certificate validity checks. The ESP32 must still establish a trustworthy clock before certificate-validated HTTPS/WSS, or use a separately reviewed bootstrap that preserves certificate verification. Never solve this by disabling TLS certificate validation.
- Challenge issuance must be rate-limited and must not reveal whether an arbitrary device identifier belongs to another owner.
- The exact proof bytes, key algorithm, verifier storage, and key-rotation procedure remain an explicit decision gate. No HMAC scheme may be specified until the verifier has the actual HMAC key or a compatible verifier design.

### Session properties

- On successful device authentication, issue an opaque, short-lived session credential scoped to one device and a defined capability set.
- Keep camera-view and command/control capabilities separate. A viewer-only session must not authorize device commands.
- Session expiry, revocation, key-version change, and device disablement must invalidate the session.
- The gateway must never return a Supabase service-role credential or internal database credential to a device.
- Refresh requires renewed device proof; do not extend a session indefinitely merely because a socket remains open.
- Proposed initial device-session lifetime: 5 minutes, subject to reconnect and data-usage tests.

## 5. Android user authentication and authorization

- Android signs the human in through Supabase Auth and obtains the user's access token.
- For every gateway operation, the app sends the current user access token over TLS. The gateway validates it with Supabase Auth; it does not trust locally decoded JWT claims alone.
- The gateway loads the device-owner relationship from its trusted data layer and checks that the authenticated user owns the device.
- Viewer and control capabilities are issued separately and are short-lived.
- A WebSocket viewer session must be revalidated during long-lived connections. If the user token expires, is revoked, or ownership/capability is withdrawn, close the viewer session and trigger safe stream cleanup.
- The app never contains a service-role key, device private key, reusable device secret, or backend administrative credential.
- Android is the main interface; local Web UI remains a fallback. Both must present consistent device state and respect the same command policy.

## 6. Command contract and safety

### Initial allowlist

The first remote-control contract is intentionally read-only / low-impact:

- `get_status`
- `capture_snapshot`

No drive, motor, arm, servo, or other actuator command is part of this protocol version.

### Required command fields

Each command includes:
- globally unique `command_id`
- `device_id`
- `command_type`
- strictly validated `payload`
- monotonic per-device `sequence`
- server-issued `created_at` and `expires_at`
- owner/capability authorization context
- idempotency key

The gateway/queue must enforce atomic leasing, expiry, bounded retries, and idempotent acknowledgement. A duplicate delivery must not cause duplicate side effects. The device rejects unknown command types, malformed or oversized payloads, stale sequence values, expired commands, and commands outside its locally compiled capability allowlist.

### Local safety invariants

- Local safe-stop and basic control remain available without internet.
- Remote AI may propose actions but cannot bypass firmware validation.
- Every remote command is checked locally for capability, sequence, expiry, and current safety state.
- Network loss, invalid session, malformed response, or gateway failure must not be interpreted as permission to act.
- On viewer/control authorization loss, stop the relevant remote activity and release the control lease.
- Commands are never replayed after reconnect if expired or already acknowledged.

### Queue timing (initial test values only)

- Poll interval: begin testing at 10 seconds while online.
- Backoff: bounded exponential retry with jitter; initial ceilings 20, 40, then 60 seconds.
- Command lifetime: initial target 5 minutes.
- Lease lifetime: initial target 30 seconds.
- Request/response bodies must be bounded; initial command response target below 8 KiB.

These values are engineering hypotheses, not production guarantees. Validate against A7670E reconnect latency, Rightel/mobile data usage, gateway load, and observed heap.

## 7. Live camera and phone-only recording

- ESP32 captures OV3660 frames and sends them over an authenticated outbound WSS session to the gateway.
- Gateway authorizes the viewer and relays frames to the Android app; it does not become a permanent video-storage service.
- Android is responsible for starting/stopping manual recording and writing the resulting video to phone storage.
- No permanent video object, server-side recording, or automatic cloud archive is part of the target design.
- Gateway relay buffers must be bounded, short-lived, and discarded after forwarding or disconnect.
- Stream access requires a viewer capability; command capability is not implied by camera access.
- If the viewer token expires or is revoked during a WebSocket session, close the viewer connection and signal the device to stop the stream.
- Snapshot capture is a discrete command. A snapshot response may be relayed transiently to the phone; persistent server storage is not implied.
- The final phone-side recording container/format (including MP4 muxing), frame-rate policy, reconnect segmentation, and recovery of interrupted recordings remain to be specified and tested on Android. Do not claim MP4 output is complete until a playable file is produced and validated on-device.

## 8. Backend and Supabase responsibilities

### Backend/Gateway

- Sole public Ravatronix application API and WSS entry point.
- Validates Supabase user sessions and device sessions.
- Enforces ownership, capabilities, rate limits, command schema, session expiry/revocation, and viewer revalidation.
- Brokers commands and acknowledgements.
- Relays camera frames with bounded memory; does not persist video.
- Keeps secrets in server-side environment/secret storage and redacts credentials from logs.

### Supabase

- Authenticates human accounts.
- Stores device ownership, device lifecycle, capabilities/key metadata, command state, and other application records.
- Is accessed by the backend using server-side credentials only.
- RLS remains enabled as defense in depth. Client direct writes to privileged command/device tables are denied.
- Service-role access is never embedded in firmware or APK.
- Existing `register-device`, telemetry, and snapshot Edge Functions are not silently repurposed or bypassed. Any future migration must be staged, tested, and separately reviewed.

## 9. Failure, replay, and revocation behavior

- Invalid user token, wrong owner, revoked device, invalid device proof, reused challenge, expired session, or missing capability: reject closed.
- Challenge replay: reject atomically; do not issue a session.
- No network: preserve local behavior, use bounded retry/backoff, and do not build an unbounded offline command backlog.
- Expired command: never execute after reconnect.
- Duplicate command: use command ID and sequence to guarantee idempotency.
- Gateway/Supabase unavailable: fail closed for remote actions; local safe behavior continues.
- Device key/credential rotation: invalidate old sessions and reject old key versions.
- Ownership transfer: explicit authenticated recovery/confirmation; never silently overwrite owner.
- Logs may contain request IDs, coarse status, and bounded diagnostics, but never tokens, QR secrets, device proofs, private keys, full authorization headers, or camera frames.

## 10. Verification gates before implementation or rollout

1. Confirm the actual backend public routes and current auth/session implementation.
2. Decide and document the device proof primitive without conflating SHA-256 hashes and HMAC keys.
3. Define secure storage, provisioning, rotation, revocation, and recovery for device credentials.
4. Test challenge single-use, expiry, replay rejection, and bootstrap without SNTP.
5. Test short-lived device sessions, capability separation, expiry, and revocation.
6. Test Android user-token validation and owner A/B isolation through the gateway.
7. Test WebSocket viewer revalidation and stream stop on auth loss.
8. Test atomic command leasing, sequence, expiry, duplicate delivery, and idempotent acknowledgement.
9. Test bounded camera relay memory and verify no permanent video storage on the server.
10. Validate phone-side recording by producing a playable file and testing interruption/reconnect behavior.
11. Run host tests, backend tests, Android tests, and exact-head CI before any merge.
12. Hardware validation must be separately scheduled. No firmware flash or irreversible hardware-security change is authorized by these documentation gates.

## 11. Explicitly preserved constraints

- Preserve the stable firmware baseline and existing `network_service.c`.
- Do not change eFuses, Secure Boot, Flash Encryption, NVS encryption, bootloader, or partition layout in this phase.
- Do not alter the current Supabase Production project, schema, RLS, Edge Functions, or secrets in this documentation-only phase.
- Do not deploy or activate Railway services.
- Do not merge this proposal or any other open PR without explicit approval.
- Keep camera video recording on the phone only.
- Keep local safe behavior independent of cloud availability.

## 12. Current status and unresolved decisions

| Area | Status |
|---|---|
| Gateway as sole public application surface | Agreed architecture |
| Android Auth via Supabase Auth; device operations via gateway | Agreed architecture |
| ESP32 HTTPS/WSS to gateway only | Agreed architecture |
| Supabase private behind backend | Agreed architecture |
| Phone-only video recording | Agreed product requirement |
| Device challenge, nonce, short-lived session | Required contract; implementation not verified |
| HMAC vs hash compatibility | Known issue; must not be papered over |
| Device secret/key storage and recovery | Unresolved; no production credential issuance |
| Exact gateway route/schema compatibility | Requires source audit |
| Camera MP4 recording and interrupted-file recovery | Not yet proven |
| Production deployment / migration / hardware security | Not authorized or performed |

**Decision:** v1.1.3 is an architecture correction and review baseline only. It does not authorize implementation against guessed routes, production changes, firmware flashing, or irreversible hardware configuration.
