#include "rava_head_control.h"

bool rava_head_axis_init(rava_head_axis_t *axis,
                         float min_deg,
                         float max_deg,
                         float initial_deg)
{
    (void)axis;
    (void)min_deg;
    (void)max_deg;
    (void)initial_deg;
    return false;
}

bool rava_head_axis_set_target(rava_head_axis_t *axis, float target_deg)
{
    (void)axis;
    (void)target_deg;
    return false;
}

bool rava_head_axis_step(rava_head_axis_t *axis, float max_step_deg)
{
    (void)axis;
    (void)max_step_deg;
    return false;
}
