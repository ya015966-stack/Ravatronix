# Legacy OV3660 Wi-Fi AP sketch

**DEVELOPMENT ONLY — NOT FOR UNTRUSTED NETWORKS — NOT PRODUCTION READY**

This is a historical bench bring-up sketch. Its HTTP camera routes do not provide
TLS or per-route authentication. The AP password protects Wi-Fi association only;
it does not make the HTTP routes suitable for shared or untrusted networks.

The product architecture for Ravatronix remote viewing is:

`ESP32-S3 -> A7670E cellular -> authenticated camera gateway -> Android app`

This sketch is not part of that product path. Its GitHub Actions workflow no
longer produces a flashable firmware artifact.

## Explicit local bench build

A normal build intentionally fails unless the developer opts in. For a local
Arduino CLI bench build, supply both flags privately:

- `RAVA_ENABLE_INSECURE_CAMERA_AP`
- `RAVA_CAMERA_AP_PASSWORD` with at least 12 characters

For example, configure Arduino CLI's build extra flags locally; do not put the
password in this repository, shell history, CI logs, or shared build output.
Never define `RAVA_PRODUCTION_BUILD` for this sketch. The production macro
intentionally makes compilation fail.

The AP password is not printed to Serial. Wildcard CORS has been removed.
These changes reduce accidental exposure but **do not add HTTP authentication
or encryption**. Use only in an isolated, temporary bench environment and
disconnect it after testing.

Automated source guard:
`python3 -m unittest firmware/esp32_s3/tests/host/test_camera_wifi_quarantine.py -v`
