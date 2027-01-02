#include "vehicle.h"
#include "environment_state.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static float test_track_length = 1000.0f;
static float test_curvature;
static float test_grade_slope;

float track_get_length(void)
{
    return test_track_length;
}

float track_get_road_width(void)
{
    return 12.0f;
}

float track_get_shoulder_width(void)
{
    return 1.5f;
}

bool track_sample(float distance, float lateral_offset, TrackPose* pose)
{
    if (pose == NULL)
        return false;

    memset(pose, 0, sizeof(*pose));
    const float frame_length = sqrtf(1.0f + test_grade_slope * test_grade_slope);
    pose->position[0] = lateral_offset;
    pose->position[1] = 0.0f;
    pose->position[2] = -distance;
    pose->forward[0] = 0.0f;
    pose->forward[1] = test_grade_slope / frame_length;
    pose->forward[2] = -1.0f / frame_length;
    pose->right[0] = 1.0f;
    pose->right[1] = 0.0f;
    pose->right[2] = 0.0f;
    pose->up[0] = 0.0f;
    pose->up[1] = 1.0f / frame_length;
    pose->up[2] = test_grade_slope / frame_length;
    pose->curvature = test_curvature;
    pose->distance = distance;
    return true;
}

static void reset_test_track(void)
{
    test_track_length = 1000.0f;
    test_curvature = 0.0f;
    test_grade_slope = 0.0f;
}

static void run_steps(const InputState* input, unsigned steps)
{
    for (unsigned i = 0; i < steps; i++)
        vehicle_update(input, 1.0f / 60.0f);
}

static void test_acceleration_and_braking(void)
{
    reset_test_track();
    vehicle_init();
    InputState input = { .accelerate = true };
    run_steps(&input, 120u);
    const float accelerated_speed = vehicle_get_state()->speed;
    assert(accelerated_speed > 20.0f);

    input.accelerate = false;
    input.brake = true;
    run_steps(&input, 30u);
    assert(vehicle_get_state()->speed < accelerated_speed - 5.0f);
}

static void test_independent_heading_and_curve_tracking(void)
{
    reset_test_track();
    vehicle_init();
    InputState input = { .accelerate = true, .steering = 0.65f };
    run_steps(&input, 120u);
    const VehicleState* state = vehicle_get_state();
    assert(state->heading_angle > 0.10f);
    assert(state->lateral_offset > 0.10f);

    TrackPose pose;
    assert(vehicle_get_track_pose(&pose));
    assert(pose.forward[0] > 0.05f);

    reset_test_track();
    test_curvature = 0.003f;
    vehicle_init();
    input.steering = 0.0f;
    run_steps(&input, 240u);
    state = vehicle_get_state();
    assert(state->heading_angle < -0.10f);
    assert(state->lateral_offset < -0.10f);
}

static void test_grip_limit(void)
{
    reset_test_track();
    vehicle_init();
    InputState input = { .accelerate = true, .steering = 1.0f };
    run_steps(&input, 300u);
    const VehicleState* state = vehicle_get_state();
    const float lateral_acceleration = fabsf(state->speed * state->yaw_rate);
    assert(lateral_acceleration <=
           13.2f * state->grip + 0.25f);
}

static void test_handbrake_drift_and_recovery(void)
{
    reset_test_track();
    vehicle_init();
    InputState input = {
        .accelerate = true,
        .handbrake = true,
        .steering = 0.8f
    };
    run_steps(&input, 120u);
    const VehicleState* state = vehicle_get_state();
    assert(state->speed > 8.0f);
    assert(state->handbrake_active);
    assert(state->drift_amount > 0.35f);
    assert(fabsf(state->slip_angle) > 0.10f);
    const float peak_slip = fabsf(state->slip_angle);

    input.handbrake = false;
    input.steering = 0.0f;
    run_steps(&input, 120u);
    state = vehicle_get_state();
    assert(!state->handbrake_active);
    assert(fabsf(state->slip_angle) < peak_slip * 0.45f);
}

static float run_grade_acceleration(float grade)
{
    reset_test_track();
    test_grade_slope = grade;
    vehicle_init();
    InputState input = { .accelerate = true };
    run_steps(&input, 120u);
    return vehicle_get_state()->speed;
}

static void test_elevation_response(void)
{
    const float uphill_speed = run_grade_acceleration(0.10f);
    const float downhill_speed = run_grade_acceleration(-0.10f);
    assert(downhill_speed > uphill_speed + 1.0f);
}


static void test_rain_reduces_player_grip(void)
{
    reset_test_track();
    assert(environment_state_init(ENVIRONMENT_PRESET_CLEAR));
    vehicle_init();
    InputState input = {0};
    vehicle_update(&input, 1.0f / 60.0f);
    const float dry_grip = vehicle_get_state()->grip;

    assert(environment_state_init(ENVIRONMENT_PRESET_RAIN));
    vehicle_init();
    vehicle_update(&input, 1.0f / 60.0f);
    const float wet_grip = vehicle_get_state()->grip;
    assert(wet_grip < dry_grip * 0.90f);
    assert(wet_grip > 0.70f);

    assert(environment_state_init(ENVIRONMENT_PRESET_CLEAR));
}

static void test_lap_rollover_and_long_run_stability(void)
{
    reset_test_track();
    vehicle_init();
    InputState input = { .accelerate = true };
    run_steps(&input, 3000u);
    assert(vehicle_get_state()->lap >= 2u);

    test_curvature = 0.0015f;
    for (unsigned i = 0; i < 6000u; i++)
    {
        input.steering = (i / 120u) % 2u == 0u ? 0.65f : -0.65f;
        input.handbrake = (i % 900u) < 120u;
        vehicle_update(&input, 1.0f / 60.0f);

        const VehicleState* state = vehicle_get_state();
        assert(isfinite(state->distance));
        assert(isfinite(state->lateral_offset));
        assert(isfinite(state->speed));
        assert(isfinite(state->heading_angle));
        assert(isfinite(state->yaw_rate));
        assert(isfinite(state->slip_angle));
        assert(state->speed >= 0.0f && state->speed <= 45.0f);
        assert(fabsf(state->lateral_offset) <= 8.76f);
    }
}

int main(void)
{
    test_acceleration_and_braking();
    test_independent_heading_and_curve_tracking();
    test_grip_limit();
    test_handbrake_drift_and_recovery();
    test_elevation_response();
    test_rain_reduces_player_grip();
    test_lap_rollover_and_long_run_stability();
    puts("Vehicle dynamics tests passed.");
    return 0;
}
