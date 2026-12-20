# Security notice — legacy AP+STA Wi-Fi provisioning sketch

**DEVELOPMENT ONLY — NOT FOR UNTRUSTED NETWORKS — NOT PRODUCTION READY**

This experimental sketch exposes the camera stream, capture, Wi-Fi setup page,
and Wi-Fi credential write endpoint over plain HTTP without per-route
authentication. The Wi-Fi credentials submitted to `/wifi-save` are persisted
in NVS. A device AP password does not protect the HTTP routes from another
client already connected to that AP.

The sketch is now blocked from normal builds. A local development build requires
an explicit `RAVA_ENABLE_INSECURE_CAMERA_APSTA` opt-in and a private
`RAVA_CAMERA_AP_PASSWORD` build definition of at least 12 characters.
Defining `RAVA_PRODUCTION_BUILD` intentionally causes compilation to fail.

Wildcard CORS has been removed and failed URI registration now stops the
partially initialized server. These changes do not add TLS, authentication,
CSRF protection, or encrypted credential provisioning. Use only on an isolated
bench network with non-sensitive test credentials, then erase test credentials.

The product architecture remains ESP32-S3 -> A7670E cellular -> authenticated
camera gateway -> Android app. Do not use this sketch as a remote camera or
production provisioning path.
