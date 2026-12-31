#include "camera.h"

typedef struct
{
    float position[3];
    float target[3];
    float field_of_view;
    float stereo_focus;
} CameraDefinition;

/*
 * Camera coordinates are world-space. The initial scene is authored around
 * the origin, so the default profile preserves the validated test framing.
 * Alternate profiles are available to the renderer and later camera controls.
 */
static const CameraDefinition camera_definitions[CAMERA_PROFILE_COUNT] =
{
    {
        { 0.00f, 0.00f,  0.00f },
        { 0.00f, 0.00f, -1.00f },
        55.0f,
        3.0f
    },
    {
        { 0.00f, -0.12f, 0.05f },
        { 0.00f, -0.10f, -1.00f },
        50.0f,
        3.0f
    },
    {
        { 0.00f, 0.22f, 0.10f },
        { 0.00f, -0.08f, -1.00f },
        58.0f,
        3.5f
    }
};

static CameraProfile active_profile = CAMERA_PROFILE_CHASE;

void camera_init(void)
{
    active_profile = CAMERA_PROFILE_CHASE;
}

bool camera_set_profile(CameraProfile profile)
{
    if (profile < CAMERA_PROFILE_CHASE || profile >= CAMERA_PROFILE_COUNT)
        return false;

    active_profile = profile;
    return true;
}

CameraProfile camera_get_profile(void)
{
    return active_profile;
}

void camera_build_view_projection(C3D_Mtx* output, float eye_offset, float aspect_ratio)
{
    const CameraDefinition* definition = &camera_definitions[active_profile];
    C3D_Mtx view;
    C3D_Mtx projection;

    const C3D_FVec position = FVec4_New(
        definition->position[0],
        definition->position[1],
        definition->position[2],
        1.0f
    );
    const C3D_FVec target = FVec4_New(
        definition->target[0],
        definition->target[1],
        definition->target[2],
        1.0f
    );
    const C3D_FVec up = FVec4_New(0.0f, 1.0f, 0.0f, 0.0f);

    Mtx_LookAt(&view, position, target, up, false);
    Mtx_PerspStereoTilt(
        &projection,
        C3D_AngleFromDegrees(definition->field_of_view),
        aspect_ratio,
        0.1f,
        100.0f,
        eye_offset,
        definition->stereo_focus,
        false
    );

    Mtx_Multiply(output, &projection, &view);
}
