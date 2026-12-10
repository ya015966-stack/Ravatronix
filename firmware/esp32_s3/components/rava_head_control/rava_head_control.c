#include <math.h>
#include <stddef.h>

#include "rava_head_control.h"

static float clampf(float value, float minimum, float maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

bool rava_head_axis_init(rava_head_axis_t *axis,
                         float min_deg,
                         float max_deg,
                         float initial_deg)
{
    if (axis == NULL ||
        !isfinite(min_deg) ||
        !isfinite(max_deg) ||
        !isfinite(initial_deg) ||
        min_deg < 0.0f ||
        max_deg > 180.0f ||
        min_deg >= max_deg) {
        return false;
    }

    const float initial = clampf(initial_deg, min_deg, max_deg);
    axis->min_deg = min_deg;
    axis->max_deg = max_deg;
    axis->current_deg = initial;
    axis->target_deg = initial;
    return true;
}

bool rava_head_axis_set_target(rava_head_axis_t *axis, float target_deg)
{
    if (axis == NULL ||
        !isfinite(target_deg) ||
        !isfinite(axis->min_deg) ||
        !isfinite(axis->max_deg) ||
        axis->min_deg < 0.0f ||
        axis->max_deg > 180.0f ||
        axis->min_deg >= axis->max_deg) {
        return false;
    }

    axis->target_deg = clampf(target_deg, axis->min_deg, axis->max_deg);
    return true;
}

bool rava_head_axis_step(rava_head_axis_t *axis, float max_step_deg)
{
    if (axis == NULL ||
        !isfinite(max_step_deg) ||
        max_step_deg <= 0.0f ||
        !isfinite(axis->min_deg) ||
        !isfinite(axis->max_deg) ||
        !isfinite(axis->current_deg) ||
        !isfinite(axis->target_deg) ||
        axis->min_deg < 0.0f ||
        axis->max_deg > 180.0f ||
        axis->min_deg >= axis->max_deg ||
        axis->current_deg < axis->min_deg ||
        axis->current_deg > axis->max_deg ||
        axis->target_deg < axis->min_deg ||
        axis->target_deg > axis->max_deg) {
        return false;
    }

    const float difference = axis->target_deg - axis->current_deg;
    if (difference == 0.0f) {
        return false;
    }

    if (fabsf(difference) <= max_step_deg) {
        axis->current_deg = axis->target_deg;
    } else if (difference > 0.0f) {
        axis->current_deg += max_step_deg;
    } else {
        axis->current_deg -= max_step_deg;
    }

    return true;
}
