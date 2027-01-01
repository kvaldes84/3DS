#include <3ds.h>
#include <citro3d.h>

#include "app.h"
#include "input.h"
#include "render.h"
#include "hud.h"
#include "vehicle.h"
#include "camera.h"
#include "track.h"

#define VEHICLE_FIXED_STEP (1.0f / 60.0f)
#define MAX_FRAME_DELTA 0.25f

void app_run(void)
{
    gfxInitDefault();
    osSetSpeedupEnable(true);
    gfxSet3D(true);

    if (!render_init())
    {
        render_exit();
        gfxExit();
        osSetSpeedupEnable(false);
        return;
    }

    if (!hud_init())
    {
        hud_exit();
        render_exit();
        gfxExit();
        return;
    }

    vehicle_init();

    u64 previous_time = osGetTime();
    float simulation_accumulator = 0.0f;

    while (aptMainLoop())
    {
        hidScanInput();

        const u32 keys_down = hidKeysDown();
        if ((keys_down & KEY_START) != 0)
            break;

        input_update();

        const u64 current_time = osGetTime();
        float frame_delta = (float)(current_time - previous_time) / 1000.0f;
        previous_time = current_time;

        if (frame_delta > MAX_FRAME_DELTA)
            frame_delta = MAX_FRAME_DELTA;

        simulation_accumulator += frame_delta;

        while (simulation_accumulator >= VEHICLE_FIXED_STEP)
        {
            vehicle_update(input_get_state(), VEHICLE_FIXED_STEP);
            simulation_accumulator -= VEHICLE_FIXED_STEP;
        }

        TrackPose camera_pose;
        if (vehicle_get_track_pose(&camera_pose))
            camera_update(camera_pose.position, camera_pose.forward,
                          vehicle_get_state()->speed, frame_delta);

        const float slider = osGet3DSliderState();

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        render_draw(slider);
        hud_draw(slider);
        C3D_FrameEnd(0);
    }

    hud_exit();
    render_exit();
    gfxExit();
    osSetSpeedupEnable(false);
}
