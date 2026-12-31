#include "vehicle.h"

#include <math.h>

#define VEHICLE_MAX_SPEED 45.0f
#define VEHICLE_ACCELERATION 16.5f
#define VEHICLE_BRAKING 34.0f
#define VEHICLE_COAST_DECELERATION 2.2f
#define VEHICLE_STEERING_RESPONSE 9.0f
#define VEHICLE_MAX_LATERAL_OVERHANG 1.5f
#define VEHICLE_OFFROAD_MARGIN 0.60f
#define VEHICLE_OFFROAD_DECELERATION 12.0f

static VehicleState player_vehicle;

void vehicle_init(void)
{
    player_vehicle.distance = 0.0f;
    player_vehicle.lateral_offset = 0.0f;
    player_vehicle.speed = 0.0f;
    player_vehicle.steering = 0.0f;
    player_vehicle.lap_distance = 0.0f;
    player_vehicle.lap = 1;
}

void vehicle_update(const InputState* input, float delta_time)
{
    if (input == NULL || !isfinite(delta_time) ||
        delta_time <= 0.0f || delta_time > 0.1f)
        return;

    const float track_length = track_get_length();
    const float road_width = track_get_road_width();
    if (track_length <= 0.0f || road_width <= 0.0f)
        return;

    const float response = fminf(1.0f, VEHICLE_STEERING_RESPONSE * delta_time);
    player_vehicle.steering +=
        (input->steering - player_vehicle.steering) * response;

    if (input->brake)
    {
        player_vehicle.speed -= VEHICLE_BRAKING * delta_time;
    }
    else if (input->accelerate)
    {
        const float speed_ratio = player_vehicle.speed / VEHICLE_MAX_SPEED;
        const float available_acceleration =
            VEHICLE_ACCELERATION * (1.0f - 0.45f * speed_ratio);
        player_vehicle.speed += available_acceleration * delta_time;
    }
    else
    {
        player_vehicle.speed -= VEHICLE_COAST_DECELERATION * delta_time;
    }

    if (player_vehicle.speed < 0.0f)
        player_vehicle.speed = 0.0f;
    if (player_vehicle.speed > VEHICLE_MAX_SPEED)
        player_vehicle.speed = VEHICLE_MAX_SPEED;

    const float half_road = road_width * 0.5f;
    const float offroad_limit = half_road - VEHICLE_OFFROAD_MARGIN;
    if (fabsf(player_vehicle.lateral_offset) > offroad_limit)
        player_vehicle.speed -= VEHICLE_OFFROAD_DECELERATION * delta_time;

    if (player_vehicle.speed < 0.0f)
        player_vehicle.speed = 0.0f;

    const float speed_ratio = player_vehicle.speed / VEHICLE_MAX_SPEED;
    const float steering_rate = 0.25f + speed_ratio * 3.5f;
    player_vehicle.lateral_offset +=
        player_vehicle.steering * steering_rate * delta_time;

    const float maximum_lateral =
        half_road + VEHICLE_MAX_LATERAL_OVERHANG;
    if (player_vehicle.lateral_offset > maximum_lateral)
        player_vehicle.lateral_offset = maximum_lateral;
    else if (player_vehicle.lateral_offset < -maximum_lateral)
        player_vehicle.lateral_offset = -maximum_lateral;

    player_vehicle.distance += player_vehicle.speed * delta_time;
    player_vehicle.lap = (uint32_t)(player_vehicle.distance / track_length) + 1;
    player_vehicle.lap_distance = fmodf(player_vehicle.distance, track_length);
}

const VehicleState* vehicle_get_state(void)
{
    return &player_vehicle;
}

bool vehicle_get_track_pose(TrackPose* pose)
{
    return track_sample(
        player_vehicle.distance,
        player_vehicle.lateral_offset,
        pose
    );
}
