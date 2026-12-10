# Sniffnet — network traffic monitoring reference

**Review date:** 2026-12-10  
**Upstream:** https://github.com/GyulyVGC/sniffnet  
**Current upstream version observed:** v1.6.0 (release dated 2026-11-16)  
**License:** MIT OR Apache-2.0  
**Ravatronix status:** Reviewed; retain as a host-side network diagnostics reference. Not imported, installed, or tested on Ravatronix.

## Executive assessment

Sniffnet is a mature, actively developed, cross-platform desktop network-traffic monitor written in Rust. It can inspect a selected host network adapter, filter and inspect connections, show traffic statistics and real-time charts, identify services and remote-host metadata, save PCAP captures, import/export PCAP, and collect/analyze IPFIX flow data exported by other devices.

**Decision:** useful for engineering workstations and controlled network diagnostics around Ravatronix, but it is not an embedded ESP32-S3 component, modem driver, Android library, remote-camera transport, or replacement for the existing ESP-IDF PPP implementation.

## 1. What it provides

The upstream README lists:
- Select a PC network adapter and apply traffic filters.
- Inspect connections in real time; search and inspect hosts/services/programs.
- View overall traffic statistics and live traffic-rate charts.
- Identify local-network connections, remote-host geography, domain names and ASN.
- Classify 6,000+ upper-layer services/protocols.
- Identify programs generating bandwidth.
- Save favorites, set event notifications, and import IP blacklists.
- Import/export PCAP files.
- Receive and analyze IPFIX flow data exported by other devices.

The latest release page (v1.6.0) additionally records IPFIX collector capability, current data-rate display, service taxonomy categories, IGMP and VLAN-tagged traffic support.

## 2. Architecture and implementation

The project is Rust 2024 edition and uses a Cargo workspace with the main sniffnet application and lib/sniffnet-packet-parser.

Selected dependencies observed in the current manifest:
- pcap for packet capture.
- etherparse in workspace dependencies for packet parsing.
- iced 0.14 for the cross-platform GUI.
- tokio and async-channel for asynchronous/concurrent work.
- maxminddb for IP metadata lookup.
- serde, serde_json, and toml for data/configuration.
- plotters / plotters-iced2 for charts.

The workspace forbids Rust unsafe code and enables strict Clippy linting. This is a positive code-quality signal, not proof that the full dependency graph is vulnerability-free.

## 3. Platform and compatibility

Upstream publishes desktop packages for Windows, macOS and Linux, including Linux ARM64 and ARMHF builds. Its stated capture target is a PC network adapter. The repository does not establish an Android/Termux application target or an ESP-IDF/ESP32 target.

The project can be run in Docker on Linux according to its installation documentation, but it still needs host networking permissions and display access; containerization does not remove the need for appropriate packet-capture privileges.

## 4. Ravatronix applicability

### Useful, conditional scenarios
1. **Workstation-side diagnostics:** inspect traffic on a PC adapter when Ravatronix camera streaming, API traffic, or a test network actually traverses that adapter.
2. **IPFIX future option:** if a future Ravatronix gateway or server deliberately exports IPFIX flow records, Sniffnet's collector may help visualize those summaries. The current Ravatronix ESP32-S3/A7670E UART PPP firmware is not documented as an IPFIX exporter.
3. **PCAP-based investigation:** capture and inspect a controlled test session to understand endpoints, DNS, rates, and connection behavior, subject to privacy safeguards.

### Not a direct solution
- It cannot directly inspect the ESP32's UART AT stream or PPP internal state merely because the modem has cellular connectivity.
- It does not fix SIM NOT READY, SIM initialization timing, LTE registration, PPP negotiation, camera NO-SOI, or modem power stability.
- It is not a camera viewer, remote-access service, firewall, IDS/IPS, or a replacement for Ravatronix's app/backend monitoring.
- Do not add it to ESP32 firmware or Android app dependencies.

**Recommended placement:** optional engineering-workstation tool, separate from the device firmware, Android client, and backend.

## 5. Security and privacy review

The repository includes SECURITY.md, INCIDENT_RESPONSE.md, and THREAT_MODEL.md. The security policy directs vulnerability reports to the project's security contact and the threat model explicitly describes its scope as a first, partial iteration.

The published threat model identifies relevant risks:
- Captured PCAP data can disclose packet headers, hostnames, DNS queries and payloads; the model notes exported captures are unencrypted and readable by local processes.
- High packet rates may cause parser backlog, GUI freezes or memory growth.
- Malformed packets and imported MMDB, blacklist, palette, and configuration files are treated as attack surfaces.
- A modified configuration could redirect remote notifications to an unintended endpoint; webhook metadata can disclose monitored hosts and security events.
- The model notes that privilege is not dropped after capture handle creation in the described capture path.

Operational safeguards for Ravatronix use:
- Capture only networks/devices for which the operator has authorization.
- Avoid collecting other people's traffic; use a dedicated test network and minimal capture windows.
- Treat PCAP files as sensitive data; do not commit them to GitHub or upload them to public issue trackers.
- Review notification/webhook destinations and use HTTPS endpoints.
- Use current signed upstream releases and keep the OS packet-capture dependencies patched.
- Grant only the packet-capture privileges required by the host OS; understand that capture may run with elevated capabilities.

## 6. License and maintenance

The Cargo manifest declares MIT OR Apache-2.0; both license texts are present in the repository. The manifest marks the project actively developed. The repository had a substantial public history and active release activity at review time. These are positive maintenance signals but do not replace a dependency/license audit before redistributing binaries or copying code.

## 7. Adoption decision

| Area | Assessment |
|---|---|
| Desktop engineering diagnostics | Conditional candidate |
| ESP32-S3 firmware dependency | Not applicable |
| A7670E AT/PPP driver | Not applicable |
| Android app library | Not established / defer |
| IPFIX visualization | Future conditional candidate if Rava infrastructure exports IPFIX |
| PCAP export | Useful for controlled debugging; sensitive-data handling required |
| Import into Ravatronix source | Not approved |
| Physical/device testing | Not performed |

## 8. Suggested controlled evaluation

If a workstation becomes available:
1. Install the official release for that host OS and verify the release signature/checksum where provided.
2. Use a dedicated test network and select only the relevant adapter.
3. Generate a short, known Ravatronix test session (for example, camera stream or API request routed through that host).
4. Compare observed endpoints/rates with application logs; do not infer modem AT/SIM state from packet capture.
5. If exporting PCAP, store it locally with restricted access and remove it when no longer needed.
6. Record OS, Sniffnet version, adapter, test topology, and capture scope.

No code, dependencies, firmware, Android project, backend, credentials, or device configuration were changed during this review. No installation or runtime test was performed.

## Sources

1. Repository: https://github.com/GyulyVGC/sniffnet
2. README/features: https://github.com/GyulyVGC/sniffnet/blob/main/README.md
3. Cargo manifest: https://github.com/GyulyVGC/sniffnet/blob/main/Cargo.toml
4. Latest releases: https://github.com/GyulyVGC/sniffnet/releases
5. Security policy: https://github.com/GyulyVGC/sniffnet/blob/main/SECURITY.md
6. Threat model: https://github.com/GyulyVGC/sniffnet/blob/main/THREAT_MODEL.md
7. Alternative installation methods: https://github.com/GyulyVGC/sniffnet/wiki/Alternative-installation-methods
