# Awesome Sysadmin — Engineering Library Record

- **Source repository:** https://github.com/awesome-foss/awesome-sysadmin
- **Project website:** https://sysadmin.awesome-selfhosted.net/
- **Category:** Infrastructure / Sysadmin / Self-hosted services / DevOps
- **Source type:** Curated directory of open-source tools (not a single installable product)
- **Review date:** 2026-12-09
- **Library status:** Reviewed — selected tools require individual technical/security review
- **Integration status:** Not integrated; no source code copied

## Why it is relevant to Ravatronix

This catalogue can help select mature infrastructure components for the Ravatronix backend, remote device access, monitoring, deployment, logging, and backup workflows. It is not a source for ESP32 firmware drivers or OV3660/A7670E hardware support.

Ravatronix security constraints remain authoritative:
- Do not expose the ESP32 device directly to the public internet.
- Camera and control endpoints must require authentication.
- Keep API keys, tokens, SIM PINs, Wi-Fi credentials, and private certificates out of firmware and source control.
- Prefer server-mediated, authenticated communication between the Android app and device.

## Selected candidates for deeper evaluation

| Candidate | Upstream | Potential Ravatronix use | Initial disposition |
|---|---|---|---|
| Gatus | https://github.com/TwiN/gatus | Health checks for backend/API endpoints and alerting when services fail | High relevance; inspect configuration and deployment model |
| Restic | https://github.com/restic/restic | Encrypted, deduplicated backups for server-side configuration and data | High relevance for backend operations; never use as a substitute for phone-local video storage |
| Docker Compose | https://github.com/docker/compose | Reproducible deployment of a small backend stack | High relevance if the selected hosting environment supports containers |
| Headscale | https://github.com/juanfont/headscale | Self-hosted coordination/control plane for a private WireGuard-based overlay network | Conditional; evaluate operational complexity and Android/ESP32 client compatibility before adoption |
| Grafana | https://grafana.com/oss/grafana/ | Dashboards for backend and device telemetry | Later-stage option; likely unnecessary for the first working release |
| Loki | https://grafana.com/oss/loki/ | Centralized backend log aggregation | Later-stage option; evaluate storage and operational overhead |

## Deep review: Gatus

**Upstream:** https://github.com/TwiN/gatus  
**License shown by upstream repository:** Apache-2.0  
**Review status:** Documentation/configuration reviewed; not deployed or runtime-tested in Ravatronix.

### What it does

Gatus is an automated status-checking and alerting service. It periodically requests configured endpoints and evaluates conditions such as HTTP status, response body, response time, certificate expiry, DNS response, and connectivity. Its documented endpoint types include HTTP(S), ICMP, TCP, and DNS. It supports endpoint groups, configurable intervals, alert thresholds, maintenance windows, and optional Prometheus-style metrics at `/metrics`.

The documented default check interval is 60 seconds and default concurrency is 3. Alert configuration supports consecutive-failure and recovery thresholds; the documented defaults are 3 failures to trigger and 2 successes to resolve. These defaults are reasonable starting points for non-critical backend checks, but must be tuned after observing real service behavior.

### Ravatronix fit

Gatus is a good candidate for **backend and API availability monitoring**, not a device-control or media transport layer.

Suggested monitoring boundaries:

| Ravatronix component | Safe/appropriate Gatus check | Important limitation |
|---|---|---|
| Public backend health route | HTTPS request; require expected status and a minimal healthy response | Health response must not disclose secrets or internal topology |
| Android app API | Check a dedicated low-cost health/readiness route | A passing health check does not prove every authenticated user flow works |
| Authentication service | Check a non-sensitive readiness endpoint | Never put credentials or bearer tokens in a public URL |
| Realtime signaling/API | Check service readiness or a lightweight authenticated backend probe | Does not prove a camera stream is playable end-to-end |
| Database dependency | Prefer backend readiness that verifies dependency availability safely | Do not expose the database directly to Gatus or the public internet |
| ESP32-S3 / A7670E device | Have the device report an authenticated heartbeat to the backend; let the backend expose a derived device-freshness status for Gatus to check | Gatus should not poll an ESP32 exposed directly to the internet; a green backend check is not proof that the camera sensor is healthy |
| OV3660 camera | Backend can report last successful capture/diagnostic state if firmware reports it | Gatus does not inspect image quality, JPEG validity, or live video content |
| Phone-local video recording | No direct Gatus check recommended | Recording remains an Android app/device responsibility; Gatus cannot verify files stored only on the phone |

### Recommended integration shape

1. The ESP32 reports device heartbeat and selected diagnostic state to the authenticated Ravatronix backend over its existing secure transport.
2. The backend validates the device identity and timestamp, stores only the operational state needed, and exposes a minimal health/readiness route.
3. Gatus polls the backend's health routes over HTTPS.
4. The Android app reads device status through the authenticated backend path; it does not depend on direct public access to the ESP32.
5. Alerts notify the maintainer when backend services or device-heartbeat freshness cross agreed thresholds.

Keep the health response minimal. Do not include SIM identifiers, phone numbers, access tokens, Wi-Fi credentials, raw modem command output, camera frames, or other sensitive diagnostics.

### Configuration guidance (design only; not deployed)

- Use a dedicated health route with stable, documented response fields.
- Start with a moderate interval (for example, 60 seconds) and tune it to service criticality and hosting cost.
- Use failure/recovery thresholds to avoid noisy alerts from a single transient network issue.
- Separate endpoint groups such as `backend`, `auth`, and `realtime` so failures are easier to interpret.
- Keep Gatus configuration under version control, but inject credentials through the deployment platform's secret/environment-variable facility.
- If enabling `/metrics`, restrict access to the monitoring network or authenticated metrics collector.
- Protect the Gatus dashboard itself with its supported security configuration and/or a correctly configured authenticated reverse proxy. Do not assume that hiding a URL is access control.
- Use HTTPS for monitored public services and retain certificate verification; do not enable insecure TLS verification as a routine workaround.
- Configure alert providers only after choosing a supported, secured notification destination. Never commit webhook URLs or tokens.
- Persist Gatus storage if historical uptime/status data is required; confirm the selected storage backend and retention behavior before production use.

### Deployment decision

**Conditional approval for a later backend deployment stage.** Gatus can run as a container (the upstream README documents a container image), but Ravatronix has not yet established that its chosen hosting target supports Docker/Compose. Do not add a container or hosting dependency to the current firmware milestone. If the eventual host does not support containers, evaluate a native deployment route before adopting Gatus.

### Risks and non-goals

- Gatus is not a replacement for firmware diagnostics, modem AT diagnostics, camera capture validation, a streaming server, WebRTC, or Android-side recording.
- A green HTTP check only establishes that the configured check passed at that moment; it does not prove the full product is working.
- Monitoring endpoints can accidentally leak operational details. Expose only minimal health information.
- Alerting credentials and dashboard access require the same secret-management and access-control discipline as the main backend.
- Avoid aggressive polling of low-power devices or cellular links. Poll the backend; use device-originated heartbeats for device freshness.

### Decision

- **Relevance:** High for backend operations.
- **Code reuse:** None. Gatus is a separate monitoring service, not an ESP-IDF component.
- **Current status:** Evaluated from upstream README/configuration documentation only; not installed, configured, deployed, or tested.
- **Next gate:** Revisit after the Ravatronix backend has stable health/readiness routes and the hosting platform is selected. Then validate authentication, dashboard exposure, persistence, alert delivery, and failure/recovery behavior in a non-production environment.

## Source inspection notes

The Awesome Sysadmin README was reviewed, including its sections for backups, CI/CD, containers, logging, metrics, monitoring/status pages, service discovery, VPN, and web infrastructure.

The following upstream project documentation/READMEs were inspected at an initial level:
- **Gatus:** supports HTTP, ICMP, TCP, and DNS checks, condition evaluation, endpoint grouping, alert integrations, external endpoints, security configuration, and optional metrics. Useful for backend service health, not a direct camera-stream transport.
- **Restic:** supports encrypted backups and multiple storage backends, including local, SFTP, REST, and S3-compatible storage. Password/key recovery and restore testing must be part of any deployment plan.
- **Docker Compose:** defines multi-container applications in a Compose file and runs the stack as a unit. Hosting compatibility and secret handling need to be verified.
- **Headscale:** self-hosted control server for a private Tailscale/WireGuard-style network. It is not itself a drop-in firmware library; client support and network topology need validation.

A lookup of the catalogue's Beszel entry was attempted, but the upstream README fetch returned 404 during this review. Do not treat Beszel as evaluated or approved.

## Code reuse decision

No source code has been copied into Ravatronix. At this stage, these projects are infrastructure products and reference implementations, not firmware dependencies. If implementation later requires a small reusable component or configuration pattern, review the exact upstream file, license, dependencies, security posture, and compatibility first; record its origin and license beside any adapted code.

## Next review steps

1. Compare Gatus with the actual Ravatronix backend health/status endpoints.
2. Decide whether the backend deployment target supports Docker Compose; if not, document a native deployment alternative.
3. Define backup scope and retention before selecting Restic storage/backends.
4. Evaluate private-network access only after the authenticated backend path is working.
5. Keep all candidates marked as research until tested in the real deployment environment.

## Upstream

- Catalogue: https://github.com/awesome-foss/awesome-sysadmin
- Gatus: https://github.com/TwiN/gatus
- Restic: https://github.com/restic/restic
- Docker Compose: https://github.com/docker/compose
- Headscale: https://github.com/juanfont/headscale


## Deep review: Automation category

**Source:** Awesome Sysadmin `Automation` section  
**Review date:** 2026-12-09  
**Review status:** Category reviewed against Ravatronix needs; no automation tool installed or added.

### Scope clarification

In the catalogue, the `Automation` heading is specifically **build automation**, not a general-purpose home/robot automation platform. The catalogue separately lists configuration management, CI/CD, and deployment automation. Those categories must not be conflated.

### Candidate assessment

| Candidate | Catalogue role | Ravatronix relevance | Decision |
|---|---|---|---|
| GNU Make | Build task orchestration | Low incremental value: ESP-IDF already provides its own `idf.py` workflow and generated build system | Do not add as a new dependency |
| Gradle | Build automation for JVM/Android projects | Relevant to the Android app, but it is already the native Android build system | Keep existing Gradle workflow; no replacement |
| Apache Maven | Java project build/lifecycle | No current Maven-based component identified | Not needed |
| Apache Ant | General build automation, often legacy Java projects | No current Ant-based component identified | Not needed |
| Bazel | Multi-language, scalable build system | Could be considered only if the repository later becomes a large multi-language monorepo with measured build/reproducibility problems | Defer; too much migration/maintenance cost now |
| OpenBolt | Node provisioning and orchestration | Aimed at managing server nodes, not ESP32 firmware or Android app workflows | Not appropriate for current device workflow |
| Rake | Ruby-based build task automation | No Ruby build pipeline identified | Not needed |
| parse-dmarc | DMARC email-report parsing/dashboard | Unrelated to robot firmware, camera, cellular connectivity, or app build | Exclude from Ravatronix scope |

### Existing automation that should remain the default

Ravatronix already has a GitHub Actions firmware build workflow in the Firmware Lab. That is the most direct fit for repeatable firmware builds and downloadable artifacts. Keep build automation close to the repository and avoid introducing a second orchestrator without a concrete requirement.

Recommended automation boundaries:

1. **Firmware:** GitHub Actions runs deterministic ESP-IDF builds, records the ESP-IDF/toolchain version, and publishes versioned artifacts. Hardware flashing and real-device validation remain explicit test stages.
2. **Android:** retain the project's Gradle wrapper and Android build tasks. Do not migrate to Maven, Ant, Bazel, or Rake without a specific measured need.
3. **Repository quality:** automate formatting/static checks, configuration validation, and documentation checks as separate CI jobs where practical.
4. **Release safety:** do not automatically publish firmware as a production release merely because compilation passed. Require artifact checks and a documented hardware smoke-test gate.
5. **Secrets:** use repository/environment secret storage for signing keys and deployment credentials. Never print secrets in logs or commit them to workflow YAML.
6. **Device operations:** do not let a generic build runner execute arbitrary remote commands against a live robot. Keep device commands authenticated, narrowly scoped, logged, and separately authorized.

### Decision

**No new build-automation dependency is recommended at this stage.** Continue with GitHub Actions for firmware CI and Gradle for Android builds. Reassess Bazel only if build scale or reproducibility problems justify its complexity. Treat OpenBolt as server-node orchestration rather than a device automation solution.

This is a documentation-level assessment, not a workflow change. No firmware, app build scripts, GitHub Actions workflows, or device behavior were modified.
