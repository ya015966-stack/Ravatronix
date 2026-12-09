# Supabase telemetry transport (schema v1)

This component implements the HTTPS transport contract for
`POST /functions/v1/ingest-telemetry`:

- Headers: `x-device-uid`, `x-device-key`, `Content-Type: application/json`
- Body: `{"source":"esp32","metrics":{...}}`
- Metrics: schema version 1 with optional `system`, `cellular`, and `camera`
  groups, matching the server validator in the Android/backend repository.
- TLS certificate verification uses the ESP-IDF certificate bundle.
- The body is bounded to 16 KiB; the server remains the authoritative validator.

## Security / activation gate

The function accepts credentials only as runtime arguments. It does not read,
persist, provision, generate, or log device credentials. No caller is wired
into application startup. Device registration is currently fail-closed, so
uploads cannot succeed until a separate secure owner-authenticated provisioning
and key-rotation flow is implemented and a device is registered.

Do not add a device UID or device key to source code, sdkconfig defaults,
build arguments, CI variables, logs, or repository files. Do not enable
automatic uploads before the provisioning design is reviewed.

## Example metrics object

```json
{
  "schema_version": 1,
  "system": {
    "uptime_ms": 123456,
    "free_heap_bytes": 250000,
    "free_psram_bytes": 7000000
  },
  "cellular": {
    "registration_state": "home",
    "ppp_connected": true
  },
  "camera": {
    "ready": true,
    "width": 640,
    "height": 480,
    "frames_received": 120,
    "frames_dropped": 0
  }
}
```

Only report metrics that the corresponding firmware service has actually
measured. Missing values must be omitted rather than guessed.
