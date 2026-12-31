#include "camera.h"

#include <math.h>

typedef struct
{
    float follow_distance;
    float follow_height;
    float look_ahead;
    float field_of_view;
    float stereo_focus;
} CameraDefinition;

/* Distances are world units and are tuned for the current 6-unit road. */
static const CameraDefinition camera_definitions[CAMERA_PROFILE_COUNT] =
{
    { 5.2f, 2.1f, 13.0f, 55.0f, 3.0f },
    { 4.0f, 1.4f, 10.0f, 50.0f, 3.0f },
    { 6.2f, 3.2f, 15.0f, 58.0f, 3.5f }
};

static CameraProfile active_profile = CAMERA_PROFILE_CHASE;

void camera_init(void)
{
    active_profile = CAMERA_PROFILE_CHASE;
}

bool camera_set_profile(CameraProfile profile)
{
    if ((unsigned)profile >= (unsigned)CAMERA_PROFILE_COUNT)
        return false;

    active_profile = profile;
    return true;
}

CameraProfile camera_get_profile(void)
{
    return active_profile;
}

void camera_build_follow_view_projection(C3D_Mtx* output,
                                         float eye_offset,
                                         float aspect_ratio,
                                         const float target_position[3],
                                         const float forward_direction[3])
{
    if (output == NULL || target_position == NULL || forward_direction == NULL)
        return;

    const CameraDefinition* definition = &camera_definitions[active_profile];

    float forward_x = forward_direction[0];
    float forward_z = forward_direction[2];
    const float forward_length = sqrtf(forward_x * forward_x +
                                       forward_z * forward_z);

    if (forward_length < 0.0001f || !isfinite(forward_length))
    {
        forward_x = 0.0f;
        forward_z = -1.0f;
    }
    else
    {
        forward_x /= forward_length;
        forward_z /= forward_length;
    }

    const C3D_FVec position = FVec4_New(
        target_position[0] - forward_x * definition->follow_distance,
        target_position[1] + definition->follow_height,
        target_position[2] - forward_z * definition->follow_distance,
        1.0f
    );
    const C3D_FVec target = FVec4_New(
        target_position[0] + forward_x * definition->look_ahead,
        target_position[1] + 0.25f,
        target_position[2] + forward_z * definition->look_ahead,
        1.0f
    );
    const C3D_FVec up = FVec4_New(0.0f, 1.0f, 0.0f, 0.0f);

    C3D_Mtx view;
    C3D_Mtx projection;

    Mtx_LookAt(&view, position, target, up, false);
    Mtx_PerspStereoTilt(
        &projection,
        C3D_AngleFromDegrees(definition->field_of_view),
        aspect_ratio,
        0.1f,
        160.0f,
        eye_offset,
        definition->stereo_focus,
        false
    );

    Mtx_Multiply(output, &projection, &view);
}
