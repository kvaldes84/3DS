#ifndef ARCADERACER_VEHICLE_H
#define ARCADERACER_VEHICLE_H

#include <stdbool.h>
#include <stdint.h>

#include "input.h"
#include "track.h"

typedef struct
{
    float distance;
    float lateral_offset;
    float speed;
    float steering;
    float lap_distance;
    uint32_t lap;
    float heading_angle;
    float yaw_rate;
    float lateral_speed;
    float slip_angle;
    float steer_angle;
    float grip;
    float drift_amount;
    bool handbrake_active;
} VehicleState;

void vehicle_init(void);
void vehicle_set_grid_position(float distance, float lateral_offset);
void vehicle_update(const InputState* input, float delta_time);
const VehicleState* vehicle_get_state(void);
bool vehicle_get_track_pose(TrackPose* pose);
void vehicle_apply_collision(float delta_forward_speed,
                             float delta_lateral_speed,
                             float heading_impulse,
                             float distance_correction,
                             float lateral_correction);

#endif
