#ifndef RAVA_HEAD_CONTROL_H
#define RAVA_HEAD_CONTROL_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Hardware-independent logical axis state.
 * Angles are logical degrees in the nominal 0..180 SG90 range.
 * Per-axis limits must be calibrated for the finished mechanism before use.
 * This module does not configure GPIO, LEDC/PWM, servo power, or hardware.
 */
typedef struct {
    float min_deg;
    float max_deg;
    float current_deg;
    float target_deg;
} rava_head_axis_t;

/* Initialize an axis. Initial position is clamped to its configured limits. */
bool rava_head_axis_init(rava_head_axis_t *axis,
                         float min_deg,
                         float max_deg,
                         float initial_deg);

/* Set a target, clamped to the configured per-axis limits. */
bool rava_head_axis_set_target(rava_head_axis_t *axis, float target_deg);

/*
 * Advance current_deg toward target_deg by at most max_step_deg.
 * Returns true only when the current position changed.
 */
bool rava_head_axis_step(rava_head_axis_t *axis, float max_step_deg);

#ifdef __cplusplus
}
#endif

#endif
