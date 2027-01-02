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
    { 8.4f, 2.8f, 12.0f, 54.0f, 3.8f },
    { 5.8f, 1.9f, 12.5f, 49.0f, 3.8f },
    { 9.0f, 3.8f, 18.0f, 55.0f, 4.2f }
};

static CameraProfile active_profile = CAMERA_PROFILE_CHASE;
static float smoothed_position[3];
static float smoothed_forward[3];
static bool camera_has_state;
static float camera_speed_ratio;
static float camera_shake_phase;

void camera_init(void)
{
    active_profile = CAMERA_PROFILE_CHASE;
    camera_has_state = false;
    camera_speed_ratio = 0.0f;
    camera_shake_phase = 0.0f;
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

void camera_update(const float target_position[3],
                   const float forward_direction[3],
                   float speed, float delta_time)
{
    if (target_position == NULL || forward_direction == NULL ||
        !isfinite(delta_time) || delta_time <= 0.0f || !isfinite(speed))
        return;

    camera_speed_ratio = fminf(1.0f, fmaxf(0.0f, speed / 45.0f));
    camera_shake_phase += delta_time * (8.0f + camera_speed_ratio * 14.0f);

    if (!camera_has_state)
    {
        for (unsigned i = 0; i < 3; i++)
        {
            smoothed_position[i] = target_position[i];
            smoothed_forward[i] = forward_direction[i];
        }
        camera_has_state = true;
        return;
    }

    /* Exponential smoothing is frame-rate independent and updated once per
       simulation frame, never once per stereo eye. */
    const float alpha = 1.0f - expf(-14.0f * fminf(delta_time, 0.1f));
    for (unsigned i = 0; i < 3; i++)
    {
        smoothed_position[i] +=
            (target_position[i] - smoothed_position[i]) * alpha;
        smoothed_forward[i] +=
            (forward_direction[i] - smoothed_forward[i]) * alpha;
    }

    const float length = sqrtf(
        smoothed_forward[0] * smoothed_forward[0] +
        smoothed_forward[1] * smoothed_forward[1] +
        smoothed_forward[2] * smoothed_forward[2]);
    if (length > 0.0001f)
    {
        smoothed_forward[0] /= length;
        smoothed_forward[1] /= length;
        smoothed_forward[2] /= length;
    }
}

void camera_build_follow_matrices(C3D_Mtx* projection_output,
                                   C3D_Mtx* view_output,
                                   float eye_offset,
                                   float aspect_ratio,
                                   const float target_position[3],
                                   const float forward_direction[3])
{
    if (projection_output == NULL || view_output == NULL ||
        target_position == NULL || forward_direction == NULL)
        return;

    if (camera_has_state)
    {
        target_position = smoothed_position;
        forward_direction = smoothed_forward;
    }

    const CameraDefinition* definition = &camera_definitions[active_profile];

    float forward_x = forward_direction[0];
    float forward_y = forward_direction[1];
    float forward_z = forward_direction[2];
    const float forward_length = sqrtf(
        forward_x * forward_x + forward_y * forward_y +
        forward_z * forward_z);

    if (forward_length < 0.0001f || !isfinite(forward_length))
    {
        forward_x = 0.0f;
        forward_y = 0.0f;
        forward_z = -1.0f;
    }
    else
    {
        forward_x /= forward_length;
        forward_y /= forward_length;
        forward_z /= forward_length;
    }

    const float horizontal_length = sqrtf(
        forward_x * forward_x + forward_z * forward_z);
    const float right_x = horizontal_length > 0.0001f
        ? -forward_z / horizontal_length : 1.0f;
    const float right_z = horizontal_length > 0.0001f
        ? forward_x / horizontal_length : 0.0f;
    float up_x = -right_z * forward_y;
    float up_y = right_z * forward_x - right_x * forward_z;
    float up_z = right_x * forward_y;
    const float up_length = sqrtf(up_x * up_x + up_y * up_y + up_z * up_z);
    if (up_length > 0.0001f)
    {
        up_x /= up_length;
        up_y /= up_length;
        up_z /= up_length;
    }

    const float shake = camera_speed_ratio * 0.035f;
    const float shake_x = sinf(camera_shake_phase * 1.31f) * shake;
    const float shake_y = cosf(camera_shake_phase * 1.77f) * shake * 0.55f;
    const C3D_FVec position = FVec4_New(
        target_position[0] - forward_x * definition->follow_distance +
            up_x * definition->follow_height + shake_x,
        target_position[1] - forward_y * definition->follow_distance +
            up_y * definition->follow_height + shake_y,
        target_position[2] - forward_z * definition->follow_distance +
            up_z * definition->follow_height,
        1.0f
    );
    const C3D_FVec target = FVec4_New(
        target_position[0] + forward_x * definition->look_ahead,
        target_position[1] + forward_y * definition->look_ahead + 0.25f,
        target_position[2] + forward_z * definition->look_ahead,
        1.0f
    );
    const C3D_FVec up = FVec4_New(up_x, up_y, up_z, 0.0f);

    C3D_Mtx view;
    C3D_Mtx projection;

    Mtx_LookAt(view_output, position, target, up, false);
    Mtx_PerspStereoTilt(
        projection_output,
        C3D_AngleFromDegrees(definition->field_of_view + camera_speed_ratio * 6.0f),
        aspect_ratio,
        0.1f,
        500.0f,
        eye_offset,
        definition->stereo_focus,
        false
    );
}

void camera_build_follow_view_projection(C3D_Mtx* output,
                                         float eye_offset,
                                         float aspect_ratio,
                                         const float target_position[3],
                                         const float forward_direction[3])
{
    if (output == NULL)
        return;

    C3D_Mtx projection;
    C3D_Mtx view;
    camera_build_follow_matrices(&projection, &view, eye_offset,
                                 aspect_ratio, target_position,
                                 forward_direction);
    Mtx_Multiply(output, &projection, &view);
}
