# Windmill — workflow orchestration, internal apps and AI-agent execution

- Upstream: https://github.com/windmill-labs/windmill
- Documentation: https://www.windmill.dev/docs/intro/
- Review snapshot: 2026-12-10
- Upstream default branch: `main`
- Upstream README blob SHA inspected: `b7505151d3c748be012b5d7ec541df9bd484a035`
- Upstream repository ID: `488804911`
- Decision: **Reviewed — conditional future server-automation candidate; not adopted, installed, or tested.**

## Executive assessment

Windmill is a self-hostable, code-first workflow platform. It runs scripts and multi-step flows, turns typed script parameters into generated UIs and HTTP endpoints, and supports schedules, webhooks, HTTP routes, event triggers, data processing, AI-agent workflows, and MCP access. It is a server-side orchestration/control-plane product, not an embedded robotics framework, device firmware, Android library, or replacement for Ravatronix's existing application/backend boundaries.

For Ravatronix, the credible future use is a separate server-side automation layer for non-real-time operational tasks: scheduled health checks, notification routing, maintenance/report jobs, controlled data synchronization, and human-approved administrative workflows. Its worker groups and workspace boundaries could separate development and production workloads. This is useful architecture to retain, but it does not justify adding another platform during the current modem/camera/app milestone.

## What it provides

- **Execution model:** scripts in Python, TypeScript/JavaScript (Bun by default; Deno on full images), Go, Bash, SQL and several additional runtimes. Scripts become callable jobs with typed inputs, logs and structured outputs.
- **Orchestration:** flows composed from individual jobs, code/YAML/visual flow authoring, schedules, webhooks, HTTP routes, WebSockets and supported event triggers. Approval/wait steps can pause a workflow without holding a worker.
- **Interfaces:** auto-generated forms and endpoints, full-code React/Svelte apps, CLI, VS Code integration, Git synchronization, and an MCP server for coding agents and AI clients.
- **Data:** PostgreSQL-backed workspace state and job queue; workspace data tables; integrations for external databases and object storage; DuckDB/DuckLake and data pipelines (some features are marked alpha).
- **Architecture:** stateless Rust API servers and workers pull jobs from a PostgreSQL queue. Worker groups can be tagged and placed behind different network boundaries. Remote agent workers use the API layer rather than direct database access.
- **AI workflow:** browser AI sessions can create scripts/flows/apps in a workspace fork, preview and diff changes, and use roles, folder-scoped resources/MCP servers, protection rulesets and promotion workflows.

These capabilities are most relevant to server operations and developer tooling, not to the ESP32's real-time control loop.

## Ravatronix fit

### Potential future uses

1. **Operational automation:** periodic server checks, service-status aggregation, report generation and notifications.
2. **Backend job orchestration:** slow or asynchronous work that should not run inside the Android app request lifecycle or the ESP32 firmware.
3. **Human-reviewed administration:** workflows that prepare a change, wait for an explicit approval, then execute a narrowly scoped server-side action.
4. **Development operations:** controlled scripts for repository/report maintenance, release checks or staging workflows, if a later deployment need warrants a dedicated orchestrator.
5. **Integration gateway:** selected third-party APIs and event sources can be connected through resources and triggers, subject to strict credentials and permission design.

### What it should not do

- Do not put Windmill on the ESP32-S3-N16R8, in the Android app, or in the modem/camera firmware path.
- Do not use it as a substitute for Supabase without a separate backend architecture decision. Windmill itself depends on PostgreSQL and adds its own API/worker lifecycle; it is not simply a drop-in Supabase replacement.
- Do not put live camera streaming, latency-sensitive commands, motor control, modem AT command access, or emergency device behavior behind asynchronous workflow jobs.
- Do not make the robot depend on Windmill being online for safe local operation.
- Do not introduce it merely to gain another dashboard or agent interface while the current Ravatronix server/app work is still being completed.

### Fit against current constraints

A self-hosted deployment is a multi-service server workload, not something suited to the user's Android phone/Termux bridge as a production host. Upstream's own sizing guidance is approximately one worker per vCPU and 1–2 GB RAM, before accounting for API servers, PostgreSQL, storage, backups and monitoring. A modest VPS or existing Linux host would be a more realistic pilot environment, but only if a concrete automation requirement emerges.

## Security and operations review

Windmill executes user-authored code. Treat it as a privileged automation platform, not as a harmless visual workflow editor.

- **Sandboxing is configuration-sensitive:** the security documentation says NSJAIL is disabled by default. It provides filesystem isolation, optional network isolation and resource limits when correctly enabled and available. PID namespace isolation protects worker process memory/environment from jobs but does not provide the same filesystem/network/resource isolation.
- **Do not assume the word “sandbox” means every job is fully isolated.** Confirm the active isolation mode on every worker group and verify the actual container/runtime configuration. The documented Docker Compose configuration uses privileged mode for its default PID-namespace setup; that is an operational security trade-off that must be understood before deployment.
- **Network access matters:** worker jobs may need access to databases, APIs, package registries and other services. Use dedicated worker groups and network policy so a development job cannot reach production systems. Enable network isolation for untrusted jobs where the supported execution mode permits it.
- **Secrets:** Windmill stores workspace variables/resources with per-workspace encryption keys, but secrets still become available to scripts that have permission to read them. Give each script only the resources it needs; do not put broad Supabase service-role credentials, GitHub write tokens, modem credentials, signing keys or unrelated secrets into a general-purpose workspace.
- **MCP is an execution interface:** an agent allowed to run scripts or manage resources/jobs can indirectly exercise the permissions of those scripts and resources. Begin with read-only, low-impact capabilities; separate workspaces/folders and credentials; require review/approval for changes; log and audit operations.
- **Production basics:** private network exposure, TLS, strong authentication, least-privilege users/tokens, encrypted PostgreSQL backups, restore tests, worker patching, resource limits, job timeouts, audit/log retention and incident recovery are required. Self-hosting does not remove operations responsibility.
- **Supply chain:** imported Hub scripts/resources and third-party packages are executable dependencies. Review their source, pin versions where possible, and test in a restricted environment before production use.

The security review is based on upstream documentation, not a penetration test or an audit of every source file.

## Licensing and project governance

The repository has mixed licensing:

- Most backend/frontend source is AGPL-3.0, with some enterprise-gated portions under proprietary/commercial terms.
- Python, Deno, Go and PowerShell clients, plus OpenAPI/OpenFlow specifications, are Apache-2.0 according to the repository license file.
- The hosted Community Edition binaries/images include proprietary, non-public code/features under Windmill's separate Community Edition terms. The repository states that internal use and use of its APIs as-is are permitted without a commercial license, while selling/reselling/managed-service use, modification/wrapping, or exposing it as a feature of another product can require a commercial license.
- Do not assume that “open source” means every distribution, feature, embedding or resale model has identical permissions. Re-check the exact files, image, feature flags and intended deployment model before adoption; obtain legal advice for commercial distribution questions.

Upstream also currently says it is not seeking general outside code contributions, while accepting small, trivially verified fixes and bug reports/feature requests.

## Adoption decision

**Status: Reviewed — conditional future server-automation candidate.**

Keep Windmill in the engineering library as an architectural option, not as an approved dependency. Revisit only when Ravatronix has a concrete need for a durable server-side workflow engine beyond the existing backend. If that happens, run a small staging pilot with non-production data and no physical-device credentials. Define the job inventory, API boundaries, worker network policy, isolation mode, secret scope, human approval points, backup/restore procedure, operational cost and licensing model before connecting it to any real project service.

No Windmill instance was deployed; no Docker/Kubernetes services were started; no scripts, MCP servers, Hub resources or credentials were installed; no repository source was vendored; and no Ravatronix firmware, Android app, backend, Supabase project, Termux bridge or hardware was changed.

## Primary upstream references

- Repository and overview: https://github.com/windmill-labs/windmill
- Repository license: https://github.com/windmill-labs/windmill/blob/main/LICENSE
- AGPL source license: https://github.com/windmill-labs/windmill/blob/main/LICENSE-AGPL
- Apache client/spec license: https://github.com/windmill-labs/windmill/blob/main/LICENSE-APACHE
- Security and process isolation: https://www.windmill.dev/docs/advanced/security_isolation
- Self-hosting: https://www.windmill.dev/docs/advanced/self_host
- Worker groups: https://www.windmill.dev/docs/core_concepts/worker_groups
- MCP: https://www.windmill.dev/docs/core_concepts/mcp
- Workflows as code: https://www.windmill.dev/docs/core_concepts/workflows_as_code
- AI guardrails: https://www.windmill.dev/docs/advanced/ai_guardrails
- Contributor policy: https://github.com/windmill-labs/windmill/blob/main/CONTRIBUTING.md
