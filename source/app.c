#include <3ds.h>
#include <stdio.h>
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

    /*
     * Keep the temporary circuit selector on the top screen. The bottom
     * screen belongs to the Citro2D driving HUD and must not be initialized
     * as a console.
     */
    consoleInit(GFX_TOP, NULL);

    /*
     * Do not interpret the button used to launch the .3dsx as a menu choice.
     * Wait for a neutral controller state before accepting selector input.
     */
    printf("ARCADE RACER\n\n");
    printf("Release buttons to continue...\n");
    while (aptMainLoop())
    {
        hidScanInput();
        if (hidKeysHeld() == 0)
            break;
        gspWaitForVBlank();
    }

    int selected_track = 0;
    bool start_game = false;

    while (aptMainLoop() && !start_game)
    {
        hidScanInput();
        const u32 down = hidKeysDown();

        if ((down & KEY_START) != 0)
            break;
        if ((down & KEY_UP) != 0 || (down & KEY_LEFT) != 0)
            selected_track = 0;
        if ((down & KEY_DOWN) != 0 || (down & KEY_RIGHT) != 0)
            selected_track = 1;
        if ((down & KEY_A) != 0)
            start_game = true;

        consoleClear();
        printf("ARCADE RACER\n\n");
        printf("SELECT CIRCUIT\n\n");
        printf("%s North Ridge Circuit\n",
               selected_track == 0 ? ">" : " ");
        printf("%s Long Beach 1983\n\n",
               selected_track == 1 ? ">" : " ");
        printf("UP / DOWN: SELECT\n");
        printf("A: START RACE\n");
        printf("START: QUIT\n");
        gspWaitForVBlank();
    }

    if (!start_game ||
        !track_select(selected_track == 0 ?
                      "north_ridge_circuit" : "long_beach_1983"))
    {
        gfxExit();
        osSetSpeedupEnable(false);
        return;
    }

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
