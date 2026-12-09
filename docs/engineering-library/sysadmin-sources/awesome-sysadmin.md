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

## Deep review: Deployment Automation category

**Source:** Awesome Sysadmin `Deployment Automation` section  
**Review date:** 2026-12-09  
**Review status:** Upstream README-level technical review; no tool installed, configured, or run against a Ravatronix server.

### Catalogue scope

This category is about deploying applications and managing server releases. The current catalogue includes Capistrano, CloudSlang, CloudStack, Cobbler, Fabric, FaynoSync, Genesis, munki, and Overcast. These tools do not all solve the same problem: some automate SSH-based application releases, some provision infrastructure, and FaynoSync manages application update distribution.

### Candidate assessment

| Candidate | What upstream documents | Ravatronix fit | Decision |
|---|---|---|---|
| Fabric | Python library/CLI for executing commands remotely over SSH; built on Invoke and Paramiko | Could automate a small number of repeatable deployment tasks on a Linux backend host | Best lightweight candidate if we later need SSH-based server deployment; defer until host and deployment steps are known |
| Capistrano | Ruby/Rake/SSH deployment framework with stages, roles, parallel execution, and a conventional release workflow | Capable, but introduces Ruby/Rake conventions and assumes key-based SSH access; likely more framework than the initial backend needs | Do not adopt now; reconsider only if deployments grow to multiple hosts/stages and the team wants its release conventions |
| FaynoSync | Self-hosted update API/dashboard for desktop application releases; stores build artifacts in S3-compatible storage and tracks version metadata; README quickstart includes API, MongoDB, Redis, and object storage | Not a ready-made ESP32 OTA solution. Its documented updater ecosystem targets desktop application frameworks; Android native app distribution and ESP32 firmware update flows need separate compatibility/security validation | Do not use for firmware OTA. Defer for Android until its client integration, signing/verification model, hosting cost, and operational dependencies are independently validated |
| Overcast | SSH-based CLI focused on provisioning and operating DigitalOcean servers/clusters | Provider-specific and unnecessary until Ravatronix has a DigitalOcean host or multi-server fleet | Exclude from current plan |
| Cobbler | Network installation/provisioning server | Intended for provisioning machines, not deploying the Ravatronix app/backend or updating an ESP32 | Not relevant |
| CloudStack | Cloud infrastructure management platform | Infrastructure platform rather than a lightweight application release tool | Not relevant to current scale |
| CloudSlang | Flow-based orchestration for deployed applications | Adds an orchestration layer without a defined workflow requirement | Defer |
| Genesis | Template framework for multi-environment BOSH deployments | No BOSH environment in the current Ravatronix architecture | Not relevant |
| munki | Web-server-based package management for macOS clients | Ravatronix targets Android and ESP32, not managed macOS fleets | Not relevant |

### Recommended Ravatronix release architecture

Do not introduce a separate deployment product yet. Keep GitHub Actions as the build/release orchestrator and choose the smallest deployment mechanism that matches the eventual hosting platform.

1. **Backend:** build a versioned immutable artifact or container image; deploy first to staging, run health/readiness checks, then require an explicit production approval.
2. **Android:** retain Gradle for builds. Treat app signing and distribution as a separate controlled release process; signing credentials must be protected and never printed in CI logs.
3. **ESP32 firmware:** keep firmware artifacts separate from backend releases. A successful compile is not permission to flash or update a live device. Require artifact integrity checks and a documented hardware validation gate.
4. **Rollback:** preserve the previous known-good backend release and document a tested rollback path before enabling automated production deployment.
5. **Access:** if SSH deployment is eventually selected, use a dedicated least-privilege deployment identity, key-based authentication, host-key verification, narrowly scoped commands, and auditable logs. Avoid broad administrator credentials.
6. **Secrets:** inject credentials through GitHub environment/repository secrets or the hosting platform's secret manager. Never place tokens, private keys, passwords, or signing material in repository files or deployment logs.
7. **Separation:** a backend deployment must never trigger firmware flashing, modem commands, camera operations, or device-control actions as a side effect.

### Decision

**No new deployment-automation dependency is approved for the current Ravatronix milestone.** Fabric is the most plausible lightweight option if a future Linux host requires scripted SSH deployment. Capistrano is a more structured alternative for a larger multi-stage/multi-server setup. FaynoSync is not approved for ESP32 OTA and is deferred for Android pending a separate client and update-security review.

This review is based on the catalogue and upstream README material, not a security audit or runtime test. No code, workflows, server configuration, Android release configuration, or firmware was changed.

### Next gate

Revisit deployment automation only after the backend hosting target and deployment topology are selected. At that point, compare the host's native deployment mechanism with a minimal Fabric script, and test staging deployment, health checks, rollback, access restrictions, and secret handling before production use.

### Upstream references

- Catalogue: https://github.com/awesome-foss/awesome-sysadmin
- Fabric: https://github.com/fabric/fabric
- Capistrano: https://github.com/capistrano/capistrano
- FaynoSync: https://github.com/ku9nov/faynoSync
- Overcast: https://github.com/andrewchilds/overcast
- Cobbler: https://github.com/cobbler/cobbler
- CloudStack: https://github.com/apache/cloudstack
- CloudSlang: https://github.com/CloudSlang/score
- Genesis: https://github.com/genesis-community/genesis
- munki: https://github.com/munki/munki

## Deep review: Configuration Management category

**Source:** Awesome Sysadmin `Configuration Management` section  
**Review date:** 2026-12-09  
**Review status:** Upstream README-level review and Ravatronix fit assessment; no configuration manager installed or run.

### Scope

Configuration management keeps server configuration consistent and repeatable: packages, service definitions, users, permissions, firewall policy, application configuration templates, and routine maintenance. It is distinct from ESP32 firmware configuration and from application release orchestration.

The catalogue lists Ansible, CFEngine, CINC, cloud-init, OpenVox, Rudder, and Salt.

### Candidate assessment

| Candidate | Upstream role | Ravatronix fit | Decision |
|---|---|---|---|
| Ansible | Agentless IT automation using existing SSH access; playbooks describe repeatable configuration and deployment tasks | Strong candidate for a small Linux backend host: can document and apply server setup without installing a persistent agent on every managed host | Preferred candidate for a later server stage; not installed yet |
| cloud-init | Initializes cloud/VM instances at first boot from metadata and user/vendor data; can create users, configure SSH, and perform initial setup | Useful only if the selected hosting provider/image supports it; it is bootstrap, not a continuous configuration manager | Optional companion to Ansible, subject to host support |
| Salt | Event-driven automation and configuration management with desired-state enforcement and remote execution | Powerful, but adds a larger control-plane/agent architecture than the current single-backend-host need establishes | Defer |
| CFEngine | Configuration and maintenance platform designed for consistent management across systems | More suitable to larger fleets and continuous policy enforcement than the current project scale | Defer |
| OpenVox | Community implementation of Puppet-style centralized declarative system administration | Adds a separate agent/server ecosystem and DSL without a current requirement | Defer |
| Rudder | Infrastructure automation, security posture, patching, compliance, central server and optional relays/agents | Potentially useful for a larger managed fleet; current Ravatronix does not need its operational footprint | Defer; reassess only if fleet/compliance needs emerge |
| CINC | Chef distribution using Ruby recipes for system configuration | No existing Chef/Ruby configuration estate | Not needed |

### Recommended Ravatronix approach

**Prefer simple, version-controlled configuration before adding a management platform.**

1. Keep non-secret server configuration in a dedicated, reviewed repository directory (for example, `deploy/ansible/`) only after the backend host is selected.
2. If the host is a supported Linux server with SSH access, prototype a small Ansible playbook for a staging environment.
3. Keep initial machine bootstrap separate: use provider-supported cloud-init only for first-boot tasks, if available; let Ansible manage repeatable ongoing configuration.
4. Start with read-only inventory and check/diff review. Require an explicit human approval before applying changes to production.
5. Limit automation to backend infrastructure: operating-system packages, service users, service units, reverse-proxy configuration, log rotation, and firewall rules needed by the selected architecture.
6. Keep application secrets in the hosting platform's secret manager or another dedicated secret store. Do not put credentials, private keys, tokens, SIM data, or user data in playbooks, inventory, Git history, or logs.
7. Use a dedicated deployment identity with least privilege, verified SSH host keys, narrowly scoped privilege escalation, and auditable execution.
8. Test idempotence: running the same approved playbook twice should not create unintended changes on the second run.
9. Keep a documented recovery path for configuration changes that break service startup or connectivity.
10. Do not manage ESP32 firmware, modem AT commands, camera settings, Android signing, phone-local recordings, or robot motion through server configuration management.

### Relationship to the previously reviewed tools

- **GitHub Actions** remains the CI/build orchestrator and can later run reviewed configuration checks or invoke a controlled staging deployment.
- **Fabric** from the Deployment Automation review remains a possible lightweight SSH task runner, but Ansible is a better fit when configuration should be declared and reviewed as reusable desired state.
- **Gatus** remains the monitoring candidate; it observes backend health and does not apply configuration.
- These tools have distinct responsibilities and should not be combined into a large stack without a concrete operational need.

### Decision

**Conditional preference: Ansible for future backend server configuration.** It is the strongest match among the reviewed candidates for a small Linux-hosted Ravatronix backend because it uses SSH and does not require a persistent remote agent. This is not an approval to install or run it: the actual host, operating system, access model, and deployment design must be confirmed first.

**cloud-init is optional for first-boot initialization only.** Salt, CFEngine, OpenVox, Rudder, and CINC are deferred because their additional operational model is not justified by the current project scale.

This review is based on upstream project README/documentation, not a security audit or runtime test. No server, repository workflow, app, or firmware configuration was changed.

### Next gate

After selecting the backend host, validate OS support, SSH access restrictions, secret injection, staging-only execution, idempotence, change review, and rollback. Only then decide whether to add a minimal Ansible configuration directory to Ravatronix.

### Upstream references

- Catalogue: https://github.com/awesome-foss/awesome-sysadmin
- Ansible: https://github.com/ansible/ansible
- cloud-init: https://github.com/canonical/cloud-init
- Salt: https://github.com/saltstack/salt
- CFEngine: https://github.com/cfengine/core
- OpenVox: https://github.com/OpenVoxProject/openvox
- Rudder: https://github.com/Normation/rudder
- CINC: https://cinc.sh/



## Deep review: Configuration Management Database (CMDB)

**Source:** Awesome Sysadmin `Configuration Management Database` category  
**Review date:** 2026-12-09  
**Review status:** Upstream README-level review and project-fit assessment; no CMDB installed or populated.

### Candidate assessment

| Candidate | Documented role | Ravatronix fit | Decision |
|---|---|---|---|
| NetBox | Network source of truth; models IP addresses, devices, racks, cabling, and network relationships; exposes APIs | Useful if Ravatronix grows into a fleet with multiple servers, gateways, network segments, and managed addresses. A single ESP32, one modem, one app, and a not-yet-final backend do not justify operating a full CMDB | Defer; strongest candidate if infrastructure/fleet complexity grows |
| i-doit | IT documentation and CMDB | Broad IT asset/documentation model, but larger than the current project needs | Not needed now |
| iTop | IT service management/ITIL platform with CMDB capabilities | Ticketing/service-management scope is not part of the current release requirements | Not needed now |

### Decision and safeguards

- Keep the current engineering library and repository documentation as the source of project decisions for this stage.
- Do not treat NetBox as device discovery, remote control, monitoring, or a replacement for the backend database.
- If the project later manages multiple deployed nodes, record only infrastructure metadata (asset IDs, roles, network allocations, relationships); never store credentials, SIM PINs, camera footage, or private keys in CMDB fields.
- **Decision:** no CMDB dependency for the current milestone. Reassess NetBox only when there is a real multi-node/network-inventory requirement.

This was a documentation review, not a deployment or security audit. No application, server, firmware, or network configuration was changed.

### Upstream references
- Catalogue: https://github.com/awesome-foss/awesome-sysadmin
- NetBox: https://github.com/netbox-community/netbox
- iTop: https://github.com/Combodo/iTop
- i-doit: https://www.i-doit.org/

## Deep review: Diagramming

**Source:** Awesome Sysadmin `Diagramming` category  
**Review date:** 2026-12-09  
**Review status:** Upstream README-level review; no diagramming software installed or added as a runtime dependency.

### Candidate assessment

| Candidate | Documented role | Ravatronix fit | Decision |
|---|---|---|---|
| Mermaid | Text-based diagrams rendered from concise diagram definitions; supports architecture and flow diagrams | Strong fit for version-controlled architecture, network flows, state machines, firmware/app/backend boundaries, and operational runbooks | Use as documentation format where the repository renderer supports it; no application dependency |
| diagrams.net / draw.io | Visual diagram editor and whiteboard | Useful for detailed wiring, enclosure, board layout, and presentation diagrams; not required for text-first architecture docs | Optional authoring tool; generated diagrams may be committed as source/export |
| Kroki | API that renders diagrams from text descriptions | Could provide centralized rendering later, but adds a hosted service/API and deployment dependency | Defer; Mermaid source in Git is simpler |

### Decision

- Prefer Mermaid source committed with documentation for architecture and sequence/flow diagrams.
- Use diagrams.net when visual placement, wiring, or detailed manual layout is materially better.
- Do not make a diagram renderer a runtime dependency of the Android app, backend, or ESP32 firmware.
- Review licensing for any third-party icons/stencils separately; do not assume an exported diagram grants rights to redistribute source icon assets.

No diagrams or software were added in this review. This is a tooling recommendation only.

### Upstream references
- Catalogue: https://github.com/awesome-foss/awesome-sysadmin
- Mermaid: https://github.com/mermaid-js/mermaid
- diagrams.net: https://github.com/jgraph/drawio
- Kroki: https://github.com/yuzutech/kroki

## Deep review: IT Asset Management

**Source:** Awesome Sysadmin `IT Asset Management` category  
**Review date:** 2026-12-09  
**Review status:** Catalogue and Snipe-IT upstream README reviewed; no inventory platform deployed.

### Candidate assessment

| Candidate | Documented role | Ravatronix fit | Decision |
|---|---|---|---|
| Snipe-IT | Web-based IT asset and license inventory with REST API, role-based permissions, and mobile-friendly interface | Could track a growing collection of lab equipment, boards, modems, cameras, and accessories, but a dedicated asset platform is unnecessary for the current small project inventory | Defer; use a simple repository inventory now |
| GLPI | IT resource inventory and administration/service desk | Broad IT service desk and asset-management suite; current project has no helpdesk or enterprise fleet need | Not needed now |
| OCS Inventory NG | Hardware/software inventory and deployment for managed endpoints | Designed for desktop/server IT estates, not ESP32 telemetry or embedded device control | Not suitable for current device inventory |
| openDCIM / RackTables / Ralph | Data-center, rack, and network asset inventory | No rack/data-center estate to model | Not relevant now |
| opsi | Managed Windows/Linux client inventory, deployment, and patching | Does not address the embedded firmware lifecycle | Not relevant now |

### Decision

Maintain a lightweight, version-controlled bill of materials and hardware register for Ravatronix. Record component name, model/revision, role, source, status, compatibility evidence, and test status. Keep serial numbers, personal identifiers, credentials, and sensitive account details out of public repository records. Revisit Snipe-IT only if the lab inventory grows enough to require check-in/out, ownership, warranty, or license tracking.

No inventory service was installed and no hardware records were changed.

### Upstream references
- Catalogue: https://github.com/awesome-foss/awesome-sysadmin
- Snipe-IT: https://github.com/grokability/snipe-it
- GLPI: https://github.com/glpi-project/glpi
- OCS Inventory NG: https://github.com/OCSInventory-NG

## Cross-category screening: remaining catalogue

The following categories were screened against the current Ravatronix scope (one embedded device, Android controller, cellular camera link, and a backend that is still being finalized). This is a relevance screen, not an individual security audit of every listed project.

| Category | Screening result | Ravatronix disposition |
|---|---|---|
| Build and software organization tools | HPC compiler/module environment managers (EasyBuild, Environment Modules, Lmod, Spack) | Not needed; retain ESP-IDF and Gradle toolchains |
| ChatOps | IRC/chat bots and chat-driven operations | Defer; no operational chat channel or approved command model |
| Cloud Computing | Points to the broad CNCF landscape rather than a specific deployable tool | No platform selected; choose hosting based on actual backend requirements and cost |
| Code Review | Points to a separate project-management catalogue | Continue GitHub pull-request review and protected changes; no new review server |
| CI/CD | Many independent CI servers and Kubernetes/GitOps deployment systems | Keep existing GitHub Actions; do not add Jenkins/ArgoCD/etc. without a concrete runner or deployment requirement |
| Control Panels | General server administration panels; MeshCentral is remote IT management | Do not expose a generic admin panel as the robot control plane; prefer minimal host administration and authenticated app/backend APIs |
| Databases | Catalogue delegates to a database directory | Keep the already-selected backend data design under review; no new database chosen from this category |
| Distributed Filesystems | Ceph, HDFS, GlusterFS, JuiceFS, etc. target clustered storage | Not justified; video recording remains phone-local by project decision, and backend storage should remain modest |
| DNS control panels / DNS servers | Domain automation and authoritative/recursive DNS services | Use the hosting provider's DNS initially; do not operate authoritative DNS infrastructure for this project |
| Editors | General code editors and IDEs | Developer tooling preference, not a Ravatronix runtime component |
| Identity management / LDAP / SSO | Enterprise directory and identity platforms | Do not add a separate identity stack now; use a well-maintained application auth provider and least-privilege roles |
| Mail clients | Desktop email clients and IMAP migration tools | Not part of product runtime; notifications can use a provider integration if later needed |
| Metrics & Metric Collection | Grafana, Telegraf, VictoriaMetrics, Graphite, Collectd, etc. | Keep telemetry minimal initially; Gatus can cover endpoint availability. Add metrics stack only when real diagnostic questions justify storage and dashboards |
| Miscellaneous | Windows package managers, disk imaging, newsletter tools | No current project need |
| PaaS | CapRover, Coolify, Dokku, Kubernetes-oriented or serverless platforms | Potential hosting choices, not add-on dependencies. Compare only after backend runtime, budget, persistent storage, TLS, backups, and region are known |
| Packaging | Debian/RPM repository and installer builders | Not needed for ESP-IDF firmware or Android APK/AAB distribution at current stage |
| Project Management | Catalogue delegates to another directory | Continue existing GitHub issues/projects; avoid parallel task systems |
| Queuing | Message brokers and distributed job queues | Defer. Start with direct authenticated request/response and bounded background jobs; add a broker only for demonstrated asynchronous workload or fan-out |
| Remote Desktop Clients | Linux desktop remote-access clients | Not a product feature or backend dependency |
| Router | Router/firewall distributions (OpenWrt, OPNsense, pfSense, etc.) | Not needed; do not modify user's network equipment as part of this release |
| Service Discovery | Consul, etcd, ZooKeeper | Excessive for a small fixed backend topology; use explicit service URLs/configuration and provider networking |
| Software Containers | Docker, Compose, Podman, Swarm, Incus, etc. | Docker Compose remains a conditional deployment candidate if the chosen host supports it; no cluster/orchestrator required |
| Time Servers | Chrony, NTPsec, OpenNTPD, Roughtime, PTP | Device already has an SNTP/NTP synchronization path in its firmware test history; use trusted system time on the backend. Do not run a public time server. Revisit only if time drift or offline precision becomes a measured issue |
| Troubleshooting | mtr, Wireshark, mitmproxy, Sysdig, grml | Useful as developer diagnostics when investigating a specific network/backend issue; not production dependencies. Capture only authorized traffic and redact tokens/personal data |
| Version control | Git, Mercurial, Fossil, Subversion, Darcs | Keep GitHub/Git as canonical version control; no migration |
| Virtualization | KVM, Proxmox, QEMU, VirtualBox, Xen, etc. | Optional local test infrastructure only if a host machine is available; not needed to ship the current release |
| VPN | Headscale, WireGuard, Nebula, OpenVPN, Firezone, etc. | Private overlay is a later option only if authenticated server-mediated access cannot meet the connectivity need. Never expose the ESP32 directly; validate Android and embedded-client support before choosing |
| Web servers | Catalogue delegates to a separate web-server directory | Select a maintained reverse proxy/web server only after hosting is chosen; require TLS, secure headers, request limits, authentication upstream, and restricted admin access |

### Cross-cutting findings

1. **Avoid platform sprawl:** the current architecture does not justify Kubernetes, service meshes, distributed storage, multiple identity servers, message brokers, or a separate CI server.
2. **Preserve boundaries:** GitHub Actions builds; Gradle builds Android; ESP-IDF builds firmware; backend APIs mediate device communication; Gatus observes service health; Ansible may configure a future Linux host.
3. **Privacy by design:** video stays on the phone; do not replicate camera recordings into server backup or monitoring systems unless the user explicitly changes that requirement.
4. **No direct public device exposure:** device access remains authenticated and mediated by the backend; network overlay/VPN is optional, not a shortcut around authorization.
5. **No secret leakage:** never commit credentials, private keys, SIM PINs, bearer tokens, or production endpoints with embedded secrets.
6. **Adoption gate:** every new service must have an owner, operational purpose, resource/cost estimate, backup/restore or recovery plan, access-control model, and a test in staging before production.

## Catalogue review completion status

- Reviewed previously in depth: initial infrastructure candidates, Gatus, Automation, Deployment Automation, Configuration Management.
- Reviewed in this continuation: CMDB, Diagramming, IT Asset Management, and a relevance screen of the remaining categories.
- **Not individually audited:** every project listed in every catalogue category. The screening table is not a claim that every upstream repository was security-reviewed, installed, or runtime-tested.
- **No new runtime dependencies approved or installed.**
- **No firmware, Android application, Supabase schema, server, GitHub Actions workflow, modem, or camera configuration changed.**
- This catalogue is a discovery source, not a mandatory implementation checklist. Only tools tied to a concrete requirement should proceed to deeper review.
