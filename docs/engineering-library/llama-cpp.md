# llama.cpp — Local LLM Inference Engine Review

- **Upstream:** https://github.com/ggml-org/llama.cpp
- **Primary documentation:** [README](https://github.com/ggml-org/llama.cpp), [Android build guide](https://github.com/ggml-org/llama.cpp/blob/master/docs/android.md), [Build guide](https://github.com/ggml-org/llama.cpp/blob/master/docs/build.md), [Server documentation](https://github.com/ggml-org/llama.cpp/tree/master/tools/server), [Security policy](https://github.com/ggml-org/llama.cpp/blob/master/SECURITY.md), [License](https://github.com/ggml-org/llama.cpp/blob/master/LICENSE)
- **Review snapshot:** 2026-12-10
- **License:** MIT for the llama.cpp project code. Model weights and other downloaded assets have their own licenses and usage terms; do not assume the engine's MIT license covers them.
- **Ravatronix status:** **Reviewed — Conditional Candidate / architecture and implementation reference only.** Not approved as a current runtime dependency; not installed, built, benchmarked, or integrated.

## Executive assessment

llama.cpp is a mature, actively developed C/C++ inference engine built on ggml. Its purpose is to run large language models (LLMs) and multimodal language models (MLLMs) locally or in cloud-hosted environments, with support for CPU and multiple hardware acceleration backends. It supports quantized model formats and includes command-line tools, a C API, and an OpenAI-compatible HTTP server.

**Ravatronix relevance is high at the AI-runtime layer, but not at the ESP32 firmware layer.** It could become a local inference option for the Android app or a separate Linux host. It cannot realistically run on the current ESP32-S3-N16R8 board: the board's 8 MB PSRAM is far below the memory requirements of even very small contemporary language models, before runtime/context overhead. The ESP32 should remain a sensor, camera, audio and connectivity endpoint; inference belongs on a phone, laptop, or server.

## What the project provides

- **ggml / llama library:** low-level tensor and inference runtime, with a C API suitable for integration behind a stable application interface.
- **Quantization:** several low-bit quantization formats to reduce model memory and improve practical inference speed.
- **Hardware backends:** CPU implementations and optional accelerators including CUDA, HIP, Metal, Vulkan, SYCL, OpenCL and architecture-specific Arm optimizations. Actual support and performance depend on the target device, driver and build configuration.
- **CLI:** run prompts and interactive sessions without building an application UI.
- **llama-server:** HTTP server with OpenAI-compatible API endpoints, useful for connecting an application to a separately hosted inference process.
- **Multimodal support:** selected vision and other multimodal model families are supported; capabilities are model- and backend-dependent and should not be assumed universal.
- **Android path:** repository includes an Android Studio example under `examples/llama.android`, a Kotlin-facing binding/sample app, and a documented Termux build/run path.
- **Model format:** GGUF is the central model-file format used by the project.

## Ravatronix fit

### 1. Android app — strongest near-term fit

The Android example is unusually relevant to the existing Kotlin application direction:

- Android Studio can import `examples/llama.android`.
- The example reads GGUF metadata and loads a model from app-private storage.
- The `AiChat` facade exposes an inference engine, and generated tokens are collected as a Kotlin `Flow`.
- The repository also documents running the CLI inside Termux without root.

This provides a credible research path for an **optional on-device AI mode** in Ravatronix Android: the app can route a chat request either to the existing remote AI/backend path or to a local llama.cpp runtime. This should be a separate provider behind a common chat interface, not a rewrite of the app or a hard dependency.

The Android documentation describes portable `arm64-v8a` builds and optional Arm KleidiAI acceleration. Actual speed and usable model size depend on the phone's exact RAM, CPU features, thermal limits, Android version and model quantization. The current phone should be benchmarked with a small model and conservative context before any product decision. A model's file size is not its entire memory cost: inference context, KV cache, runtime buffers and the Android app all need memory too.

### 2. Separate laptop/server — strong future fit

A Linux host or capable laptop could run `llama-server` and expose a compatible API to the Ravatronix app/backend. This would allow the phone and ESP32 to remain clients while model execution happens on a more capable machine.

This is an architectural option, not a current deployment recommendation. It requires a defined host lifecycle, authentication, TLS, firewall policy, resource limits, model storage, monitoring and update process. A raw inference endpoint must never be exposed to the public internet or an untrusted network.

### 3. ESP32-S3 firmware — not a fit for inference

Do not attempt to port or embed llama.cpp into the ESP32-S3-N16R8 firmware. Its 8 MB PSRAM is orders of magnitude below what even small GGUF language models need. Keep the ESP32 responsible for deterministic device functions and send high-level AI requests to an Android or server-side runtime over an authenticated protocol.

The A7670E provides network transport; it does not add the RAM or compute required to execute an LLM.

### 4. Camera and voice

The project has multimodal capabilities, but these are not a drop-in replacement for the existing OV3660 capture pipeline, INMP441 microphone path, or MAX98357A audio output. Image/audio support varies by model and backend. Keep camera capture, media storage and audio input/output as independent Ravatronix services. Evaluate a vision-capable model only in a separate prototype, and do not assume the local runtime itself supplies speech recognition or natural-sounding speech output.

## Suggested Ravatronix architecture (future, not implemented)

```text
Ravatronix Android App
  └── Chat Provider Interface
       ├── Remote Provider ── Ravatronix Backend / approved cloud model
       └── Local Provider  ── llama.cpp Android binding
                              or authenticated llama-server on a separate host

ESP32-S3 + OV3660 + A7670E
  └── Device API / event channel ── Ravatronix Backend
                                    └── AI request routing (policy-controlled)
```

Recommended boundaries:

1. Keep the app's chat contract independent of any specific inference engine.
2. Add llama.cpp only as an optional provider after a device benchmark and user-visible model/resource controls.
3. Keep the ESP32 protocol deterministic; do not let model output directly trigger physical actions.
4. Any future device action must pass through a narrow, typed command API with authorization, validation, explicit safety limits and an auditable confirmation path.
5. Keep local model files and chat history in app-private storage unless the user explicitly chooses otherwise.
6. Do not send camera recordings to the inference host by default; preserve the current decision that video recordings are stored on the phone.

## Security and operational cautions

The upstream security policy explicitly warns about untrusted models and inputs, recommends isolation/sandboxing, and calls out privacy, network exposure and multi-tenant isolation. It specifically advises against using `llama-server` and the RPC backend in untrusted network environments. Treat this as a serious deployment constraint.

- Download model files only from a trusted publisher/source; verify published hashes when available.
- Review the model's own license and provenance separately from llama.cpp's MIT code license.
- Keep the inference process bound to loopback or a private, authenticated network; do not publish an unauthenticated endpoint.
- Use TLS for traffic crossing networks, plus authentication, authorization, rate limits and request-size limits.
- Do not load arbitrary user-supplied GGUF files into a privileged host process.
- Keep inference isolated from GitHub write credentials, Supabase service-role secrets, Android signing keys, modem credentials and device-control interfaces.
- Treat prompts, retrieved documents, images and model output as untrusted data. Prompt injection is not authorization.
- Do not connect model output directly to shell commands, MCP tools, firmware flashing, modem AT commands, camera configuration or motor controls.
- Maintain version pinning, update review, model checksums, resource limits and a rollback path.

The repository's security policy also lists prior memory-safety and server/RPC advisories. This is not a reason to reject the project, but it reinforces the need to track releases and avoid unnecessary network exposure.

## Benefits and limitations

| Area | Assessment |
|---|---|
| Local inference without a cloud API | Strong |
| Android/Kotlin integration path | Strong; example binding exists |
| Termux experimentation | Strong; documented |
| Separate Linux/laptop inference host | Strong |
| OpenAI-compatible API for app integration | Strong |
| Quantized models / CPU-only execution | Strong |
| ESP32-S3 inference | Not feasible for this board |
| Camera/audio end-to-end robot assistant | Partial; separate models and pipelines required |
| Security of a publicly exposed inference service | Not recommended |
| Production readiness for Ravatronix | Requires benchmark, hardening and lifecycle design |

## Recommended decision

**Retain as a high-value conditional candidate for the future Ravatronix AI layer.** It is more directly useful to our Android application than to the robot firmware. The first practical evaluation, when the AI milestone is scheduled, should be a contained Android/Termux benchmark using a trusted small GGUF model, recording peak RAM, generation speed, battery/thermal behavior, context size and app responsiveness. Compare that with a separate-host `llama-server` option before choosing a default.

Do not add llama.cpp to the firmware, do not make it mandatory for the app, and do not deploy an unauthenticated server.

## Review boundaries

This is a documentation- and compatibility-focused review of the upstream repository and its published guides, not a complete source-code audit, penetration test, legal opinion, or device benchmark. No source was vendored, no dependency was installed, no model was downloaded, no build was run, and no Ravatronix firmware, Android, backend, Supabase or Termux configuration was changed.
