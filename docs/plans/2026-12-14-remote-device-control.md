

## Security design checkpoint (completed research; implementation blocked on hardware)

- The protocol's current ECDSA P-256 signature format is not implemented by the ESP32-S3 Digital Signature peripheral, which is an RSA signer. Keep P-256 as the current software protocol candidate; changing to RSA/DS would require an explicit protocol version/algorithm decision and updated server verification.
- For P-256, encrypted NVS is the current storage candidate for the private key at rest. ESP-IDF 5.3.2 documents an HMAC-peripheral NVS encryption scheme that derives NVS keys from an eFuse HMAC key. It uses an eFuse key block, so key-block availability, provisioning, and recovery must be reviewed before any activation.
- Encrypted NVS at rest does not make a software P-256 key non-exportable while firmware is running. The implementation must minimize plaintext lifetime, avoid logs/diagnostic export, and state its runtime-compromise limitation.
- Secure Boot v2, Flash Encryption release mode, NVS encryption, OTA signing, and recovery must be evaluated as one production lifecycle. Do not change sdkconfig, partitions, bootloader settings, or eFuses as part of this software-only stage.
- Hardware is currently unavailable. Therefore no actual eFuse report, key generation, QR issuance, device registration, firmware modification, Supabase migration, or deployment is included in this checkpoint.

### Next software-only work
- [ ] Add host-side protocol tests for canonical P-256 signing bytes, DER signature encoding/verification, timestamp window, nonce replay rejection, and algorithm/key-version binding.
- [ ] Add backend-side test vectors and a verifier design that rejects any algorithm other than the registered device key's explicit algorithm.
- [ ] Review the existing NVS partition size and proposed identity metadata footprint without changing the partition table; defer any resize until a measured build and migration plan exist.
- [ ] Keep production claim and command endpoints disabled until trusted public-key registration and hardware key-at-rest protection are demonstrated on the actual board.
