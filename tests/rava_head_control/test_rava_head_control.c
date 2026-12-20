#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "rava_head_control.h"

static void test_init_clamps_initial_position(void)
{
    rava_head_axis_t axis;
    assert(rava_head_axis_init(&axis, 20.0f, 160.0f, 5.0f));
    assert(fabsf(axis.current_deg - 20.0f) < 0.001f);
    assert(fabsf(axis.target_deg - 20.0f) < 0.001f);
}

static void test_rejects_invalid_limits(void)
{
    rava_head_axis_t axis;
    assert(!rava_head_axis_init(&axis, 90.0f, 20.0f, 45.0f));
    assert(!rava_head_axis_init(&axis, -1.0f, 90.0f, 45.0f));
    assert(!rava_head_axis_init(&axis, 0.0f, 181.0f, 45.0f));
    assert(!rava_head_axis_init(&axis, 0.0f, 180.0f, NAN));
}

static void test_target_is_clamped_to_axis_limits(void)
{
    rava_head_axis_t axis;
    assert(rava_head_axis_init(&axis, 15.0f, 150.0f, 60.0f));
    assert(rava_head_axis_set_target(&axis, 175.0f));
    assert(fabsf(axis.target_deg - 150.0f) < 0.001f);
    assert(rava_head_axis_set_target(&axis, -10.0f));
    assert(fabsf(axis.target_deg - 15.0f) < 0.001f);
    assert(!rava_head_axis_set_target(&axis, NAN));
}

static void test_step_is_bounded_and_does_not_overshoot(void)
{
    rava_head_axis_t axis;
    assert(rava_head_axis_init(&axis, 0.0f, 180.0f, 30.0f));
    assert(rava_head_axis_set_target(&axis, 100.0f));

    assert(rava_head_axis_step(&axis, 7.5f));
    assert(fabsf(axis.current_deg - 37.5f) < 0.001f);

    for (int i = 0; i < 20; ++i) {
        (void)rava_head_axis_step(&axis, 7.5f);
    }
    assert(fabsf(axis.current_deg - 100.0f) < 0.001f);
    assert(!rava_head_axis_step(&axis, 7.5f));
}

static void test_rejects_invalid_step_size(void)
{
    rava_head_axis_t axis;
    assert(rava_head_axis_init(&axis, 0.0f, 180.0f, 30.0f));
    assert(rava_head_axis_set_target(&axis, 60.0f));
    assert(!rava_head_axis_step(&axis, 0.0f));
    assert(!rava_head_axis_step(&axis, -1.0f));
    assert(!rava_head_axis_step(&axis, INFINITY));
    assert(fabsf(axis.current_deg - 30.0f) < 0.001f);
}

int main(void)
{
    test_init_clamps_initial_position();
    test_rejects_invalid_limits();
    test_target_is_clamped_to_axis_limits();
    test_step_is_bounded_and_does_not_overshoot();
    test_rejects_invalid_step_size();
    puts("RAVA_HEAD_CONTROL_TESTS=PASS");
    return 0;
}
