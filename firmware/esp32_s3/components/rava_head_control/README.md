# Rava Head Control Core

This is a hardware-independent motion-state core for the two-axis Ravatronix head concept (SG90 pan + tilt).

## Current scope

- Stores one logical axis position and target.
- Accepts configurable per-axis software limits within a nominal 0..180 degree domain.
- Clamps requested targets to those limits.
- Advances toward a target by no more than a caller-provided step per update.
- Rejects invalid limits, non-finite values, and invalid step sizes.

## Deliberate non-goals

This component does **not** configure ESP32-S3 GPIO, LEDC/PWM, timers, servo pulse widths, servo power, or physical movement. It is not connected to `app_main`, the production firmware, camera, or A7670E network service.

The nominal angle domain is a software representation, not a guarantee that a particular SG90 can safely reach either endpoint. Actual per-axis limits and movement rate must be established for the assembled mechanism, with the mechanism unloaded and under qualified supervision, before a hardware adapter is designed.

## Host tests

From the repository root:

```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic \
  -Ifirmware/esp32_s3/components/rava_head_control/include \
  firmware/esp32_s3/components/rava_head_control/rava_head_control.c \
  tests/rava_head_control/test_rava_head_control.c \
  -lm -o /tmp/rava-head-control-tests
/tmp/rava-head-control-tests
```

Expected success marker: `RAVA_HEAD_CONTROL_TESTS=PASS`.

The GitHub Actions workflow runs these host tests. Passing them verifies the pure-C motion-state logic only; it does not verify the ESP-IDF component build, GPIO assignment, PWM output, servo power integrity, torque, or mechanical safety.
