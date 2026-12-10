# Ente — End-to-End Encrypted Storage Platform Review

- **Upstream:** https://github.com/ente/ente
- **Review snapshot:** 2026-12-10
- **Repository:** monorepo for Ente Photos, Ente Auth, Ente Locker, client applications and the Museum API server.
- **License:** AGPL-3.0 at repository root. Check the exact license and notices for every component and dependency before copying or linking code. This review is not legal advice.
- **Ravatronix status:** **Reviewed — Conditional Candidate / privacy and encrypted-storage architecture reference.** Not approved as a dependency or replacement backend; not installed, built, deployed, or integrated.

## Executive assessment

Ente is a substantial open-source, end-to-end encrypted (E2EE) data platform. Its monorepo contains mobile, web and desktop clients, a Go backend called Museum, and products for photo storage/sharing, authenticator tokens and private document storage.

The project is relevant to Ravatronix mainly as a **reference for privacy-preserving media storage, client-side encryption, key management, secure sharing and backup architecture**. It is not a ready-made camera streaming SDK, robot-control platform, or drop-in replacement for the existing Ravatronix Android app or Supabase work.

The key product constraint is important: Ravatronix currently intends to keep video recordings on the phone only. Ente Photos is primarily a cloud photo/video library with encrypted uploads and synchronization. Therefore, adopting it wholesale would introduce storage, account, server and operational complexity that the current Ravatronix milestone does not need.

## Repository scope

The upstream README describes these products:

- **Ente Photos:** cross-platform photo/video library, encrypted cloud storage, background uploads, albums, private sharing, collaborative albums, face detection and semantic search.
- **Ente Auth:** end-to-end encrypted authenticator data and cross-platform clients.
- **Ente Locker:** encrypted document and credential storage.
- **Museum:** shared Go API server for Ente products, with encrypted data storage and account/service housekeeping.
- **Clients:** Android, iOS, F-Droid, web, Linux, macOS and Windows, with supporting CLI and infrastructure code.

This is a broad product monorepo, not a small reusable library. Its client implementation is substantially Flutter-oriented; it should not be assumed to provide ready-to-import Kotlin/Jetpack Compose components for the existing Ravatronix Android project.

## Architecture and security concepts worth learning

### 1. Client-side encryption and key hierarchy

The published architecture describes a hierarchy including:

- A client-generated master key.
- A password-derived key-encryption key.
- Collection keys for folders/albums.
- Per-file keys for individual files and associated metadata.
- Public/private key pairs for sharing.
- A recovery key for account recovery.

The design encrypts file contents and associated metadata on the client before upload. File keys are wrapped by collection keys, which are in turn protected by the master key. Sharing works by encrypting a collection key for the recipient's public key.

The documented primitives include Argon2id/Argon2 v1.3 for password-based key derivation, libsodium secret-box and secret-stream APIs for authenticated encryption, X25519-based public-key operations, XSalsa20/XChaCha20 and Poly1305.

**Ravatronix value:** this is a useful reference if the project later needs private cloud backup or sharing of camera media while preventing the server from reading media content. It should not be copied piecemeal: key lifecycle, device enrollment, recovery, rotation, sharing, metadata, and failure handling must be designed as one coherent system.

### 2. Server as a data-agnostic coordinator

Museum is a Go API server used by Photos and Auth. Its documented role includes authentication and API mediation, account/service operations, and replication triggers. The server stores encrypted objects and metadata rather than needing plaintext access to the user's media.

This separation is a useful architectural pattern: clients own encryption/decryption, while the backend coordinates authorization and storage.

**Ravatronix value:** retain the boundary between the device/app, API server and object storage. Do not let a media-storage service become coupled to ESP32 firmware or device-control commands.

### 3. Self-hosted deployment

The repository provides a Docker Compose quickstart using:

- Museum API server
- Web application
- PostgreSQL
- MinIO-compatible object storage

The documented quickstart exposes local service ports and generates instance credentials. The upstream documentation explicitly describes the quickstart as a sample starting point, not a production-ready deployment recipe. For serious use it recommends understanding the components, considering external S3-compatible storage and a separate database, and maintaining a plaintext backup until the backup strategy is proven.

The server documentation also cautions that self-hosting support is limited and that the deployment may not yet be sufficiently flexible or fully documented for every operator.

**Ravatronix value:** useful as a reference architecture for a future encrypted media archive, but not a reason to add another server stack while the existing Supabase/backend direction is still being established.

## Fit against Ravatronix

| Ravatronix area | Relevance | Assessment |
|---|---|---|
| Android app (Kotlin) | Medium | Useful architecture and UX reference; upstream client is not a drop-in Kotlin module |
| OV3660 camera capture | Low | Ente is not a camera driver or live camera transport |
| Live remote viewing | Low | Ente Photos is a media library/sync product, not a real-time low-latency video-streaming solution |
| Video recording stored only on phone | Low–medium | Its local media handling may offer ideas, but cloud upload/sync conflicts with the current storage decision unless explicitly optional |
| Future encrypted cloud backup | High | Strong reference for client-side encryption, key management, sharing and encrypted object storage |
| Supabase/backend | Medium | Museum demonstrates a different Go/Postgres/object-storage architecture; wholesale replacement would be a major scope change |
| Cellular A7670E / ESP32 firmware | None | Not a modem, embedded, or firmware framework |
| AI / llama.cpp | None | No local inference runtime; separate concern |

## Recommended Ravatronix use

1. **Keep the current phone-only video-storage decision.** Do not add automatic Ente uploads or background cloud synchronization to the current milestone.
2. **Retain the E2EE architecture as a future design reference** if encrypted off-device backup or private media sharing becomes a real requirement.
3. **Keep media storage separate from device control.** The media layer must not gain access to modem AT commands, firmware flashing, camera configuration or motor-control interfaces.
4. **Do not replace Supabase with Museum at this stage.** First stabilize the current backend responsibilities and data model. A second backend would add account, database, object-storage, deployment, backup and maintenance overhead.
5. **Do not embed the Ente Photos app wholesale** in Ravatronix. Its product scope and client architecture are much broader than the need, and the Flutter implementation is not a direct Kotlin library.
6. If a future encrypted archive is approved, evaluate a small isolated proof of concept with test media and non-production credentials before making an architectural commitment.

## Licensing and security considerations

- The repository root declares **GNU Affero General Public License v3.0 (AGPL-3.0)**. Network deployment of a modified AGPL-covered program can trigger source-offer obligations to users interacting with it over a network. Review the exact applicable files, dependencies, and obligations before copying, modifying, linking, or operating code as part of a Ravatronix service.
- A repository-wide license label does not automatically settle the license of every bundled third-party asset or dependency. Preserve notices and inspect component-level licenses.
- The upstream README reports external security and cryptography audits by Cure53, Symbolic Software and Fallible. This is valuable evidence, but it does not mean every current commit, deployment configuration, integration or Ravatronix adaptation has been audited.
- E2EE shifts responsibility to client devices and key recovery. Lost keys, weak account recovery, compromised endpoints, unsafe backups or accidental plaintext exports can defeat the intended privacy guarantees.
- Protect instance configuration and generated credentials. The quickstart specifically warns that its configuration file contains unique instance credentials needed to access stored data.
- Do not use sample development credentials outside an isolated local test environment.
- Keep database and object-storage ports private; expose only required endpoints behind TLS and appropriate authentication, authorization, firewall rules and monitoring.
- Test backup restoration, not merely backup creation. Keep an independent export until restore has been demonstrated.
- Treat uploaded files, metadata and user-controlled content as untrusted input. Keep media parsing and thumbnail generation isolated and updated.

## Decision

**Retain Ente as a high-value privacy and encrypted-media architecture reference, but defer adoption.**

The most reusable knowledge for Ravatronix is its client-side encryption model, key hierarchy, secure sharing, separation of client cryptography from backend coordination, and operational lessons for encrypted object storage.

It is not a current dependency, not a live-streaming component, not a replacement for the camera pipeline, and not a reason to change the current phone-only video-storage requirement or the in-progress Supabase direction.

## Review boundaries

This is a curated repository, documentation, architecture, licensing and project-fit review. It is not a full source-code audit, cryptographic verification, penetration test, legal opinion, or production deployment assessment. No source was vendored, no dependency was installed, no self-hosted services were started, no credentials were generated, and no Ravatronix firmware, Android, backend, Supabase or Termux configuration was changed.

## Primary upstream references

- Repository and product overview: https://github.com/ente/ente
- License: https://github.com/ente/ente/blob/main/LICENSE
- Security policy: https://github.com/ente/ente/blob/main/SECURITY.md
- Encryption architecture: https://github.com/ente/ente/tree/main/architecture
- Museum server overview: https://github.com/ente/ente/blob/main/server/README.md
- Self-hosting quickstart: https://github.com/ente/ente/blob/main/server/docs/quickstart.md
- Server running and configuration: https://github.com/ente/ente/blob/main/server/RUNNING.md
