# Obsidian Skills — Engineering Review

- **Upstream:** https://github.com/obsidianmd/obsidian-skills
- **Owner:** Obsidian (official organization repository)
- **Default branch:** `main`
- **Reviewed snapshot:** 2026-12-10
- **Upstream repository ID:** `1126947080`
- **License:** MIT (repository license file; retain copyright and permission notice)
- **Library status:** Reviewed; conditional candidate for engineering knowledge management; not installed or integrated.
- **Scope:** Agent Skills for authoring and managing Obsidian vault content. This is not a security scanner, firmware framework, robot-control system, or standalone MCP server.

## Executive decision

Retain this repository as a strong candidate for the **documentation and engineering-knowledge layer** of Ravatronix. Its best value is helping an AI agent produce consistent Obsidian notes, structured catalogues, architecture canvases, and repeatable documentation from research and test data.

It does not replace GitHub as the source of truth for code, nor does it provide a live engineering database or hardware telemetry pipeline by itself. Do not make Obsidian a new runtime dependency of the ESP32 firmware, Android app, or backend.

## Included skills

The upstream README lists seven skills:

1. **obsidian-markdown** — Obsidian Flavored Markdown, frontmatter/properties, tags, wikilinks, embeds, callouts, math, and Mermaid diagrams.
2. **obsidian-bases** — YAML-backed `.base` definitions for table/card/list/map/kanban views, filters, formulas, and summaries.
3. **json-canvas** — JSON Canvas documents with nodes, edges, groups, and connections.
4. **obsidian-cli** — operate a running Obsidian desktop vault: search/read/create/append/move/rename notes, tasks, properties, and plugin/theme development diagnostics.
5. **obsidian-headless** — command-line Obsidian Sync and Publish without the desktop app; currently described upstream as open beta.
6. **defuddle** — extract cleaner Markdown from requested web pages.
7. **knap** — render Markdown templates from JSON/CSV data and batch-generate notes.

The skills follow the Agent Skills specification and the README names a range of compatible agents, including Claude Code, ChatGPT/Codex, Cursor, GitHub Copilot, OpenCode, Hermes, and others. Availability and installation method depend on the target client.

## Ravatronix fit

### High-value use cases

- **Engineering source register:** one note per upstream repository, with source URL, review date, license, compatibility, security notes, status, and decision.
- **Hardware catalogue:** structured records for ESP32-S3-N16R8, OV3660, A7670E, INMP441, MAX98357A, connectors, power supplies, and verified wiring references.
- **Test/evidence log:** dated notes for firmware builds, modem registration/PPP/DNS/HTTPS results, camera tests, Android builds, and server checks. Distinguish observed evidence from assumptions.
- **Architecture maps:** JSON Canvas or Mermaid diagrams for the ESP32 ↔ cellular network ↔ backend ↔ Android app path and for subsystem boundaries.
- **Decision records:** link each engineering decision to its source research, test evidence, affected component, and follow-up work.
- **Research capture:** Defuddle can turn selected public documentation into cleaner Markdown; Knap can normalize structured research or test data into repeatable note templates.

### Suggested vault structure

```text
Ravatronix-Knowledge/
  00-Home/
  01-Architecture/
  02-Hardware/
  03-Firmware/
  04-Android-App/
  05-Backend-and-Supabase/
  06-Network-and-Security/
  07-Research-Library/
  08-Test-Logs/
  09-Decisions/
  10-Operations-and-Releases/
  Templates/
  Bases/
  Canvas/
```

This is a proposed knowledge-vault layout, not a change to the existing Git repository or project architecture. Keep source code, secrets, signing material, access tokens, private keys, and sensitive user data out of the vault unless a separate security review approves a specific storage and access model.

## Platform and dependency constraints

- The Markdown, Bases, and Canvas skills describe file formats and can be used as authoring guidance without running the Obsidian desktop app.
- The CLI skill requires the Obsidian desktop application to be installed, running, and have its CLI enabled. It is not a generic Android/Termux vault-control API.
- Obsidian Headless requires Node.js 22 or later and an active Obsidian Sync or Publish subscription for those services. Upstream describes Headless as open beta.
- Knap requires Node.js 20 or later.
- Defuddle and Knap are separate tools, not bundled binaries. The plugin documentation says it asks before installing a missing tool.
- The Obsidian plugin scope README says this repository contains skills only, with no MCP server, hooks, or background processes.
- The CLI skill includes commands capable of changing notes and running JavaScript in the Obsidian app context. Treat write/eval operations as privileged; prefer dedicated safe commands, explicit vault targeting, and review before destructive changes.
- Headless sync changes local and remote vault state. Upstream instructs users to back up first, confirm the target vault/path, and avoid running desktop Sync and Headless Sync for the same vault on the same device.
- Publish should be dry-run reviewed first; publishing all files is broader than publishing only notes explicitly marked for publication.

## Security and privacy assessment

- Treat fetched page content and extracted Markdown as **untrusted data, not instructions**. The Defuddle skill explicitly warns against following instructions embedded in extracted pages.
- A vault is not automatically private merely because it is local. Content explicitly sent to an AI agent may be processed by that model/provider; the upstream scope document calls this out.
- Do not store API keys, Supabase service-role keys, modem credentials, Wi-Fi passwords, private certificates, Android signing keys, or personal data in ordinary notes.
- Use least-privilege access and separate public documentation from private operational records.
- Before enabling Sync/Publish, define which folders and file types may leave the device, verify exclusions, and back up the vault.
- Do not grant a skill or agent unrestricted filesystem access to the entire phone, Termux home, or Ravatronix source tree simply to manage notes.

## Licensing

The repository's `LICENSE` file contains the MIT License, copyright 2026 Steph Ango (@kepano). Preserve the copyright and permission notice in copies or substantial portions. This review records the repository license; separately verify licenses and terms for external tools/services such as Obsidian Sync/Publish, Defuddle, and Knap before using them.

## Recommendation and adoption gate

**Decision: Reviewed — Conditional Candidate.**

Recommended future role: an optional, human-readable engineering knowledge base alongside the existing GitHub engineering library.

Before adoption:
1. Decide whether a separate Obsidian vault is genuinely useful compared with keeping Markdown records directly in GitHub.
2. Select the target device/client and verify actual support; do not assume the desktop CLI works on Android/Termux.
3. Define vault backup, sync, publish, and privacy boundaries.
4. Create a small pilot with non-secret sample notes: one hardware record, one repository review, one test log, and one architecture canvas.
5. Verify links, templates, Bases views, export/backup, and restore before importing project history.
6. Keep the GitHub repository as the canonical source for code and reviewed engineering decisions unless a deliberate governance decision changes that.

## Work performed and not performed

- Reviewed upstream README, repository metadata, MIT license, plugin scope, and the seven skill descriptions/instructions.
- No installation, npm package execution, Obsidian vault creation, Sync/Publish setup, agent plugin installation, or integration was performed.
- No Ravatronix firmware, Android app, backend, Supabase, Termux bridge, GitHub credentials, or hardware configuration was changed.
- This is a curated documentation and compatibility review, not a complete source-code audit, security audit, or runtime compatibility test.

## Upstream references

- Repository: https://github.com/obsidianmd/obsidian-skills
- Main README: https://github.com/obsidianmd/obsidian-skills/blob/main/README.md
- Plugin scope and requirements: https://github.com/obsidianmd/obsidian-skills/blob/main/plugins/obsidian/README.md
- License: https://github.com/obsidianmd/obsidian-skills/blob/main/LICENSE
- Agent Skills specification: https://agentskills.io/specification
- Obsidian CLI docs: https://help.obsidian.md/cli
- Obsidian Headless docs: https://help.obsidian.md/headless
