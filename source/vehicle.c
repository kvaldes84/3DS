#include "vehicle.h"
#include "environment_state.h"

#include <math.h>

static const VehicleDefinition vehicle_definitions[VEHICLE_MODEL_COUNT] =
{
    { "NSX", "MID-ENGINE GT", 45.0f, 16.5f, 32.0f, 9.0f, 2.55f,
      13.0f, 0.52f, 0.22f, 2.15f, 0.95f },
    { "AERO GT", "HIGH-SPEED COUPE", 47.0f, 15.8f, 31.0f, 8.6f, 2.62f,
      12.5f, 0.49f, 0.21f, 2.25f, 0.98f },
    { "RALLY COMPACT", "AGILE HATCHBACK", 42.0f, 18.0f, 34.0f, 9.8f, 2.38f,
      14.0f, 0.56f, 0.24f, 1.98f, 0.92f },
    { "V8 GRAND TOURER", "FRONT-ENGINE GT", 44.0f, 17.0f, 35.0f, 8.2f, 2.78f,
      12.8f, 0.48f, 0.20f, 2.40f, 1.02f }
};

static VehicleModelId selected_vehicle_model = VEHICLE_MODEL_NSX;

#define VEHICLE_COAST_DECELERATION 1.65f
#define VEHICLE_ROLLING_RESISTANCE 0.16f
#define VEHICLE_DRAG_COEFFICIENT 0.008f
#define VEHICLE_OFFROAD_DECELERATION 7.5f
#define VEHICLE_HANDRAKE_DECELERATION 4.8f
#define VEHICLE_YAW_RESPONSE_LOW_SPEED 5.0f
#define VEHICLE_YAW_RESPONSE_HIGH_SPEED 2.0f
#define VEHICLE_SHOULDER_GRIP 0.74f
#define VEHICLE_OFFROAD_GRIP 0.42f
#define VEHICLE_HANDBRAKE_GRIP 0.58f
#define VEHICLE_MAX_LATERAL_OVERHANG 1.25f
#define VEHICLE_GRAVITY 9.81f
#define VEHICLE_PI 3.14159265359f

static VehicleState player_vehicle;

static float clampf(float value, float minimum, float maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

const VehicleDefinition* vehicle_get_definition(VehicleModelId model_id)
{
    if ((unsigned)model_id >= VEHICLE_MODEL_COUNT)
        return &vehicle_definitions[VEHICLE_MODEL_NSX];
    return &vehicle_definitions[model_id];
}

bool vehicle_set_selected_model(VehicleModelId model_id)
{
    if ((unsigned)model_id >= VEHICLE_MODEL_COUNT)
        return false;
    selected_vehicle_model = model_id;
    player_vehicle.model_id = model_id;
    return true;
}

VehicleModelId vehicle_get_selected_model(void)
{
    return selected_vehicle_model;
}

static float wrap_angle(float angle)
{
    while (angle > VEHICLE_PI)
        angle -= 2.0f * VEHICLE_PI;
    while (angle < -VEHICLE_PI)
        angle += 2.0f * VEHICLE_PI;
    return angle;
}

static float approach(float current, float target, float response)
{
    return current + (target - current) * response;
}

void vehicle_init(void)
{
    player_vehicle.distance = 0.0f;
    player_vehicle.lateral_offset = 0.0f;
    player_vehicle.speed = 0.0f;
    player_vehicle.steering = 0.0f;
    player_vehicle.lap_distance = 0.0f;
    player_vehicle.lap = 1u;
    player_vehicle.model_id = selected_vehicle_model;
    player_vehicle.heading_angle = 0.0f;
    player_vehicle.yaw_rate = 0.0f;
    player_vehicle.lateral_speed = 0.0f;
    player_vehicle.slip_angle = 0.0f;
    player_vehicle.steer_angle = 0.0f;
    player_vehicle.grip = 1.0f;
    player_vehicle.drift_amount = 0.0f;
    player_vehicle.handbrake_active = false;
}

void vehicle_set_grid_position(float distance, float lateral_offset)
{
    vehicle_init();
    player_vehicle.distance = distance;
    player_vehicle.lateral_offset = lateral_offset;
}

void vehicle_update(const InputState* input, float delta_time)
{
    const VehicleDefinition* definition =
        vehicle_get_definition(player_vehicle.model_id);

    if (input == NULL || !isfinite(delta_time) ||
        delta_time <= 0.0f || delta_time > 0.1f)
        return;

    const float track_length = track_get_length();
    const float road_width = track_get_road_width();
    const float shoulder_width = track_get_shoulder_width();
    if (track_length <= 0.0f || road_width <= 0.0f)
        return;

    TrackPose road_pose;
    if (!track_sample(player_vehicle.distance,
                      player_vehicle.lateral_offset, &road_pose))
        return;

    const float road_half_width = road_width * 0.5f;
    const float absolute_lateral = fabsf(player_vehicle.lateral_offset);
    const float speed_ratio_before =
        clampf(player_vehicle.speed / definition->max_speed, 0.0f, 1.0f);
    const bool handbrake_active =
        input->handbrake && player_vehicle.speed > 5.0f;
    player_vehicle.handbrake_active = handbrake_active;

    float surface_grip = 1.0f;
    if (absolute_lateral > road_half_width + shoulder_width)
        surface_grip = VEHICLE_OFFROAD_GRIP;
    else if (absolute_lateral > road_half_width - 0.20f)
        surface_grip = VEHICLE_SHOULDER_GRIP;

    float grip_multiplier = surface_grip *
        environment_state_get_wet_grip_multiplier();
    if (handbrake_active)
        grip_multiplier *= VEHICLE_HANDBRAKE_GRIP;
    player_vehicle.grip = grip_multiplier;

    float offroad_amount = 0.0f;
    if (absolute_lateral > road_half_width - 0.20f)
    {
        const float offroad_span = fmaxf(0.5f, shoulder_width + 1.5f);
        offroad_amount = clampf(
            (absolute_lateral - (road_half_width - 0.20f)) /
                offroad_span,
            0.0f, 1.0f);
    }

    const float steering_input = clampf(input->steering, -1.0f, 1.0f);
    const float steering_response =
        1.0f - expf(-definition->steering_response * delta_time);
    player_vehicle.steering = approach(
        player_vehicle.steering, steering_input, steering_response);

    const float grade_acceleration =
        -VEHICLE_GRAVITY * road_pose.forward[1];
    const float engine_acceleration =
        input->accelerate && !input->brake
            ? definition->acceleration *
                (1.0f - 0.42f * speed_ratio_before)
            : 0.0f;
    const float braking_acceleration =
        input->brake ? -definition->braking : 0.0f;
    const float coasting_acceleration =
        (!input->accelerate && !input->brake)
            ? -VEHICLE_COAST_DECELERATION : 0.0f;
    const float rolling_drag = player_vehicle.speed > 0.05f
        ? -(VEHICLE_ROLLING_RESISTANCE +
            player_vehicle.speed * VEHICLE_DRAG_COEFFICIENT)
        : 0.0f;
    const float handbrake_deceleration =
        handbrake_active ? -VEHICLE_HANDRAKE_DECELERATION : 0.0f;
    const float offroad_deceleration =
        -VEHICLE_OFFROAD_DECELERATION * offroad_amount;

    const float longitudinal_acceleration =
        engine_acceleration + braking_acceleration +
        coasting_acceleration + rolling_drag + grade_acceleration +
        handbrake_deceleration + offroad_deceleration;
    player_vehicle.speed += longitudinal_acceleration * delta_time;
    player_vehicle.speed = clampf(
        player_vehicle.speed, 0.0f, definition->max_speed);

    const float speed_ratio =
        clampf(player_vehicle.speed / definition->max_speed, 0.0f, 1.0f);
    const float maximum_steer_angle =
        definition->max_steer_low_speed -
        (definition->max_steer_low_speed - definition->max_steer_high_speed) *
            speed_ratio;
    player_vehicle.steer_angle =
        player_vehicle.steering * maximum_steer_angle;

    const float curvature = road_pose.curvature;
    const float desired_yaw_rate =
        player_vehicle.speed / definition->wheelbase *
        tanf(player_vehicle.steer_angle);
    const float maximum_lateral_acceleration =
        definition->max_lateral_acceleration * grip_multiplier;
    const float maximum_yaw_rate =
        maximum_lateral_acceleration /
        fmaxf(player_vehicle.speed, 2.0f);
    const float limited_yaw_rate = clampf(
        desired_yaw_rate, -maximum_yaw_rate, maximum_yaw_rate);

    const float yaw_response = 1.0f - expf(
        -(VEHICLE_YAW_RESPONSE_LOW_SPEED +
          VEHICLE_YAW_RESPONSE_HIGH_SPEED * speed_ratio) * delta_time);
    player_vehicle.yaw_rate = approach(
        player_vehicle.yaw_rate, limited_yaw_rate, yaw_response);
    player_vehicle.yaw_rate = clampf(
        player_vehicle.yaw_rate, -maximum_yaw_rate, maximum_yaw_rate);

    const float lateral_acceleration =
        player_vehicle.speed * player_vehicle.yaw_rate;
    const float grip_ratio = clampf(
        fabsf(lateral_acceleration) /
            fmaxf(maximum_lateral_acceleration, 0.1f),
        0.0f, 1.0f);
    const float normal_slip =
        (player_vehicle.yaw_rate > 0.0f ? 1.0f :
         player_vehicle.yaw_rate < 0.0f ? -1.0f : 0.0f) *
        0.12f * clampf((grip_ratio - 0.35f) / 0.65f, 0.0f, 1.0f);
    float desired_slip = normal_slip;
    if (handbrake_active)
        desired_slip += player_vehicle.steering *
                        (0.14f + speed_ratio * 0.16f);

    const float slip_response = 1.0f - expf(
        -(handbrake_active ? 3.2f : 5.5f) * delta_time);
    player_vehicle.slip_angle = approach(
        player_vehicle.slip_angle, desired_slip, slip_response);
    player_vehicle.slip_angle = clampf(
        player_vehicle.slip_angle, -0.55f, 0.55f);
    player_vehicle.drift_amount = clampf(
        fabsf(player_vehicle.slip_angle) / 0.38f, 0.0f, 1.0f);

    const float course_angle = clampf(
        player_vehicle.heading_angle - player_vehicle.slip_angle,
        -1.20f, 1.20f);
    player_vehicle.lateral_speed =
        player_vehicle.speed * sinf(course_angle);

    float distance_scale = 1.0f - curvature * player_vehicle.lateral_offset;
    if (distance_scale < 0.35f)
        distance_scale = 0.35f;
    const float distance_rate =
        player_vehicle.speed * cosf(course_angle) / distance_scale;

    player_vehicle.distance += distance_rate * delta_time;
    player_vehicle.lateral_offset +=
        player_vehicle.lateral_speed * delta_time;
    player_vehicle.heading_angle = wrap_angle(
        player_vehicle.heading_angle +
        (player_vehicle.yaw_rate - curvature * distance_rate) *
            delta_time);

    const float maximum_lateral =
        road_half_width + shoulder_width + VEHICLE_MAX_LATERAL_OVERHANG;
    if (player_vehicle.lateral_offset > maximum_lateral)
    {
        player_vehicle.lateral_offset = maximum_lateral;
        player_vehicle.lateral_speed = 0.0f;
    }
    else if (player_vehicle.lateral_offset < -maximum_lateral)
    {
        player_vehicle.lateral_offset = -maximum_lateral;
        player_vehicle.lateral_speed = 0.0f;
    }

    player_vehicle.lap =
        (uint32_t)(player_vehicle.distance / track_length) + 1u;
    player_vehicle.lap_distance =
        fmodf(player_vehicle.distance, track_length);
}

void vehicle_apply_collision(float delta_forward_speed,
                             float delta_lateral_speed,
                             float heading_impulse,
                             float distance_correction,
                             float lateral_correction)
{
    const VehicleDefinition* definition =
        vehicle_get_definition(player_vehicle.model_id);

    const float course_angle = clampf(
        player_vehicle.heading_angle - player_vehicle.slip_angle,
        -1.20f, 1.20f);
    float forward_speed =
        player_vehicle.speed * cosf(course_angle) + delta_forward_speed;
    float lateral_speed =
        player_vehicle.speed * sinf(course_angle) + delta_lateral_speed;

    if (forward_speed < 0.0f)
        forward_speed = 0.0f;

    float new_speed = sqrtf(
        forward_speed * forward_speed + lateral_speed * lateral_speed);
    if (new_speed > definition->max_speed)
    {
        const float scale = definition->max_speed / new_speed;
        forward_speed *= scale;
        lateral_speed *= scale;
        new_speed = definition->max_speed;
    }

    player_vehicle.speed = new_speed;
    player_vehicle.lateral_speed = lateral_speed;
    const float new_course = atan2f(lateral_speed,
                                    fmaxf(forward_speed, 0.01f));
    player_vehicle.heading_angle = wrap_angle(
        new_course + player_vehicle.slip_angle + heading_impulse);
    player_vehicle.yaw_rate = clampf(
        player_vehicle.yaw_rate + heading_impulse * 4.0f,
        -4.0f, 4.0f);
    player_vehicle.distance += distance_correction;
    player_vehicle.lateral_offset += lateral_correction;

    const float track_length = track_get_length();
    if (track_length > 0.0f && player_vehicle.distance >= 0.0f)
    {
        player_vehicle.lap =
            (uint32_t)(player_vehicle.distance / track_length) + 1u;
        player_vehicle.lap_distance =
            fmodf(player_vehicle.distance, track_length);
    }

    player_vehicle.drift_amount = clampf(
        fabsf(player_vehicle.slip_angle) / 0.38f, 0.0f, 1.0f);
}

const VehicleState* vehicle_get_state(void)
{
    return &player_vehicle;
}

bool vehicle_get_track_pose(TrackPose* pose)
{
    if (!track_sample(
            player_vehicle.distance,
            player_vehicle.lateral_offset,
            pose))
        return false;

    const float heading_cos = cosf(player_vehicle.heading_angle);
    const float heading_sin = sinf(player_vehicle.heading_angle);
    float track_forward[3];
    float track_right[3];

    for (unsigned axis = 0; axis < 3u; axis++)
    {
        track_forward[axis] = pose->forward[axis];
        track_right[axis] = pose->right[axis];
    }

    for (unsigned axis = 0; axis < 3u; axis++)
    {
        pose->forward[axis] =
            track_forward[axis] * heading_cos +
            track_right[axis] * heading_sin;
        pose->right[axis] =
            track_right[axis] * heading_cos -
            track_forward[axis] * heading_sin;
    }

    return true;
}
