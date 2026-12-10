# OpenBot (nightly-labs) — Engineering Library Review

**Upstream:** https://github.com/nightly-labs/openbot  
**Project:** Ravatronix  
**Review date:** 2026-12-10  
**Reviewed upstream snapshot:** `main` at `9d3da7408b520f797256d63c461032ce20b0b8c8`  
**Latest release observed:** `v0.87.0` (published 2026-12-08)  
**License at reviewed version:** PolyForm Noncommercial 1.0.0; commercial use requires a separate license. Releases through `v0.1.11` are stated by upstream to remain Apache-2.0.  
**Upstream description:** Local-first desktop workspace for persistent AI teammates.  
**Review status:** Curated architecture, documentation, platform, licensing and security review. No installation, build, runtime test, deployment, account connection or integration performed.

## 1. Executive assessment

This is **not the OpenBot physical-robot project** and it does not provide a robot chassis, motor controller, ESP32 firmware, camera driver or robotics runtime. It is a local-first desktop workspace for persistent AI coding/work agents. It brings multiple agent providers into one desktop environment, gives each agent a workspace and conversation, and adds queues, file transfers, browser control, agent-to-agent messaging, channels, skills, routines and remote access from phone/web clients.

**Ravatronix decision: retain as a documented future development-workbench reference; do not install or integrate in the current milestone.**

Potential value:
- Coordinate separate coding agents for firmware, Android, backend and documentation work without merging their working directories.
- Keep per-agent workspaces, task queues, persistent conversations, file handoff and reviewable progress.
- Use its mobile client as a remote view/control surface for a desktop/server host.
- Study its provider adapter, Team API, WebRTC reconnect, file transfer, skill/MCP and task orchestration designs.

Reasons not to adopt now:
1. The current agent security model explicitly runs agents with `danger-full-access` and `approvalPolicy: never`. Agents can read/write local files, run commands, use the network and control the embedded browser without per-action approval after initial consent. The product is local-first, but the agents are not sandboxed from the host.
2. Current releases use **PolyForm Noncommercial 1.0.0**, not MIT or Apache-2.0. A commercial Ravatronix use would require a separate commercial license. The MIT license of selected third-party components (for example, the Computer Use binary) does not change the license of OpenBot itself.
3. It needs a supported desktop/server host. The Android app is a remote client, not an Android/Termux host runtime. This does not solve a phone-only development workflow.
4. It overlaps with the previously reviewed T3 Code development-control-plane candidate. Introducing both now would add operational complexity before the Ravatronix core release is stable.

## 2. What the project actually contains

OpenBot is a Bun workspace with:
- **Desktop host:** Electron main process, preload bridge, SolidJS renderer, agent backend, provider adapters, local database, queues, workspaces, browser host and operating-system integrations.
- **Web client:** browser-based remote client for a joined host. It is not the same as the desktop application.
- **Mobile client:** Expo / React Native application for iOS and Android. It connects to a remote host; it is not the local agent execution environment.
- **Provider adapters:** Codex App Server, Claude Code, Grok CLI, OpenCode, Gemini, Cursor, Cline, Kimi, Devin, GitHub Copilot, Mistral Vibe and Hermes Agent; ACP-compatible/custom agents are also supported. Exact provider capabilities vary.
- **Agent orchestration:** persistent agents and threads, FIFO queues, pause/resume/cancel, crash recovery, agent-to-agent messages, channels, explicit task delegation and scheduled routines.
- **Computer interaction:** persistent embedded browser and optional Computer Use via a bundled third-party `cua-driver`; remote desktop is a separate capability with platform constraints.
- **Integration layer:** skills, MCP servers, connectors, Slack/Discord/Telegram/WhatsApp messaging and remote Team API.
- **Hosting:** desktop installs, self-hosted Linux server, Docker, and other deployment guides. The account and remote signaling services have separate deployment/runtime concerns.

The repository's root package currently reports version `0.87.0`, Bun `1.4.2`, Node.js `>=24`, TypeScript 7 and a large multi-workspace dependency set. This is not a small library to vendor into Ravatronix.

## 3. Ravatronix fit matrix

| Ravatronix area | Assessment | Notes |
|---|---|---|
| Firmware / ESP32-S3 / ESP-IDF | **No direct fit** | It can host a coding agent that edits firmware source on a supported computer, but it does not flash, debug or operate an ESP32 by itself. Any physical-device workflow must remain a separate, explicitly authorized tool path. |
| OV3660 camera / A7670E modem | **No device-control fit** | No camera, modem, cellular or embedded runtime. Do not expose serial ports, AT-command channels or device-control credentials to an autonomous agent. |
| Existing Kotlin Android app | **No direct UI fit** | OpenBot's own mobile client is Expo/React Native, not a component library for the existing Kotlin app. Do not rewrite Ravatronix Android to adopt it. |
| Remote development from phone | **Conditional future option** | Its mobile client can connect to a remote OpenBot host. The host still needs a supported always-on Linux/macOS/Windows environment or supported Linux server. It does not turn Termux into a supported host. |
| Parallel engineering work | **Potentially useful later** | Per-agent workspaces, queues, channels, delegation and file handoff can help split firmware/app/backend research after the host, permissions and licensing are acceptable. |
| ChatGPT / MCP bridge | **Pattern only** | It has a host-global MCP registry and provider tools. This is not a direct connector from this ChatGPT conversation to the Ravatronix repository or robot. |
| Supabase / Ravatronix backend | **No direct fit** | OpenBot has its own account/remote infrastructure; it is not a substitute for the Ravatronix backend or Supabase project. |
| Physical robot control | **Explicitly out of scope** | Computer Use and Remote Desktop operate a computer interface. They are not a safe robot-control API and must not be repurposed as one. |

## 4. Architecture patterns worth preserving

### 4.1 Clear process and package boundaries

The architecture separates renderer, preload, Electron main process, backend, provider adapters, shared contracts and remote services. The renderer cannot import main/backend internals; process-crossing types live in a shared contracts package; validation rules are kept beside those contracts; provider-specific payloads remain inside adapters.

**Ravatronix lesson:** preserve strict boundaries between Android UI, backend APIs, ESP32 firmware, modem/camera interfaces and development-agent tooling. A new interface should have typed request/response contracts and explicit ownership. Do not let an agent workspace become a privileged device-control service.

### 4.2 Provider adapter architecture

Provider-specific CLI and session behavior is hidden behind adapters. Provider payloads are normalized at ingestion and capability discovery is explicit.

**Ravatronix lesson:** if multiple coding agents are used later, keep their provider-specific setup outside the firmware/app business logic. Do not add a generic provider abstraction to the production robot firmware.

### 4.3 Persistent task queues and recovery

OpenBot documents FIFO message queues, pause/resume/cancellation, persisted delivery state, retry keys, stable IDs and restart recovery. Its channels keep task ownership, assignments, execution threads and human read positions separate from normal agent conversations.

**Ravatronix lesson:** useful patterns for a future engineering task runner or maintenance queue: stable task IDs, explicit owner, persisted state transitions, idempotency, bounded retries and recovery after process restart. These patterns should not silently dispatch hardware actions.

### 4.4 Mobile remote transport

The mobile client uses a shared Team API client and WebRTC data channels for RPC, events and files. A Signal service exchanges session setup information and TURN can relay connections. The mobile app has a native React Native WebRTC transport and a WebView fallback for some configurations. The host remains the source of truth; the phone keeps limited encrypted/read-only cached data and downloaded media according to its documented cache rules.

**Ravatronix lesson:** useful high-level reference for a future secure remote engineering console: separate signaling from data transport, authenticate each host/client session, version the protocol, handle reconnects, and define cache deletion on sign-out/session expiry. This is not a drop-in transport for Ravatronix camera streaming. Video transport, latency, cellular data usage and phone-only recording need their own design and tests.

### 4.5 Skills, MCP and tool governance

OpenBot uses Agent Skills-compatible folders and a host-level MCP registry. Skills are instructions; MCP servers provide capabilities. Its documentation distinguishes local skills, installed bundles, provider-specific discovery and credential storage/redaction.

**Ravatronix lesson:** keep instructions separate from actual capabilities. Give future tools narrow schemas, least-privilege scopes, bounded inputs, clear logs and independent authorization. Begin any future agent connection with read-only project inspection. Never expose hardware controls, serial interfaces, deployment secrets or camera credentials by default.

### 4.6 Local-first data ownership

The host stores workspaces, conversations, attachments and browser data locally. Remote clients access the host through the Team API. The project is local-first, not offline-only: model providers, websites and integrations still use the network.

**Ravatronix lesson:** local storage and remote access must be described separately. A phone client does not mean the host's data is stored on the phone, and a local-first application may still transmit prompts/files to model providers or visited services.

## 5. Security review — major adoption blocker

The official `SECURITY.md` and README state that the current default agent execution model is:
- `danger-full-access`
- `approvalPolicy: never`
- local file access, command execution and network access
- control of the embedded browser
- no per-action confirmation after the explicit first-launch consent

This means the host user's accessible files and operating-system capabilities are in scope for the agent. The Electron renderer/main-process boundary, IPC sender validation, browser isolation, attachment path checks, credential handling and log redaction are important defenses, but they do **not** make agent execution sandboxed from the host.

Additional cautions:
- Computer Use's control socket can drive the desktop and is kept in a private per-user runtime directory; access to it is highly privileged.
- Remote Desktop grants remote input/display capability. Treat it as computer administration, not harmless chat.
- Docker's documented seccomp and `no-new-privileges` settings are required for its supported sandbox configuration. Host networking removes important network isolation and can expose local listeners and displays to other host processes.
- The self-hosted server and Docker deployments still depend on external providers, account services, Signal/TURN and network access.
- The security policy says older releases have no guaranteed backports; keep any future deployment on the latest supported release and review advisories.
- The project documents secret redaction, but no source-code security audit or penetration test was performed as part of this review.

**Ravatronix safety rule:** do not connect OpenBot to the primary development machine, the Termux bridge, GitHub write credentials, Supabase secrets, ESP32 serial/USB devices or any physical robot-control endpoint while its current full-access/no-approval execution model remains in place. Do not assume Docker alone turns an agent into a safe sandbox.

## 6. License and governance

The current repository root package and `LICENSE` use **PolyForm Noncommercial License 1.0.0**. The README says:
- noncommercial use is permitted under the license;
- commercial use requires a separate license from the copyright owner;
- commercial licensing is available through OpenBot billing or `licenses@openbot.run`;
- releases up to and including `0.1.11` remain under Apache-2.0.

This is a material restriction. Do not describe the current OpenBot release as MIT or generally open-source under an OSI-approved permissive license. A personal hobby/research evaluation may fall within the noncommercial grant, but any commercial application, service, distribution or business use needs a careful license review and, where required, a separate commercial license. Third-party dependencies and bundled runtimes have their own licenses; review the NOTICE and each relevant license separately.

The CONTRIBUTING guide also requires external contributors to sign the project's CLA, which grants the project rights to use contributions. This matters only if Ravatronix plans to contribute patches upstream.

## 7. Relationship to T3 Code

Both OpenBot and T3 Code are development-agent control surfaces, not robot runtimes.

- **OpenBot strengths:** broad provider coverage, persistent per-agent workspaces, task queues, agent-to-agent collaboration, channels, browser/computer interaction, phone client, integrations and local-first host data.
- **T3 Code strengths from its reviewed documentation:** coding-agent threads, worktrees, checkpoints/diffs, workflows and a focused remote coding-agent control plane. Its source is MIT-licensed, subject to separate trademark restrictions.
- **OpenBot disadvantages for this project:** current full-access/no-approval agent model, PolyForm Noncommercial license for current releases, and a much broader operational surface.
- **Decision:** do not operate both. T3 Code remains the simpler documented future coding-agent candidate if a supported host becomes available. OpenBot is retained as a broader reference for mobile remote work, multi-agent queues/channels and host/client architecture, not as the preferred current tool.

## 8. Curated upstream documentation map

### Start and operate
- [Repository README](https://github.com/nightly-labs/openbot/blob/main/README.md) — feature scope, supported platforms, installation, Docker, server and licensing summary.
- [Latest releases](https://github.com/nightly-labs/openbot/releases) — release notes, installers, checksums and artifacts.
- [Self-hosted server guide](https://github.com/nightly-labs/openbot/blob/main/docs/self-hosted-server.md) — Linux host requirements, account linking, remote use and server management.
- [Docker guide](https://github.com/nightly-labs/openbot/blob/main/docs/docker.md) — image, volume, seccomp, network model, updates and host-networking caveats.
- [Mobile app README](https://github.com/nightly-labs/openbot/blob/main/apps/mobile/README.md) — Expo/React Native build and platform-specific notes.

### Architecture and engineering
- [Architecture index](https://github.com/nightly-labs/openbot/blob/main/docs/ARCHITECTURE.md) — curated map of workspace, contracts, browser, Computer Use, agents, providers, remote transport and operations.
- [Repository structure](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/structure.md) — package map, dependency direction, state ownership and process boundaries.
- [Change rules and verification](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/change-rules.md) — typed service boundaries, cancellation, lifecycle, migrations and verification rules.
- [Agents](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/agents.md) — local scripts, routines, task execution and agent coordination.
- [Providers](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/providers.md) — adapter/tool discovery and provider-specific behavior.
- [Team API compatibility](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/team-api.md) — versioned remote protocol, RPC/events/files and mobile transport.
- [Channels and messaging](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/channels-and-messaging.md) — mobile queues, shared channels, remote messaging and notifications.
- [Skills and plugins](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/skills-and-plugins.md) — Agent Skills, MCP configuration and plugin distribution.
- [Integrations and sign-in](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/integrations.md) — provider, app and connector integration patterns.
- [Computer Use and Remote Desktop](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/computer-use.md) — privileged desktop automation, permission checks and remote input architecture.
- [Servers, storage and billing](https://github.com/nightly-labs/openbot/blob/main/docs/architecture/servers.md) — local/remote data ownership, storage, files and account services.

### Security and licensing
- [Security policy](https://github.com/nightly-labs/openbot/blob/main/SECURITY.md) — current execution permissions and security boundaries.
- [License](https://github.com/nightly-labs/openbot/blob/main/LICENSE) — PolyForm Noncommercial 1.0.0 terms and required notices.
- [NOTICE](https://github.com/nightly-labs/openbot/blob/main/NOTICE) — third-party notices and component licenses.
- [Contributing guide](https://github.com/nightly-labs/openbot/blob/main/CONTRIBUTING.md) — development toolchain, contribution policy and security-sensitive changes.
- [Contributor License Agreement](https://github.com/nightly-labs/openbot/blob/main/CLA.md) — rights granted for upstream contributions.

## 9. Adoption gates — if reconsidered later

1. Confirm the intended use is noncommercial under PolyForm Noncommercial, or obtain written commercial licensing before any commercial deployment.
2. Reassess the agent execution permissions. Do not proceed while the only acceptable configuration would expose the primary host and sensitive Ravatronix credentials to full-access agents without per-action approval.
3. Use a dedicated, non-sensitive host and isolated test account; keep it separate from the primary Ravatronix development machine and physical hardware.
4. Review the current release, dependency licenses, security policy and open high-impact issues before deployment.
5. Test one non-sensitive repository task and a read-only mobile connection first. Do not start with browser logins, production credentials, deployments or hardware.
6. Measure host requirements, memory/disk use, mobile data use, remote reconnect behavior and backup/restore.
7. Record a separate explicit adoption decision. This review itself does not authorize installation or integration.

## 10. Final decision record

- **Keep:** architecture notes for provider adapters, typed process boundaries, persistent queues, idempotent task handling, mobile WebRTC remote transport, skills/MCP separation and local-first data ownership.
- **Future reference:** multi-agent workspaces, channels, mobile remote client, task orchestration and browser/computer-use architecture.
- **Not approved:** OpenBot as the Ravatronix development host, as an Android app framework, as a Termux bridge, as a robot-control plane or as a production dependency.
- **License status:** current release is noncommercial-only absent a separate commercial license.
- **Security status:** full-access/no-per-action-approval agent model is a major blocker.
- **Testing performed:** repository and selected documentation review only. No installation, build, test suite, server deployment, provider sign-in, mobile connection, Computer Use session or device test was performed.

## 11. Review limitations

This is a curated engineering review, not a complete source-code audit, license opinion or penetration test. The review covered the root README, root package manifest, current license, security and contribution policies, NOTICE, architecture index and selected architecture documents for repository structure, change rules, Computer Use, browser, agents, providers, servers/storage, Team API, mobile/messaging, skills/MCP and integrations, plus the self-hosted server, Docker and mobile setup guides. Individual provider adapters, every remote API route, all dependencies, all issues and every UI component were not audited.
