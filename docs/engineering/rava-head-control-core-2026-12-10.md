# Ravatronix Head Control Core — 2026-12-10

## Decision

Prepare an isolated, hardware-independent software core for the planned two-axis head using two micro SG90 servos with plastic gears. Keep the 4.3-inch display on the stationary body; only lightweight parts such as the camera are candidates for the moving head.

## Implemented software contract

The `rava_head_control` component stores current and target logical angles for one axis, applies caller-supplied software limits, and advances toward the target by a bounded step. Pan and tilt can be represented by independent instances.

## Explicitly not selected

- No GPIO pins.
- No LEDC channel, timer, frequency, or resolution.
- No servo pulse-width calibration.
- No power topology or wiring.
- No mechanical travel limits or head dimensions.
- No integration into the production firmware.

These decisions require the exact board pinout, actual SG90 variants, measured mechanical geometry, camera mounting plan, and a reviewed power design. SG90 clone tolerances and the assembled mechanism can change safe travel.

## Verification

A host-only C test suite covers initial-position clamping, invalid limit rejection, target clamping, bounded stepping without overshoot, and invalid step rejection. The workflow does not flash hardware or produce a firmware artifact.

## Acceptance boundary

A green host test means only that the pure-C motion-state logic behaves as specified. Hardware integration remains blocked until GPIO and power are independently confirmed and per-axis travel is calibrated for the completed lightweight mechanism.
