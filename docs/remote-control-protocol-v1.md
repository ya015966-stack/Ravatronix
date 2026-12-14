

## 12. ESP32-S3 key-storage review (software-only; hardware verification pending)

This section records the design implications of the ESP-IDF v5.3.2 / ESP32-S3 documentation. It does not authorize changing sdkconfig, partition layout, eFuses, bootloader settings, or a physical device.

### P-256 protocol compatibility
- Protocol v1 currently specifies ECDSA P-256/SHA-256 signatures. Keep this as the application-layer protocol candidate until cross-language vectors and backend verification are tested.
- ESP32-S3's Digital Signature (DS) peripheral accelerates RSA signing; it does not provide a drop-in hardware signer for the protocol's ECDSA P-256 key. Using DS would require a deliberate protocol and verifier change (for example, an RSA device-signature profile), not a silent implementation substitution.
- With P-256 retained, the candidate implementation is software ECDSA with a per-device private key persisted in encrypted NVS and used only in RAM while signing. This protects the key at rest, but does not make it non-exportable against a compromised running firmware image or arbitrary code execution. Runtime threat assumptions must be documented and tested.

### NVS encryption candidate
- ESP-IDF v5.3.2 documents an HMAC-peripheral-based NVS encryption scheme for ESP32-S3. The NVS encryption key is derived at runtime from an HMAC key held in an eFuse key block; this scheme can protect NVS without enabling Flash Encryption.
- This is a candidate for protecting the P-256 private key at rest, not an approved configuration. It consumes an eFuse key block and requires a provisioning/recovery plan. Do not generate, burn, or program any eFuse key as part of this documentation work.
- Flash Encryption and Secure Boot v2 remain recommended production layers. Their exact compatibility, bootloader/partition impact, OTA implications, debug/download-mode consequences, and recovery path must be reviewed together before a production profile is selected.
- NVS encryption does not prevent physical erasure of the storage. Recovery must therefore use an owner-authenticated re-enrollment/key-rotation process; it must not expose a backup copy of the device private key.

### Required decision before implementation
1. Inspect the exact board schematic and confirm the actual chip/module and available security eFuse state using a read-only report when the board is physically available.
2. Confirm the selected ESP-IDF 5.3.2 NVS encryption scheme and key-block availability; preserve the report without publishing secret key material.
3. Decide whether v1 remains P-256 with encrypted-NVS-at-rest protection or is intentionally revised to an RSA/DS profile. Do not mix algorithms or accept both without explicit algorithm/version binding.
4. Review Secure Boot v2, Flash Encryption release mode, NVS encryption, OTA signing, and recovery as one production lifecycle.
5. Only after review, implement behind explicit build-time gates and test on a recoverable development board before considering production provisioning.

**Current decision:** no hardware security setting is approved for activation; no eFuse state is known; no keypair, QR claim secret, or device registration has been created. The repository's sdkconfig.defaults is only a build-default file and cannot establish the state of the physical chip.
