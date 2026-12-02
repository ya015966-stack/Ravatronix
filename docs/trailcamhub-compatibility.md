# TrailCamHub compatibility assessment for Ravatronix

**Review date:** 2026-12-02  
**Reviewed upstream:** [ThomasPohl/TrailCamHub](https://github.com/ThomasPohl/TrailCamHub)  
**Decision:** reference architecture only; do not port its firmware or claim direct backend compatibility.

## Executive decision

TrailCamHub is a useful reference for an ESP32-based remote camera hub, but it is not a drop-in firmware or backend for Ravatronix.

Its main workflow is to act as a bridge for a separate TrailCam Go-compatible trail camera: wake it over BLE, join its Wi-Fi access point, retrieve its media using the camera's protocol, store files on microSD, then deliver those files to a configured destination. Ravatronix instead captures JPEG frames directly from its OV3660 sensor.

The upstream project documents a supported Waveshare ESP32-S3-A7670E-4G board. That board's A7670E is connected to the ESP32-S3 native USB host path. Ravatronix currently targets a generic ESP32-S3-N16R8 plus a separate A7670E carrier connected over UART. The upstream board preset, modem transport, GPIO assumptions, and USB modem driver must therefore not be copied into Ravatronix.

## Compatibility matrix

| Area | TrailCamHub upstream | Ravatronix | Assessment |
|---|---|---|---|
| MCU | Multiple ESP32 families; main modem board is ESP32-S3 | ESP32-S3-N16R8 | Same MCU family on the main board, not the same board design |
| Modem | A7670E on Waveshare board, native USB host + PPP | Separate A7670E carrier, current implementation uses UART/PPP | Different electrical and transport integration |
| Camera input | External TrailCam Go-compatible camera over BLE and camera Wi-Fi | Direct OV3660 camera sensor via camera driver | Different camera protocol and ownership |
| Storage | microSD catalog and media files | Current firmware captures an in-memory JPEG frame | Not directly compatible |
| Remote delivery | Hub check-in, acknowledgements, presigned object-storage transfers; optional WebDAV | Existing HTTPS JPEG upload helper, no selected production endpoint yet | Different protocol contract |
| Toolchain | Upstream development docs specify ESP-IDF 5.5.6 | Ravatronix baseline is ESP-IDF 5.3.2 | Do not transplant components without dependency review |

## Backend/API finding

The upstream optional backend is a serverless AWS SAM application, not a generic JPEG receiver. Its device API includes authenticated hub check-in and acknowledgement operations. The hub reports a catalog of cameras and media; thumbnail/video transfers use short-lived presigned object-storage URLs. The gallery app uses a separate user token model.

Consequences:

- There is no verified generic `POST /upload` endpoint for a Ravatronix OV3660 JPEG.
- A Ravatronix implementation would have to emulate TrailCamHub's hub identity, check-in payload, camera/media catalog, acknowledgements, upload lifecycle, and provisioning model—or add a new upstream-compatible endpoint.
- Deploying the AWS backend also requires its infrastructure and user/hub provisioning. It is not simply a URL that can be placed in the current firmware.
- Do not send an OV3660 snapshot to the upstream API until a supported ingestion contract is confirmed.

The similarly named commercial service at `trailcamhub.com` is a separate product. Its API and account model must not be confused with the open-source GitHub project reviewed here.

## Reusable engineering ideas

These ideas can inform Ravatronix without importing TrailCamHub's board-specific code:

1. Keep camera capture separate from network upload.
2. Use a bounded upload queue and retry policy; do not retain camera frame buffers while waiting indefinitely for a network.
3. Make upload operations idempotent and acknowledge only after the backend confirms durable receipt.
4. Use TLS certificate validation and keep credentials out of source, logs, and firmware defaults.
5. Record per-transport byte counts and useful modem/network diagnostics.
6. Bound modem attach and upload time, and recover cleanly after loss of IP connectivity.
7. Keep network credentials and device identity in protected runtime configuration, not in source control.

Ravatronix already has a long-lived PPP supervisor, link diagnostics, HTTPS certificate-bundle validation, partial-write handling, non-2xx rejection, and host contract tests. These should remain the basis of its own network path.

## Ravatronix implementation decision

Do not add TrailCamHub's modem driver, camera protocol, board presets, AWS check-in payload, or gallery assumptions to the current firmware.

Keep the existing `backend_client_upload_snapshot()` as a transport-level HTTPS primitive only. It must not be called with a guessed endpoint or placeholder credentials.

Before implementing the camera-to-backend orchestration, select and document one backend contract with:

- HTTPS base URL and exact upload path;
- authentication method and device provisioning procedure;
- JPEG body format and required metadata;
- success response and durable-receipt semantics;
- maximum image size, rate limits, retention, and deletion policy;
- secure runtime provisioning/rotation of the device credential.

After the contract is approved, implement a bounded snapshot-upload task behind the existing cellular and electrical confirmation gates, with Wi-Fi and PPP using the same backend client where practical.

## Hardware-dependent hold points

The following remain blocked until the actual Ravatronix board and modem carrier can be inspected/tested:

- confirm modem carrier-board input supply and transient-current capability;
- confirm UART logic levels and any required level shifting;
- confirm exact UART pin mapping and modem identity/revision;
- test SIM readiness, Rightel registration, APN/PDP, PPP IP and DNS;
- test TLS upload and recovery on the live network.

The CI-only cellular compile remains compile-only. No modem-enabled firmware is approved for flashing by this assessment.

## Sources reviewed

- [TrailCamHub README](https://github.com/ThomasPohl/TrailCamHub)
- [TrailCamHub hardware documentation](https://github.com/ThomasPohl/TrailCamHub/blob/main/docs/hardware.md)
- [TrailCamHub modem documentation](https://github.com/ThomasPohl/TrailCamHub/blob/main/docs/modem.md)
- [TrailCamHub modes and destinations](https://github.com/ThomasPohl/TrailCamHub/blob/main/docs/modes.md)
- [TrailCamHub backend API overview](https://github.com/ThomasPohl/TrailCamHub/blob/main/backend/README.md)
- [TrailCamHub development/toolchain notes](https://github.com/ThomasPohl/TrailCamHub/blob/main/docs/development.md)
