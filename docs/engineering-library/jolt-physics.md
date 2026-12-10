# Jolt Physics — rigid-body simulation and collision detection

- Upstream: https://github.com/jrouwe/JoltPhysics
- Documentation: https://jrouwe.github.io/JoltPhysics/
- License: MIT (upstream `LICENSE`)
- Reviewed snapshot: 2026-12-10
- Upstream branch reviewed: `master`
- Ravatronix status: **Reviewed — Conditional Candidate for desktop simulation; not imported, built, or tested.**

## Executive assessment

Jolt is a modern, multithread-friendly C++ physics engine focused on rigid-body dynamics and collision detection. It also provides constraints, vehicle simulation, character controllers, soft bodies, sensors, ray/shape queries, and optional GPU-based strand/hair simulation. It is designed primarily for games and VR, and its own README cautions that real-world behavior is approximated.

For Ravatronix, its strongest potential use is an **offline desktop/laptop simulation sandbox**: represent a simplified robot chassis, wheels, joints, floor, ramps, and obstacles; test collision geometry and high-level motion logic before trying behavior on the physical robot. This is a useful future engineering tool, not a dependency for the current firmware milestone.

## What it provides

- Rigid bodies with static, dynamic, and kinematic motion types.
- Collision shapes including boxes, spheres, capsules, convex hulls, triangle meshes, and height fields.
- Constraints such as fixed, point, distance/spring, hinge, slider, gear, pulley, and 6-DOF.
- Constraint motors, ray casts, shape queries, broadphase/narrowphase collision detection, and trigger sensors.
- Wheeled and tracked vehicle systems.
- Soft-body simulation and optional GPU compute features.
- Multithread-aware access patterns, samples, unit tests, performance tests, and a viewer for recorded debug-renderer output.
- C++17 implementation with only the standard template library as a required dependency; upstream states that it does not use RTTI or C++ exceptions.

## Ravatronix relevance

| Area | Assessment |
|---|---|
| Desktop/laptop robot simulator | **Good conditional fit.** Could simulate chassis geometry, wheel contact, obstacles, ramps, tipping tendencies, and simplified joint/constraint behavior. A visualization layer and a Ravatronix-specific robot model/controller would still need to be built. |
| Two-wheel drive platform | **Potentially useful.** A simplified differential-drive chassis can be represented with rigid bodies and constraints. The simulator still needs calibrated wheel radius, wheel spacing, mass distribution, friction, motor response, and control logic. |
| Real motor/control validation | **Limited.** Jolt is a game/VR physics engine, not a motor-electronics or control-system verification package. It does not model the actual DC motor, gearbox backlash, battery sag, driver current limits, encoder noise, or embedded timing automatically. |
| ESP32-S3 firmware | **Not recommended for the current target.** The upstream supported-platform list does not include ESP-IDF/ESP32 embedded targets; the project requires C++17 and is designed around richer desktop/mobile CPU environments. A custom embedded port would be a separate engineering project and is not justified for the current board. |
| Android app | Native Android is listed as supported, and upstream documents an Android Studio build path for native tests, performance tests, and samples. However, that does not make it a ready-made Kotlin/Compose component. A JNI or maintained binding layer and an appropriate rendering/UX layer would be needed. |
| Camera / cellular / Supabase | No direct relevance to OV3660 capture, A7670E/PPP, streaming, or backend services. |
| Robot safety | Simulation can help find obvious geometry and collision issues, but it cannot certify real-world safety. Real hardware still requires supervised, low-risk testing and independent electrical/mechanical safeguards. |

## Platform and build considerations

The upstream README lists Windows, Linux, FreeBSD, Android, macOS, iOS, MSYS2 MinGW64, and WebAssembly (through a separate project). It documents Visual Studio 2022+, Clang 16+, or GCC 12+, and C++17. Android instructions use the `Build/Android` project in Android Studio; the sample renderer uses Vulkan and has its own SDK requirements.

The current Ravatronix firmware baseline is ESP-IDF 5.3.2 on ESP32-S3-N16R8. The absence of ESP-IDF/ESP32 from the upstream supported-platform list is a significant compatibility gap. Do not infer that a successful Linux or Android build means it will compile, fit, or behave correctly on ESP32-S3.

For a first future desktop prototype, prefer a native Linux/Windows build on a development computer. Keep the physics simulator in a separate tool/repository or clearly isolated optional module; do not make firmware or the Android app depend on it.

## Accuracy, determinism, and validation limits

Jolt states that it aims to simulate rigid-body behavior but makes approximations, and recommends it mainly for games and VR. Its deterministic-simulation feature has documented limits; cross-platform determinism is an explicit build option rather than an unconditional guarantee.

For Ravatronix:
1. Treat simulation as a qualitative engineering aid, not a substitute for measured physical parameters.
2. Start with a simple chassis and floor, then add wheels/constraints and a small set of obstacles.
3. Compare predicted motion against supervised, low-risk real-world measurements before trusting any result.
4. Record model assumptions, units, timestep, solver settings, friction values, and platform/build configuration.
5. Keep simulation output advisory. Never let an unvalidated simulation result directly trigger physical motion or bypass firmware safety limits.

## Security and integration boundaries

- Treat imported robot models, scene files, scripts, and external simulation inputs as untrusted.
- Keep the simulator isolated from production credentials, Supabase secrets, GitHub write tokens, Termux bridge access, and ESP32 serial/control endpoints.
- Do not connect the simulation's command or event stream directly to live motor control.
- Use explicit typed interfaces and offline test fixtures if simulation results are later exchanged with Ravatronix software.
- A simulation pass does not prove that the real robot is safe, stable, or mechanically sound.

## Licensing and maintenance

The repository publishes an MIT license. Preserve the copyright and permission notice when redistributing copies or substantial portions. Upstream documentation and supported-platform/build guidance should be checked again before selecting a pinned revision. The project also uses a Contributor Agreement for non-trivial upstream contributions; that is separate from the MIT use license.

## Decision

**Retain as a conditional desktop simulation candidate and architecture reference.** It may become useful when Ravatronix reaches a dedicated robot-modeling/simulation phase and a development computer is available. It is not part of the current ESP32-S3 firmware, Android app, modem/camera, or backend milestone.

No source was vendored, dependency added, build performed, benchmark run, robot model created, or physical device connected. No claim of ESP32 compatibility or real-world model accuracy is made.

## Upstream references

- Repository and feature overview: https://github.com/jrouwe/JoltPhysics
- MIT license: https://github.com/jrouwe/JoltPhysics/blob/master/LICENSE
- Build and platform instructions: https://github.com/jrouwe/JoltPhysics/blob/master/Build/README.md
- Architecture documentation: https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md
- Samples: https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Samples.md
- API and architecture documentation: https://jrouwe.github.io/JoltPhysics/
- Android build instructions: https://github.com/jrouwe/JoltPhysics/blob/master/Build/README.md#android
