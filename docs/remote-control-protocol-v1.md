# Ravatronix Remote-Control Protocol v1

**Status:** Proposed design; not deployed.  
**Baseline:** Build10, commit `b9c14efb60896f3d1572556f311afa48488e3f2d`.  
**Scope:** Secure first ownership claim, cellular device authentication, remote command delivery, acknowledgement, and app-facing status.

## 1. Goals and non-goals

### Goals
- A registered Ravatronix device connects outbound to Supabase over HTTPS through A7670E/PPP.
- The Android app authenticates its human owner with Supabase Auth and requests commands through authenticated Edge Functions.
- The device polls for commands, executes only an allowlisted command, and reports a result.
- The owner can reconnect and control the device remotely after initial enrollment without BLE or pressing BOOT.
- Device identity and owner authorization are distinct. A public hardware identifier is never treated as proof of ownership.
- Failed authentication, stale requests, replayed requests, expired commands, and unknown command types fail closed.

### Non-goals for v1
- Motor, drive, arm, or other actuator commands.
- Public inbound ports, router port forwarding, or direct phone-to-device connections.
- Treating BLE bonding, a SIM identity, a device UID, or a Supabase publishable key as device authentication.
- Replacing the existing Build10 network probe or changing production Edge Functions during this design-only PR.

## 2. System topology

```text
Android app -- user JWT --> Supabase Edge Functions --> command queue (Postgres)
                                                        ^
                                                        | device-authenticated HTTPS poll/ack
                                                        |
ESP32-S3 -- PPP over A7670E -----------------------------+
```

All device traffic is outbound HTTPS. The backend does not open a connection into the cellular network. The app never receives a device private key or service-role key.

For v1, HTTPS polling is authoritative. Realtime notifications may later be used as an app-side refresh hint, but neither device command delivery nor command correctness depends on Realtime being continuously connected.

## 3. Device identity and initial ownership claim

### Device identity
- `device_uid` is a stable identifier derived from the ESP32 eFuse identity. It is an identifier, not a secret.
- At first secure provisioning, the device creates an ECDSA P-256 key pair. The private key remains on the device; only the public key is registered with the backend.
- Store the private key only after the hardware security configuration has been reviewed. Production provisioning requires verified Secure Boot v2 and flash encryption/NVS encryption settings for the selected ESP32-S3 board. Until then, device-key persistence is a development limitation, not a production security guarantee.
- The backend stores the public key as SubjectPublicKeyInfo DER (base64) and records the algorithm and key version. Never store a device private key in Postgres, app source, CI logs, or GitHub.

### Claim options
A remote first claim is possible only when the owner has access to a unique, pre-issued one-time claim credential (for example, a QR label supplied with the device) and the device already has a trusted identity/key. A device UID alone is not sufficient.

If no such credential was provisioned, the safe bootstrap is a short local enrollment window opened by the physical BOOT button. BOOT only opens the window; it does not itself authenticate the owner or issue a credential. The Android app must still be signed in, and the device must prove possession of its private key against a server challenge.

The one-time claim credential must be random, single-use, short-lived, stored server-side only as a hash, rate-limited, and excluded from logs. Claim completion binds exactly one device to the authenticated owner. Reclaim/transfer requires a separately authenticated owner-confirmed flow; it must not silently overwrite `owner_id`.

### QR-first enrollment flow (selected direction)

The selected product direction is remote first claim using a device-specific QR label. This is a design decision only; no QR credential has been generated and no enrollment endpoint is deployed.

#### QR payload and trust boundary
- The QR contains a versioned enrollment payload with a random, high-entropy, one-time claim secret and a non-secret device identifier. It must not contain a Supabase JWT, service-role key, device private key, reusable device API key, Wi-Fi password, or personal owner data.
- Treat the claim secret as a bearer credential: anyone who can read the QR may attempt the first claim. The app must require an authenticated Rava account, TLS, explicit confirmation, and rate-limited server validation.
- Store only a cryptographic hash of the claim secret server-side. Never log the QR payload or claim secret. Do not put the raw secret in analytics, crash reports, clipboard history, or app preferences.
- The backend's enrollment record must bind the token to the intended device identifier and expected lifecycle state. A public eFuse-derived UID is useful for lookup but is not itself proof of device authenticity.
- The device must prove possession of its own P-256 private key during enrollment. The backend must not accept a public key merely because the caller supplied a matching UID. Before production, the device identity/key-to-hardware binding must be established by a reviewed provisioning or attestation process; otherwise the QR proves possession of the label, not cryptographic authenticity of the board.

#### Enrollment sequence
1. A trusted provisioning step creates a unique random claim secret for one device and registers its hash, device identifier, expiry, and unused state in the backend. The QR label is generated from that device-specific payload and kept with the physical device.
2. The Android app scans the QR while the user is signed in. It displays the device identifier in a human-readable confirmation screen and sends the secret to the claim Edge Function over HTTPS. The app does not persist the raw secret after the request completes.
3. The server validates the user's session, token hash, expiry, unused state, rate limits, and device lifecycle state. It issues a short-lived, single-use server challenge bound to the token record, device identifier, and authenticated user.
4. The device independently obtains the challenge through its outbound cellular HTTPS channel and returns a signature made by its device private key. The server verifies the signature against the device public key established by the trusted provisioning/attestation process.
5. The server atomically consumes the claim token and binds the device to the authenticated owner. Concurrent claims must result in exactly one winner. A failed or expired attempt does not silently bind or transfer ownership.
6. The app receives a claim result and thereafter uses ordinary authenticated owner endpoints. The QR secret is never used for routine polling or command authentication.

#### Lifecycle and recovery
- Claim secrets are single-use, short-lived, high-entropy, rate-limited, and revocable. The exact expiry and retry limits must be set and tested before implementation.
- A consumed, expired, revoked, or already-bound token cannot be reused. Reprinting/reissuing a label requires an authenticated provisioning procedure that revokes the previous token.
- Ownership transfer is a separate workflow requiring confirmation by the current owner or a reviewed physical recovery process. Scanning the original QR must not silently transfer an already-claimed device.
- If trusted device-key provisioning/attestation is not available for the first board, do not pretend QR alone authenticates the ESP32. Keep production claim disabled and use a controlled development enrollment path until the hardware trust chain is verified.

#### First-board provisioning decision
The current repository does not yet define a manufacturing/provisioning station or a verified hardware attestation flow. Before implementing the production QR claim endpoint, choose and test how the first board's public key is securely associated with its device identifier. Candidate approaches must be evaluated against the actual ESP32-S3 board, available secure-boot/flash-encryption state, recoverability, and the risk of permanently locking the board. Do not burn eFuses or enable irreversible security settings as part of an unreviewed experiment.

## 4. Device request authentication

Device endpoints use `verify_jwt=false` only because the ESP32 does not hold a human Supabase JWT. Each such endpoint must independently verify the device signature before reading or mutating device data. User-facing endpoints keep JWT verification enabled and verify ownership from the authenticated user identity.

### Signed request headers
- `x-device-uid`: registered device identifier.
- `x-device-timestamp`: Unix time in seconds.
- `x-device-nonce`: fresh random 16-byte nonce, represented as 32 hexadecimal characters.
- `x-device-signature`: ECDSA P-256/SHA-256 signature, DER encoded and base64 encoded.

### Canonical signing input
The device signs this exact UTF-8 byte sequence, with LF separators and no trailing LF:

```text
RAVA-DEVICE-REQUEST-V1
{DEVICE_UID}
{UPPERCASE_HTTP_METHOD}
{PATH_AND_QUERY}
{UNIX_TIMESTAMP_SECONDS}
{NONCE_HEX_LOWERCASE_32_HEX_CHARS}
{LOWERCASE_SHA256_HEX_OF_EXACT_BODY_BYTES}
```

The server verifies the signature against the registered public key, enforces a bounded timestamp window, and rejects a nonce already used by that device. The nonce insert and request authorization must be atomic. Keep nonce records only for the replay-protection retention window, with a unique constraint on (device_id, nonce). If the device clock is not synchronized, it must not issue authenticated control requests; it may retry time synchronization and reconnect.

The server must convert DER ECDSA signatures to the raw representation expected by WebCrypto verification, or use a vetted verifier that accepts DER. Cross-language golden test vectors are required before rollout.

No request signature, private key, claim credential, or full authorization header may be written to logs.

## 5. Command API contract

All paths below are proposed Supabase Edge Function routes under `/functions/v1/`.

### App: enqueue a command
`POST /enqueue-device-command`

- Authentication: Supabase user JWT; `verify_jwt=true`.
- Request:
  ```json
  {
    "device_id": "UUID",
    "command_type": "get_status | capture_snapshot",
    "payload": {},
    "idempotency_key": "client-generated-unique-string"
  }
  ```
- Authorization: server loads the device and verifies `devices.owner_id == auth.uid()`. Never trust a client-supplied owner ID.
- Response: `{ "command_id": "UUID", "status": "queued", "expires_at": "ISO-8601" }`.
- Repeated requests with the same owner and idempotency key return the original command rather than creating duplicate work.

### Device: poll commands
`POST /device-command-poll`

- Authentication: device signature defined in section 4; `verify_jwt=false`.
- Request body: `{}`.
- Server atomically leases eligible queued commands for this device and returns only commands belonging to the authenticated device.
- Response:
  ```json
  {
    "commands": [
      {
        "command_id": "UUID",
        "command_type": "get_status | capture_snapshot",
        "payload": {},
        "expires_at": "ISO-8601"
      }
    ]
  }
  ```
- Empty queue returns `{ "commands": [] }`.
- A command is not returned after expiration. Lease expiry allows recovery after a device disconnects before acknowledging.

### Device: acknowledge a command
`POST /device-command-ack`

- Authentication: device signature defined in section 4; `verify_jwt=false`.
- Request:
  ```json
  {
    "command_id": "UUID",
    "status": "succeeded | failed",
    "result": {},
    "error_code": null
  }
  ```
- The server verifies that the command belongs to this device and is currently leased/eligible. A repeated identical acknowledgement is idempotent; an acknowledgement from another device is rejected.
- Response: `{ "accepted": true, "command_id": "UUID", "status": "succeeded" }`.

### Initial allowlist
Only `get_status` and `capture_snapshot` are permitted in v1. Reject unknown command names and unexpected payload shapes. No movement or actuator command is part of this protocol version.

## 6. Queue and database model

Proposed `public.device_commands` fields:
- `id uuid primary key`
- `device_id uuid not null references public.devices(id)`
- `owner_id uuid not null references auth.users(id)`
- `command_type text not null`
- `payload jsonb not null default '{}'`
- `status text not null` constrained to `queued | leased | succeeded | failed | expired`
- `idempotency_key text not null`
- `created_at timestamptz not null default now()`
- `expires_at timestamptz not null`
- `leased_at timestamptz`
- `lease_expires_at timestamptz`
- `completed_at timestamptz`
- `result jsonb`
- `error_code text`

Add a unique constraint for (owner_id, idempotency_key), indexes for (device_id, status, created_at), and a bounded lease-expiry lookup index. Add a private nonce table with device FK, nonce, timestamp, and unique (device_id, nonce).

RLS must be enabled. App clients do not write command rows directly; only authenticated Edge Functions use the server-side service role after validating the user/device relationship. The service-role key must never be embedded in the Android app or firmware. If the app needs command history, expose it through an owner-scoped authenticated endpoint or a carefully reviewed owner-only RLS policy.

Queue claiming must be atomic (one database transaction/RPC or equivalent conditional update) so two concurrent polls cannot lease the same command. Expiration and lease recovery must be deterministic.

## 7. Existing Supabase state and compatibility

Observed project state at design time:
- Existing tables include `robots`, `devices`, `telemetry`, `device_events`, and `media_assets`; all have RLS enabled.
- `devices` already contains `device_uid`, `device_key_hash`, and `device_key_issued_at`, but no registered device rows exist.
- `register-device` v3 intentionally returns 503 until secure provisioning is implemented. Keep it fail-closed.
- `ingest-telemetry` v3 and `upload-camera-snapshot` v2 currently authenticate using a device key supplied in `x-device-key`. This is a legacy shared-secret transport contract, not the target signed-request contract. Do not silently change either endpoint before a staged migration and device firmware compatibility plan.
- Firmware `backend_client` currently uploads JPEG snapshots only. It does not yet implement signed JSON requests, command polling, or acknowledgements.
- Build10 has already demonstrated PPP, DNS, SNTP, TLS certificate validation, and HTTPS success. Cellular is disabled in the default safe profile; enabling it for command traffic requires a separate hardware/firmware test gate.

## 8. Failure behavior

- Invalid/missing signature, unknown device, duplicate nonce, stale timestamp, or revoked device: reject; do not reveal owner or device secrets.
- Unsynchronized clock: do not send a signed command request; retry SNTP and report a local diagnostic without logging secrets.
- No network: retain no unbounded command backlog on the device; reconnect with bounded exponential backoff and jitter.
- Expired command: do not execute; acknowledge/record as expired where possible.
- Duplicate delivery: command execution must be idempotent by command UUID. A repeated `capture_snapshot` must not create multiple uploads for one command ID.
- Server unavailable: keep the device safe and continue local monitoring; never infer a command from a partial response.
- Unknown command or invalid payload: reject and report a bounded error code.
- Owner transfer/revocation: stop accepting commands immediately after the backend marks the device revoked or changes its active key version.

## 9. Recommended initial timing

These are engineering starting values to validate on the actual cellular plan, not fixed product requirements:
- Poll every 10 seconds while registered and online.
- On repeated failures, back off to 20, 40, then 60 seconds with jitter.
- Command lifetime: 5 minutes.
- Lease lifetime: 30 seconds, renewed by the next poll if still pending.
- Timestamp acceptance window: 120 seconds, subject to clock-drift tests.
- Keep request and response bodies bounded; v1 command responses should remain below 8 KiB.

## 10. Verification gates

Before any production endpoint or schema rollout:
1. Cross-language signature golden vectors pass on Android/TypeScript and ESP-IDF/mbedTLS.
2. Invalid signature, stale timestamp, duplicate nonce, wrong device, wrong owner, revoked key, and malformed body are rejected.
3. Concurrent poll tests prove one command is leased to at most one active worker.
4. Duplicate poll and duplicate acknowledgement tests prove idempotency.
5. Expiration and lease recovery tests pass under simulated disconnects.
6. RLS and Edge Function authorization tests prove one user cannot enqueue or inspect another owner's device commands.
7. Device private key is not recoverable from logs, firmware image, public repository, or unencrypted NVS.
8. Real-board tests verify SNTP, PPP reconnect, TLS validation, bounded heap use, and stable polling on A7670E.
9. Existing camera upload and telemetry behavior remains compatible until an explicit migration is approved.

## 11. Rollout sequence

1. Review and approve this protocol and the hardware key-protection assumptions.
2. Add database migration and Edge Function tests in a non-production test environment.
3. Implement device key creation/storage and signed-request verification; keep existing telemetry/snapshot endpoints unchanged.
4. Add command queue and authenticated app enqueue/history UI.
5. Add device poll/ack and the two read/camera commands.
6. Run cross-language, backend, Android, and real-board verification.
7. Only after explicit review, deploy Edge Functions and apply the production migration.
8. Enable remote command UI after the device is securely claimed and reports online.



## 12. ESP32-S3 key-storage review (software-only; hardware verification pending)

This section records design implications of ESP-IDF v5.3.2 documentation. It does not authorize changing sdkconfig, partition layout, eFuses, bootloader settings, or a physical device.

### P-256 protocol compatibility
- Protocol v1 uses ECDSA P-256/SHA-256. ESP32-S3 supports a dedicated hardware ECDSA signing peripheral for SECP256R1 through mbedTLS when `CONFIG_MBEDTLS_HARDWARE_ECDSA_SIGN` is enabled.
- Hardware ECDSA signing requires the private key to be provisioned in an eFuse key block with key purpose `ECDSA_KEY`. This is an irreversible provisioning decision and must not be attempted without the exact board, eFuse audit, recovery strategy, and production key ceremony.
- The separate ESP32-S3 Digital Signature (DS) peripheral is an RSA signer; it is not the ECDSA peripheral. A change to an RSA device-signature profile would require a deliberate protocol and verifier change.
- A software ECDSA P-256 implementation with the private key persisted in encrypted NVS remains a development candidate. Encryption protects the key at rest, but does not make a software key non-exportable against compromised running firmware or arbitrary code execution. Runtime threat assumptions must be documented and tested.
- Choose between the ECDSA eFuse signer and encrypted-NVS software key only after hardware inspection. Do not mix the profiles without explicit algorithm and key-version binding.

### NVS encryption candidate
- ESP-IDF v5.3.2 documents an HMAC-peripheral-based NVS encryption scheme for ESP32-S3. The NVS encryption key is derived at runtime from an HMAC key held in an eFuse key block; this scheme can protect NVS without enabling Flash Encryption.
- This is a candidate for software-key protection at rest, not an approved configuration. It consumes an eFuse key block and requires a provisioning/recovery plan. Do not generate, burn, or program any eFuse key as part of this documentation work.
- Flash Encryption and Secure Boot v2 remain recommended production layers. Their exact compatibility, bootloader/partition impact, OTA implications, debug/download-mode consequences, and recovery path must be reviewed together before a production profile is selected.
- NVS encryption does not prevent physical erasure of storage. Recovery must use an owner-authenticated re-enrollment/key-rotation process; it must not expose a backup copy of the device private key.

### Required decision before implementation
1. Inspect the exact board schematic and confirm the actual chip/module and available security eFuse state using a read-only report when the board is physically available.
2. Confirm whether the ECDSA eFuse signer or encrypted-NVS software key is selected; for either choice, review key-block availability, provisioning, and recovery without exposing key material.
3. Review Secure Boot v2, Flash Encryption release mode, NVS encryption, OTA signing, and recovery as one production lifecycle.
4. Only after review, implement behind explicit build-time gates and test on a recoverable development board before considering production provisioning.

**Current decision:** no hardware security setting is approved for activation; no eFuse state is known; no keypair, QR claim secret, or device registration has been created. The repository's `sdkconfig.defaults` is only a build-default file and cannot establish the state of the physical chip.
