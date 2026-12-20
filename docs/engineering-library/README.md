# Ravatronix Engineering Library

This folder contains curated upstream references, engineering reviews, compatibility notes, and adoption decisions. The library records why a source may matter; it does not mean that a dependency has been approved, installed, or tested.

## Research records

| Record | Scope | Current status |
|---|---|---|
| [T3 Code](./t3-code.md) | Remote control plane for coding agents; architecture, security, MCP, worktrees, workflows and possible future use | Reviewed; retain as future development-tool candidate; no installation/integration |
| [Meta Astryx](./astryx.md) | React design system, design tokens, agent-ready CLI, templates, MCP interface and native-platform maturity | Reviewed; retain as design/agent-tooling reference; conditional future web-dashboard candidate; no adoption |
| [OpenBot — nightly-labs](./openbot-nightly-labs.md) | Local-first multi-agent desktop workspace, mobile remote client, task queues, browser/computer use, skills/MCP, security and licensing | Reviewed; retain as architecture reference only; full-access agent model and noncommercial license block adoption |
| [Awesome Sysadmin source review](./sysadmin-sources/awesome-sysadmin.md) | Infrastructure, deployment, configuration management, monitoring, CMDB, asset inventory and adjacent tools | Catalogue screened; selected tools conditionally recommended, no runtime dependency added |
| [Obsidian Skills](./obsidian-skills.md) | Obsidian/Agent Skills for engineering notes, structured catalogues, architecture canvases, research capture and test logs | Reviewed; conditional candidate for knowledge management; not installed/integrated |
| [llama.cpp](./llama-cpp.md) | Local quantized LLM/MLLM inference engine, Android/Kotlin binding, Termux, OpenAI-compatible server, hardware backends and security | Reviewed; high-value conditional candidate for future Android/host AI runtime; not suitable for ESP32 inference; not installed or tested |
| [Ente](./ente.md) | End-to-end encrypted media/document/authenticator platform, client-side key hierarchy, private sharing, Museum API, self-hosting and AGPL-3.0 considerations | Reviewed; retain as privacy/encrypted-storage architecture reference; adoption deferred; no integration |
| [nlohmann/json](./nlohmann-json.md) | Header-only C++ JSON parser/serializer, typed conversions, JSON Patch and binary formats; ESP-IDF memory/runtime fit and licensing | Reviewed; conditional C++ utility candidate; prefer ESP-IDF cJSON for current small firmware payloads; not imported or tested |
| [Jolt Physics](./jolt-physics.md) | Multithreaded C++ rigid-body physics, collision detection, constraints, vehicles, soft bodies, Android and desktop simulation | Reviewed; conditional desktop robot-simulation candidate; not an ESP32 firmware dependency; not imported or tested |
| [Windmill](./windmill.md) | Self-hosted code-first workflow engine, scripts/flows, PostgreSQL queue, worker groups, AI sessions/MCP, sandboxing and mixed licensing | Reviewed; conditional future server-automation candidate; not adopted, installed or tested |
| [Awesome Remote Job](./awesome-remote-job.md) | Curated remote-work knowledge, job-board directory, remote-first company links, distributed-team practices, collaboration tools and CC0 dedication | Reviewed; retain as remote-collaboration and career-literacy reference; not a runtime dependency |
| [Awesome Python](./awesome-python.md) | Curated Python frameworks, libraries, tools and resources across AI, APIs, testing, DevOps, media, security and host-side tooling | Reviewed; retain as a discovery index; review each package separately; no dependencies added |
| [Sniffnet](./sniffnet.md) | Rust desktop network-traffic monitor, packet/PCAP inspection, IPFIX collection, architecture, security/privacy and conditional workstation use around Ravatronix | Reviewed; conditional engineering-workstation diagnostics candidate; not an ESP32/Android dependency, not imported or tested |
| [Hardware-matched firmware research — batch 1](./hardware-matched-firmware-research-01.md) | ESP32-S3-N16R8/OV3660 camera firmware, A7670E/A7670SA modem examples, ESP-IDF PPPoS and compatibility/security triage | Reviewed discovery batch; high-value references retained; no firmware dependency imported or tested on Ravatronix |
| [Hardware-matched firmware research — batch 2](./hardware-matched-firmware-research-02.md) | Waveshare integrated ESP32-S3/A7670E/OV3660 platform, additional N16R8 camera projects, and upstream OV3660 driver issue analysis | Reviewed discovery batch; architecture and diagnostic references retained; no firmware changes or device tests |
| [Hardware-matched firmware research — batch 3](./hardware-matched-firmware-research-03.md) | OV3660 JPEG/PSRAM failure-mode distinctions, Espressif camera-driver issues, esp-video-components, and A7670E USB/serial PPP architecture | Reviewed diagnostic batch; conditional leads only; no firmware changes or device tests |
| [Global hardware/failure research — batch 4](./global-hardware-failure-research-04.md) | Worldwide OV3660/PSRAM-DMA reproduction leads, NiusCam verified camera policy, Espressif issue #775/#853, and SIMCom A7670 power-integrity specifications | Reviewed high-priority diagnostic references; no firmware or hardware changes |
| [OV3660 NO-SOI and A7670 power audit](./ov3660-no-soi-audit-2026-12-10.md) | Source-level comparison of Ravatronix camera config, esp32-camera v2.1.9 SOI/EOI paths, issue #775/#853, and A7670 power-bank shutdown possibilities | Reviewed source audit; NO-SOI narrowed to first DMA segment/frame-start path; root cause and carrier input rating still unverified |
| [A7670E production-driver source audit](../engineering/a7670e-driver-source-audit-2026-12-10.md) | Compare the production ESP-Modem/PPPoS supervisor on legacy feature branches with the isolated AT mock; branch divergence, UART/APN gates, behavioral-test gaps and safe integration sequence | Source reviewed; integration not approved; no production code or hardware configuration changed |

## Status vocabulary

- **Unreviewed:** discovered but not assessed.
- **Reviewed:** source documentation and project fit examined; not necessarily runtime-tested.
- **Conditional candidate:** may be useful if a specific requirement and environment are confirmed.
- **Approved:** explicit project decision to adopt within a defined scope.
- **Imported:** source or dependency added to the project repository.
- **Tested:** verified in a documented environment with recorded evidence.
- **Deferred / not applicable:** retained for reference but not part of the current milestone.

## Adoption rule

A library entry is not an implementation instruction. Before adopting any tool, confirm its current upstream state, license, platform compatibility, security model, operational cost, secrets handling, backup/recovery needs, and staging test. Preserve Ravatronix boundaries: firmware/device operations, Android app behavior, backend services, and development-agent tooling must not become implicitly coupled.
