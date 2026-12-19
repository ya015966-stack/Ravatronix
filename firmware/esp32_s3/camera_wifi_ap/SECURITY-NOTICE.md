# Security notice — development-only camera sketch

**DEVELOPMENT ONLY — NOT PRODUCTION READY**

This Arduino sketch is retained only as a historical/local camera bring-up example.

**Do not flash it onto a device used on an untrusted or shared network.**

The current implementation:
- uses a fixed AP password embedded in source;
- prints that password to Serial;
- exposes `/stream` and `/capture` without authentication;
- sends a wildcard CORS header on the stream route;
- does not enforce a concurrent-client limit.

A Wi-Fi AP password does not replace per-route authentication. CORS is not an access-control mechanism.

The sketch must not be used as the Ravatronix remote-camera product path. The intended product architecture is ESP32-S3 -> cellular modem -> authenticated backend -> Android app, with no public direct exposure of the device.

A production replacement must use provisioned secrets, authenticated and time-limited camera access, bounded clients/stream lifetime, safe disconnect cleanup, and a release profile that cannot silently enable development credentials.

See [the stability and security baseline audit](../../../docs/audits/2026-12-20-stability-security-baseline.md) for the full findings and release gates.
