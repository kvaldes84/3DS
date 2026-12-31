#ifndef ARCADRACER_CAMERA_H
#define ARCADRACER_CAMERA_H

#include <3ds.h>
#include <citro3d.h>
#include <stdbool.h>

typedef enum
{
    CAMERA_PROFILE_CHASE = 0,
    CAMERA_PROFILE_LOW,
    CAMERA_PROFILE_HIGH,
    CAMERA_PROFILE_COUNT
} CameraProfile;

void camera_init(void);
bool camera_set_profile(CameraProfile profile);
CameraProfile camera_get_profile(void);
void camera_build_follow_view_projection(C3D_Mtx* output, float eye_offset, float aspect_ratio,\n                                         const float target_position[3],\n                                         const float forward_direction[3]);

#endif
