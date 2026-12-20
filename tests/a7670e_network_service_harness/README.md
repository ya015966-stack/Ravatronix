# A7670E Network Service Harness

This is a standalone ESP-IDF 5.3.2 project that compiles the reviewed production
`network_service` component without importing the legacy application startup,
camera, audio, backend, or AT-diagnostic components.

## Safety and execution boundary

- `sdkconfig.defaults` keeps cellular startup and the electrical-confirmation
  gate disabled.
- `sdkconfig.ci-build` opens those gates only so CI can compile the gated code.
  It uses a deliberately non-production APN placeholder (`ci.invalid`).
- `main/app_main.c` does not start the modem or access hardware.
- The CI workflow runs a build only. It does not create, publish, or flash a
  firmware artifact.

## Shared policy tests

The production service and host tests compile the same
`network_service_policy.c`. These tests cover policy decisions and state
transitions; they do not emulate ESP-Modem, UART, PPP framing, LTE, or a carrier.

## Hardware acceptance still required

Separate physical validation is required for carrier-board voltage levels,
SIM detection, network registration, PPP framing/IP, DNS, HTTPS, and sustained
disconnect/reconnect behavior. GPIO48 TX -> modem RX and GPIO47 RX <- modem TX
at 115200 baud is the user-confirmed signal mapping, not proof of electrical
compatibility.

The APN discrepancy between `rightel` and
`RighTel.MNC020.MCC432.GPRS` remains unresolved and is intentionally not
selected by this harness.

## Field observation: SIM readiness versus supply

The user reports testing a series pair of Li-ion cells (about 8 V total, with a
stated 3 A instantaneous-current capability and higher short bursts), while
intermittent `SIM is not ready` remained. This is recorded as an observation,
not a confirmed electrical measurement at the modem input and not a root-cause
conclusion. Supply integrity and SIM detection therefore remain separate
investigation tracks. Battery-pack construction and wiring are outside this
software harness.
