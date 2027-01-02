#ifndef ARCADERACER_VEHICLE_H
#define ARCADERACER_VEHICLE_H

#include <stdbool.h>
#include <stdint.h>

#include "input.h"
#include "track.h"

typedef enum
{
    VEHICLE_MODEL_NSX = 0,
    VEHICLE_MODEL_AERO_GT,
    VEHICLE_MODEL_RALLY_COMPACT,
    VEHICLE_MODEL_V8_GRAND_TOURER,
    VEHICLE_MODEL_COUNT
} VehicleModelId;

typedef struct
{
    const char* name;
    const char* class_name;
    float max_speed;
    float acceleration;
    float braking;
    float steering_response;
    float wheelbase;
    float max_lateral_acceleration;
    float max_steer_low_speed;
    float max_steer_high_speed;
    float half_length;
    float half_width;
} VehicleDefinition;

typedef struct
{
    float distance;
    float lateral_offset;
    float speed;
    float steering;
    float lap_distance;
    uint32_t lap;
    VehicleModelId model_id;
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
bool vehicle_set_selected_model(VehicleModelId model_id);
VehicleModelId vehicle_get_selected_model(void);
const VehicleDefinition* vehicle_get_definition(VehicleModelId model_id);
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
