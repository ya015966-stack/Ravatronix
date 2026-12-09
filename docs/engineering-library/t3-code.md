# T3 Code — Engineering Library Review

**Upstream:** https://github.com/pingdotgg/t3code  
**Project:** Ravatronix  
**Review date:** 2026-12-09  
**Reviewed upstream snapshot:** `main` at `590b24ce4dd309d8a2711f0da2fe1fa88aa3ba50`  
**Latest release observed during review:** `v0.1.15` (published 2026-12-08)  
**License:** MIT for source code; T3 Code/T3 Tools names, logos, icons, domains and trade dress are separately protected.  
**Review status:** Deep documentation and architecture review; no installation, build, deployment, runtime test, fork, or integration performed.

## 1. Executive assessment

T3 Code is an open-source **control plane for coding agents**. It runs provider CLIs and agent sessions on a host machine that owns the code and credentials, while desktop, web, and mobile clients connect to that host. It is not a robot framework, embedded runtime, camera-stream service, or replacement for the Ravatronix Android app.

**Ravatronix relevance: useful future development-tool candidate, not a product dependency.** Its strongest value is the workflow around remotely supervising coding agents from a phone, isolating concurrent work in Git worktrees, reviewing diffs/checkpoints, and connecting external agents through scoped MCP access. It may help when Ravatronix has a reliable Linux/macOS/Windows development host. It does not remove the need for a host machine that remains awake and reachable.

**Current decision: keep as a documented future option; do not install or integrate now.** The current Ravatronix priorities remain firmware/modem/camera reliability and the existing Android/backend work. T3 Code must not become an extra control path to the physical robot.

## 2. What the project actually does

- A T3 Code **environment/server** runs on the machine that has the repositories, provider CLIs, credentials, terminal, Git working copies and project files.
- Web, desktop and mobile clients are control surfaces. They do not execute the coding agent locally or become the source of truth for the host's filesystem.
- Provider adapters hide differences between supported agent CLIs. The README lists Claude Code, Codex, OpenCode, Grok Build, Antigravity, Kiro, Pi, Muse Code, fx and ACP-compatible agents; built-in driver support and capabilities can vary by version.
- Each task is represented as a thread. Git worktrees can isolate work so parallel tasks do not edit the same checkout.
- Turn checkpoints and diffs support review and restoration. Checkpoints use hidden Git refs rather than adding commits to the user's branch.
- Source-control integrations cover multiple Git hosting and issue systems.
- An MCP interface can expose approved T3 Code capabilities to external agents such as ChatGPT or Claude, subject to the granted access.
- Durable TypeScript workflows can combine agent steps, code steps, schedules, webhooks and human approvals.

This is a development orchestration layer. It does not provide Ravatronix's device telemetry, cellular transport, camera capture, media storage, motor control, or end-user robot interface.

## 3. Architecture findings worth preserving

### 3.1 Server owns execution; clients are remote controls

The server is the execution boundary for provider processes, terminals, Git, checkpoints and filesystem operations. Clients use an authenticated RPC/WebSocket contract. This separation is a useful architectural reference for Ravatronix: the Android app should request authorized operations from the backend/device service rather than assuming it owns server-side state or credentials.

**Transferable principle:** keep the device-control API separate from the development-agent control plane. T3 Code's server must never be treated as the Ravatronix device backend.

### 3.2 Typed contracts and per-operation authorization

The architecture uses typed RPC contracts and checks authorization for individual methods. An authenticated socket does not automatically authorize every operation.

**Transferable principle:** when Ravatronix's backend API grows, define explicit request/response schemas and authorize each operation, rather than relying only on a successful login or open WebSocket.

### 3.3 Event-sourced orchestration and idempotent commands

T3 Code separates command decisions from side effects. Durable events/projections represent accepted state; external effects run after commit. Command receipts support safe retry/idempotency.

**Potential future value:** useful design reference for reliable long-running tasks such as firmware-build pipelines, device-job requests, and backend operations where a client may retry after a network interruption. Do not copy the full architecture into the current small firmware milestone without a demonstrated need.

### 3.4 Shared client connection runtime

Web and mobile share a connection owner per environment. One supervisor owns retry/backoff; cached state is distinguished from live connection state; transport health and data freshness are separate.

**Potential future value:** useful for Ravatronix Android connectivity design, especially reconnect handling over cellular networks. The key lesson is to avoid multiple independent reconnect loops and never label stale cached telemetry as live.

### 3.5 Provider adapters

Provider-specific behavior is isolated behind adapters/capabilities rather than spread throughout the UI and orchestration engine.

**Potential future value:** if Ravatronix later supports multiple AI providers, use an adapter boundary in its AI service. Do not embed provider-specific CLI behavior in ESP32 firmware.

### 3.6 Worktrees and checkpoints

Per-thread worktrees isolate code changes. Turn-level checkpoints make diffs/reverts reviewable without polluting the branch history.

**Strong future candidate:** use this model for parallel development tasks on the Ravatronix repository once a stable host is available. Preserve the existing Android application fingerprint and protect active user changes; always inspect diffs before merge.

## 4. Security review — important constraints

T3 Code's own SECURITY.md is unusually explicit and should be retained as a primary reference.

- The environment is **not a sandbox**. It runs agents and terminals with the host OS user's privileges.
- A full-scope client is effectively able to do what that OS user can do. A stolen full-scope session is therefore serious.
- Pairing credentials, session tokens, device links and MCP access need scoped grants, expiration/revocation and careful handling.
- Each RPC/MCP operation must enforce its own declared authorization. Read-only MCP must not reach write operations.
- The security model explicitly covers privilege/mode escalation, guest-link isolation, revocation failures, credential leakage, impersonation/SSRF, client-side code execution and workspace path escapes.
- The docs state that `filesystem:read` intentionally reaches files readable by the server's OS user. Do not place a T3 server account alongside unrelated secrets or personal files if narrower OS isolation is required.
- The T3 Connect relay is a trusted broker in the design; the docs describe protections intended to keep environment session tokens out of the relay. Device approval is an additional control.
- The remote architecture warns against sending credentials to an unverified endpoint or downgrading an HTTPS-paired route to plain HTTP.
- The default permission mode described in the user guide is Full access. For any future Ravatronix development use, prefer **Supervised** mode, explicit pairing, least privilege and human review.
- Review repository-controlled project actions (including `t3.json` commands) before enabling/running them. A repository action is executable host-side code, not inert metadata.
- Keep secrets out of Git, logs, prompts, webhook payloads and shared documentation. Use a protected secret store/environment variables and rotate credentials if exposure is suspected.
- Do not expose a full-access T3 server directly to the public internet. Prefer a private network/approved remote-access route, HTTPS where applicable, one-time pairing and device revocation.

**Ravatronix rule:** T3 Code is never an authorization bypass for device commands. No agent workflow should directly flash firmware, issue modem AT commands, change camera settings, move motors, or operate the physical device without a separate explicit, authenticated, human-approved device-control path.

## 5. Platform and operational fit

- The official mobile app is a client for Android and iOS; it connects to a server on another machine. It is not documented as a supported Android/Termux server host.
- The CLI install guide covers macOS/Linux and Windows PowerShell; desktop distributions cover macOS, Windows and Linux variants.
- The background-service guide documents Linux systemd user services, macOS login services and Windows Task Scheduler.
- The host must remain awake and running for remote agent sessions to continue.
- The inspected root `package.json` pins Node.js `26.14.0` and pnpm `12.26.0`; source development is a sizable multi-app monorepo with native mobile build tooling.
- Android app development from source uses Expo Dev Client/native modules; it is not equivalent to simply running the server on Android.
- T3 Connect can provide remote access without router port forwarding. LAN/Tailscale routes are also documented. Network reachability does not replace authentication or per-operation authorization.

**Compatibility conclusion:** a Linux laptop or VPS could be evaluated as a future host. Do not assume the current Termux bridge can host T3 Code; Termux/Android-as-server support was not established by the reviewed documentation. The Android T3 app, if used, would be a separate remote client.

## 6. Ravatronix fit matrix

| Area | Potential value | Decision |
|---|---|---|
| Remote coding-agent supervision from Android | High if a stable development host is available | Future evaluation |
| Parallel work on GitHub repository | High; worktree isolation and diff review are relevant | Candidate |
| ChatGPT/Claude external-agent access through MCP | Potentially useful for supervised development | Defer; start read-only if evaluated |
| Durable build/review workflow with human approval | Useful for CI/release orchestration | Future candidate; no direct device operations |
| Android Ravatronix app | No direct code reuse or embedding established | Do not integrate |
| ESP32-S3 firmware | Not an embedded runtime or firmware framework | Not applicable |
| OV3660 camera / A7670E modem | No direct hardware or transport support | Not applicable |
| Live camera viewing / phone-local video storage | Not its purpose | Not applicable |
| Supabase/backend data layer | Does not replace the selected backend/data architecture | Not applicable |
| Termux bridge | Not proven to be a compatible host or drop-in replacement | Keep separate |

## 7. Features and ideas to keep for possible future use

These are **ideas to revisit**, not approved implementation tasks:

1. **Phone-supervised development control plane:** run coding agents on a dedicated Linux host and use an Android client to inspect progress and approve sensitive actions.
2. **Per-task Git worktrees:** isolate independent firmware, Android, backend and documentation tasks; merge only after diff/test review.
3. **Checkpoint and rollback workflow:** preserve known-good state before risky refactors and make restoration explicit.
4. **Read-only MCP first:** allow an external assistant to inspect project/thread status before granting launch, edit, terminal or settings capabilities.
5. **Explicit permission ladder:** supervised by default; grant broader capabilities only for a named task and revoke afterward.
6. **Typed event stream and idempotency:** use for backend operations that must survive cellular disconnects and retries.
7. **Single reconnect supervisor:** apply to the Android app's remote-device/backend connection layer; separate connection status from telemetry freshness.
8. **Durable staged workflows:** build → automated checks → artifact validation → human approval → release. Firmware flashing and live device actions remain outside the workflow unless a future, separately reviewed safety design explicitly authorizes them.
9. **Project-local action definitions:** keep repeatable setup/test/lint/build commands documented and reviewed; never execute untrusted repository scripts automatically.
10. **Provider adapter boundary:** keep any future multi-provider AI service modular.

## 8. Best upstream documents to preserve

The links below point to the original maintained documents. This library stores curated summaries and Ravatronix-specific conclusions rather than copying the upstream documentation verbatim; re-open the upstream pages before relying on version-specific behavior.

### User and operator guides

- [User guide and documentation index](https://github.com/pingdotgg/t3code/blob/main/docs/user/README.md) — concepts, prerequisites, and complete documentation map.
- [Install and first run](https://github.com/pingdotgg/t3code/blob/main/docs/user/install.md) — supported host installs, CLI/desktop/mobile separation, provider setup.
- [Remote access](https://github.com/pingdotgg/t3code/blob/main/docs/user/remote-access.md) — T3 Connect, LAN/private routes, pairing, device approval and revocation.
- [Permission modes](https://github.com/pingdotgg/t3code/blob/main/docs/user/permission-modes.md) — Supervised/Auto/Full access and provider-specific differences.
- [Source control](https://github.com/pingdotgg/t3code/blob/main/docs/user/source-control.md) — Git hosting, PRs, issues and CI integration.
- [Outside agents / MCP](https://github.com/pingdotgg/t3code/blob/main/docs/user/outside-agents.md) — connecting ChatGPT/Claude/other MCP clients and granting read-only or operational access.
- [MCP servers and skills](https://github.com/pingdotgg/t3code/blob/main/docs/user/tools.md) — secret handling, environment/project MCP configuration and skill controls.
- [Project configuration and actions](https://github.com/pingdotgg/t3code/blob/main/docs/user/t3-json.md) — schema, project scripts, worktree defaults and executable actions.
- [Durable workflows](https://github.com/pingdotgg/t3code/blob/main/docs/user/workflows.md) — persistent multi-stage TypeScript workflows, human questions, schedules and webhooks.
- [Project settings and overrides](https://github.com/pingdotgg/t3code/blob/main/docs/user/project-settings.md) — environment/project scope, inheritance and cleanup.
- [Multi-repository projects](https://github.com/pingdotgg/t3code/blob/main/docs/user/multi-repo-projects.md) — coordinating several repositories and isolated worktrees.
- [Diffs and workspace files](https://github.com/pingdotgg/t3code/blob/main/docs/user/diffs.md) — review and restore work.
- [Background service](https://github.com/pingdotgg/t3code/blob/main/docs/user/background-service.md) — host lifecycle, service setup and troubleshooting.

### Architecture and security references

- [Architecture overview](https://github.com/pingdotgg/t3code/blob/main/docs/internals/01_architecture.md) — server/client ownership, contracts, orchestration, event and checkpoint model.
- [Environment authentication](https://github.com/pingdotgg/t3code/blob/main/docs/internals/04_environment-auth.md) — scoped sessions, delegation, DPoP, RPC authorization and MCP principals.
- [Remote architecture](https://github.com/pingdotgg/t3code/blob/main/docs/internals/05_remote.md) — route trust, environment identity, peer links and remote execution boundaries.
- [T3 Connect internals](https://github.com/pingdotgg/t3code/blob/main/docs/internals/06_t3-connect.md) — relay trust, bootstrap credentials, device approval and tunnel lifecycle.
- [Shared connection runtime](https://github.com/pingdotgg/t3code/blob/main/docs/internals/09_connection-runtime.md) — retry ownership, mobile lifecycle, cache freshness and multi-environment connections.
- [Security policy and threat model](https://github.com/pingdotgg/t3code/blob/main/SECURITY.md) — security boundaries, threat triage and intended behavior. **Read before any deployment or integration.**
- [Development runbook](https://github.com/pingdotgg/t3code/blob/main/docs/operations/00_development.md) — source checkout, dev environment and checks.
- [Mobile source-development guide](https://github.com/pingdotgg/t3code/blob/main/apps/mobile/README.md) — Android/iOS native client build and development lifecycle.

### Governance and licensing

- [MIT license](https://github.com/pingdotgg/t3code/blob/main/LICENSE) — applies to source code subject to its conditions.
- [Trademark and branding policy](https://github.com/pingdotgg/t3code/blob/main/TRADEMARK.md) — source license does not grant use of the T3 Code/T3 Tools identity or logos.
- [Contribution policy](https://github.com/pingdotgg/t3code/blob/main/CONTRIBUTING.md) — maintainer scope, focused bug-fix expectations and verification evidence.

## 9. Adoption gates if reconsidered

Before installing or connecting T3 Code for Ravatronix:

1. Identify a supported, always-available host and confirm its CPU/RAM/storage budget.
2. Use a dedicated OS account with access only to the intended repositories and provider credentials.
3. Confirm the current release, supported providers, Android client compatibility and installation requirements.
4. Bind locally by default; choose a private access route; require explicit device approval and HTTPS where applicable.
5. Start with read-only external MCP access and Supervised thread permissions.
6. Review every project action, workflow, webhook, MCP server and secret reference before enabling it.
7. Test on a disposable clone and isolated worktree; verify revoke, reconnect, backup and recovery behavior.
8. Keep Ravatronix firmware flashing, modem control, camera operations and physical actuation outside the T3 Code permission domain.
9. Record operational owner, update process, backup/restore procedure and rollback plan.
10. Approve deployment only after a separate staging test and explicit project decision.

## 10. Review outcome

- **Classification:** useful future development-tool reference.
- **Approved now:** documentation retention and future evaluation only.
- **Not approved now:** installation, production deployment, app embedding, code import, fork, MCP connection, or device-control integration.
- **What changed in Ravatronix:** engineering documentation only.
- **What did not change:** ESP32 firmware, Android application, Supabase schema, server configuration, Termux bridge, camera/modem settings, GitHub Actions and physical-device behavior.

This review is based on the upstream documentation and source metadata available on the review date. It is not a source-code audit, penetration test, reproducible build, or runtime compatibility test.
