# Meta Astryx — Engineering Library Review

**Upstream:** https://github.com/meta/astryx  
**Project:** Ravatronix  
**Review date:** 2026-12-09  
**Reviewed upstream snapshot:** `main` at `5d07749ad632a8a30cd8941fa1d12025e8b4add5`  
**Latest release observed:** `v0.7.22` (published 2026-12-09)  
**License:** MIT (source code)  
**Upstream status:** Beta  
**Review status:** Documentation, package-boundary, architecture and platform-fit review; no installation, build, runtime test, dependency import or integration performed.

## 1. Executive assessment

Astryx is Meta's open-source, agent-ready **React design system**. It combines typed UI components, design tokens, themes, page templates, component documentation and a CLI intended to give both developers and coding agents the same source of truth. The public README describes 150+ accessible components, dark mode and brand-level theming. The current repository includes Core, CLI, build tooling, themes, and separately scoped chart/rich-text/visualization packages.

**Ravatronix decision: retain as a design and developer-tool reference; do not adopt as a dependency in the current Android app.**

The current Ravatronix Android application is Kotlin/native. Astryx Core requires React 19+ and is designed for React applications. The separate `@astryxdesign/native` package is explicitly experimental and Canary-only; its README says Android and React Native bindings are not built yet, and that nothing in the package is supported for production apps. A separate React Native system proposal (`AST-112`) is marked draft and describes a future React Native app package; it explicitly excludes adding Astryx React Native screens to an existing native Android/iOS app (brownfield). That proposal is not evidence that the feature is available.

Astryx could become a candidate if Ravatronix later adds a distinct React-based web dashboard or web control panel. It is not a reason to rewrite the existing Kotlin app, nor a firmware, ESP32, camera, modem, networking or robot-control framework.

## 2. What Astryx contains

- **Core (`@astryxdesign/core`):** React UI components, hooks, layout, forms, navigation, dialogs, tables, chat-related components, and theme utilities. Core declares React 19+ as a peer requirement.
- **Themes (`@astryxdesign/theme-*`):** theme packages that supply design tokens, fonts and light/dark presentation. The repository includes Neutral, Butter, Chocolate, Matcha, Stone, Gothic and Y2K families.
- **CLI (`@astryxdesign/cli`):** project initialization, agent guidance, component/API lookup, page and block templates, docs search, theme creation/building, component swizzling and upgrade codemods.
- **Build (`@astryxdesign/build`):** optional integrations for StyleX source builds (Babel, PostCSS, Vite and framework integrations). A consumer can instead use the prebuilt CSS route documented by Core.
- **Additional packages:** chart and Vega/Vega-Lite integrations, plus experimental Lab components. The package catalogue marks charts and Vega as Canary-only.
- **Native experiment (`@astryxdesign/native`):** platform contracts, an action/node wire format, a TypeScript logic core and a SwiftUI implementation experiment. It is not a supported Android component library today.

The repository says it is Beta. The current package manifests observed during review report Core and CLI version `0.7.22`; the native experiment is `0.1.0`, private and Canary-only. Do not mix the native experiment's version or release channel with Core's stable package version.

## 3. Potential value for Ravatronix

| Area | Assessment | Reason |
|---|---|---|
| Existing Kotlin Android app | **Not applicable now** | React components cannot be imported into the existing native Kotlin UI. The native package is not production-ready and does not currently ship Android bindings. |
| Future React web dashboard | **Conditional candidate** | Core components, themes, page templates and responsive patterns could reduce UI implementation work if a React web frontend is deliberately chosen. |
| Android-native design guidance | **Reference only** | Accessibility, hierarchy, semantic tokens, state patterns, touch behavior and responsive layout principles can inform Compose/XML design without importing Astryx. |
| AI-assisted UI development | **Useful reference** | The CLI provides structured component docs, templates, a machine-readable manifest and agent guidance instead of asking an agent to invent APIs. |
| Termux bridge / ChatGPT integration | **Pattern only** | Astryx's CLI MCP server is a narrow interface for Astryx commands, not a general-purpose bridge to Ravatronix files, hardware or backend services. |
| ESP32 firmware / OV3660 / A7670E | **Not applicable** | No embedded, modem, camera or device-control functionality is provided. |
| Backend / Supabase | **Not applicable** | Astryx is a presentation and UI tooling system, not an API, database or authentication service. |

## 4. Design and accessibility practices worth retaining

These are useful as design references even if the Ravatronix Android app remains Kotlin:

1. **Semantic design tokens:** define roles such as text, surface, border, accent, status, spacing, radius and motion rather than scattering literal colors and dimensions across screens.
2. **Theme separation:** keep component behavior separate from visual theme values. This makes light/dark mode and future brand changes easier to maintain.
3. **Single source of truth:** keep the token vocabulary canonical and derive theme templates, documentation and non-CSS consumers from it rather than maintaining parallel token lists.
4. **Accessible states:** design focus, pressed, disabled, selected, validation and error states as part of each component's contract, not as late visual polish.
5. **Touch and keyboard behavior:** treat focus order, touch target size, keyboard appearance, sheets, menus and selection behavior as functional requirements. Astryx's current release notes include adaptive bottom-sheet behavior for coarse pointers and fixes to tab focus.
6. **Page patterns:** start from repeatable dashboard, settings, form, detail and table layouts, then compose project-specific screens.
7. **Component documentation:** document each component's purpose, props, defaults, composition examples, accessibility obligations and theme behavior.

For Ravatronix, translate these principles into native Android design specifications only when working on the corresponding Kotlin screen. Do not copy React code into the Android project.

## 5. Agent-ready CLI and MCP — useful architecture patterns

Astryx's CLI has two especially useful ideas:

- **Structured capability manifest:** `astryx manifest --json` exposes commands, arguments, options and response types in a machine-readable shape. The manifest is derived from the same command definitions and documentation as the CLI, with tests intended to detect drift. This is better than asking an agent to scrape human-oriented `--help` output.
- **MCP adapter:** `astryx mcp` exposes CLI commands that support JSON responses as MCP tools over standard input/output. Tool names and inputs are derived from the manifest; each call invokes the same CLI command and returns its JSON output. The `--docs-only` mode narrows the available tool set to documentation-reading commands.

Possible future Ravatronix lessons (not implementation decisions):
- Keep any future tool interface generated from a typed, versioned command registry.
- Separate read-only inspection tools from tools that mutate files or affect services.
- Give every tool an explicit input schema, bounded scope and predictable result envelope.
- Keep protocol output separate from logs; support cancellation and clear error results.
- Start a future ChatGPT/agent bridge with read-only project status and documentation tools. Require explicit human approval for writes, deployments, firmware flashing, modem configuration or any physical-device action.

Astryx's MCP server is for Astryx's own CLI. It does not expose a general-purpose MCP endpoint for a user's repository or robot.

## 6. Important compatibility and operational cautions

- **React version:** Core requires React 19 or later. A future web frontend must verify its React/framework version and peer dependencies before adoption.
- **Native Android:** the current native experiment is not a production Android solution. `packages/native/README.md` says Android and React Native bindings are not built yet; package metadata deliberately prevents stable publication.
- **Brownfield limitation:** the draft React Native foundation spec says adding Astryx React Native screens to an existing native app is out of scope. This directly limits relevance to the current Kotlin app.
- **Beta maturity:** verify the exact package release, migration notes, browser support, component maturity and accessibility behavior before any future adoption.
- **Latest release support:** the upstream security policy says only the latest released version of each `@astryxdesign/*` package receives security updates. A future adopter needs a dependency-update process.
- **Browser caveat:** the v0.7.22 release notes report a known page-freeze issue on Chrome 133 for Android when certain menus, popovers, select lists or tooltips flip to fit the viewport; the notes say it is not seen on Chrome 145 or 158 and a fix is in progress. This is relevant to any future mobile-browser dashboard test matrix.
- **Build complexity:** the monorepo is a large pnpm workspace with StyleX, TypeScript, Vitest, Playwright and multiple package build pipelines. Do not clone or build the entire monorepo merely to borrow its design principles.
- **License and branding:** the repository is MIT-licensed. Treat the source license separately from Meta/Astryx names, logos, icons and trade dress; do not present a Ravatronix interface as an official Meta product.

## 7. Curated upstream documentation to preserve

### Start here
- [Repository README](https://github.com/meta/astryx/blob/main/README.md) — project scope, installation requirements, features and official entry points.
- [Official documentation site](https://astryx.atmeta.com/) — consumer-facing component and design-system documentation.
- [Live Storybook](https://astryx.atmeta.com/storybook/) — interactive component examples and theme comparisons.
- [Core package README](https://github.com/meta/astryx/blob/main/packages/core/README.md) — React requirements, setup, CSS import order, theme provider, framework integration and CLI usage.

### Architecture and design
- [Theme token architecture](https://github.com/meta/astryx/blob/main/docs/architecture/theme-tokens.md) — semantic token ownership, theme consistency and CSS/non-CSS token resolution.
- [Theme package source](https://github.com/meta/astryx/tree/main/packages/themes) — examples of theme packaging and token overrides.
- [Core component exports](https://github.com/meta/astryx/blob/main/packages/core/src/index.ts) — actual public component surface; use this instead of relying on third-party component-count claims.
- [Native experiment README](https://github.com/meta/astryx/blob/main/packages/native/README.md) — platform matrix, current implementation boundary, generated contracts and explicit experimental status.
- [React Native foundation proposal AST-112](https://github.com/meta/astryx/blob/main/docs/specs/AST-112-react-native-foundation/spec.md) — draft proposal only; not an adoption guide or proof of shipped support.

### Agent and CLI tooling
- [Agent instructions](https://github.com/meta/astryx/blob/main/AGENTS.md) — how coding agents are expected to discover docs, inspect relevant specs and verify changes.
- [CLI docs authoring guide](https://github.com/meta/astryx/blob/main/packages/cli/assets/docs/README.md) — how component and topic docs feed the CLI, JSON API, agent guidance and doc site.
- [MCP server specification AST-121](https://github.com/meta/astryx/blob/main/docs/specs/AST-121-mcp-server/spec.md) — accepted contract for Astryx's stdio MCP interface.
- [MCP command documentation](https://github.com/meta/astryx/blob/main/packages/cli/clients/cli/commands/mcp.doc.mjs) — practical description of tool exposure, inputs and `--docs-only`.
- [MCP server implementation](https://github.com/meta/astryx/blob/main/packages/cli/clients/cli/lib/mcp-server.mjs) — JSON-RPC transport, child-process invocation, cancellation and output handling.
- [Machine-readable manifest implementation](https://github.com/meta/astryx/blob/main/packages/cli/clients/cli/lib/manifest.mjs) — command introspection and manifest drift rationale.

### Governance and safety
- [Security policy](https://github.com/meta/astryx/blob/main/SECURITY.md) — vulnerability disclosure and supported package versions.
- [Contributing guide](https://github.com/meta/astryx/blob/main/CONTRIBUTING.md) — pinned toolchain and local development workflow.
- [MIT license](https://github.com/meta/astryx/blob/main/LICENSE) — source licensing.

## 8. Adoption gates if a future web dashboard is approved

Before adding Astryx to a Ravatronix web frontend:
1. Confirm that a React web dashboard is an approved product surface; do not create one just to use this library.
2. Confirm React 19+ and supported browser/framework compatibility.
3. Select a pinned, non-Canary release and review its changelog, security advisories and peer dependencies.
4. Prototype only a small screen (for example, modem status or camera controls) in an isolated branch.
5. Verify keyboard navigation, screen-reader semantics, RTL/Persian layout, light/dark mode, touch behavior, responsive behavior and browser compatibility.
6. Measure bundle size and loading behavior on a modest phone and constrained cellular connection.
7. Keep API/device authorization and camera/video storage decisions in the Ravatronix app/backend architecture. UI components must not become an authorization boundary.
8. Record a separate explicit adoption decision before adding packages or migrating screens.

## 9. Final decision record

- **Keep:** curated documentation links, design-token and accessibility practices, page-pattern ideas, structured CLI manifest, and narrow MCP interface pattern.
- **Conditional future candidate:** Astryx Core and CLI only for a separately approved React 19+ web dashboard.
- **Deferred:** native Android/React Native package; experimental and not ready for the existing Kotlin app.
- **Do not adopt for current milestone:** no Astryx dependency, no UI rewrite, no MCP server connection, no Termux bridge modification, no Supabase/backend changes, and no firmware/device-control integration.
- **Testing performed:** source and documentation review only. No package installation, build, test suite, device test or runtime compatibility test was performed.

## 10. Review limitations

This is a curated engineering review, not a full source-code security audit or an exhaustive audit of every component. It covers the root README, package manifests, Core entry point and setup guide, agent guidance, CLI documentation architecture, MCP/manifest implementation and specifications, theme-token architecture, security policy, contribution guide, native package README and selected release notes. Individual component behavior still requires checking its current docs, tests and runtime before use.
