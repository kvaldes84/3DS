#include <3ds.h>
#include <citro3d.h>

#include "app.h"
#include "audio.h"
#include "input.h"
#include "render.h"
#include "hud.h"
#include "menu.h"
#include "vehicle.h"
#include "npc.h"
#include "camera.h"
#include "track.h"

#define VEHICLE_FIXED_STEP (1.0f / 60.0f)
#define MAX_FRAME_DELTA 0.25f

void app_run(void)
{
    gfxInitDefault();
    osSetSpeedupEnable(true);

    /* The graphical menu uses the top screen in 2D mode. */
    gfxSet3D(false);
    char selected_track[32] = {0};
    NpcColor selected_color = NPC_COLOR_RED;
    if (!menu_run(selected_track, sizeof(selected_track), &selected_color) ||
        !track_select(selected_track))
    {
        gfxExit();
        osSetSpeedupEnable(false);
        return;
    }

    const bool audio_started = audio_init();
    gfxSet3D(true);

    if (!render_init())
    {
        render_exit();
        if (audio_started)
            audio_exit();
        gfxExit();
        osSetSpeedupEnable(false);
        return;
    }

    if (!hud_init())
    {
        hud_exit();
        render_exit();
        if (audio_started)
            audio_exit();
        gfxExit();
        osSetSpeedupEnable(false);
        return;
    }

    render_set_player_color(selected_color);
    vehicle_init();
    npc_init();
    if (audio_started)
        audio_start_race();

    u64 previous_time = osGetTime();
    float simulation_accumulator = 0.0f;
    bool race_paused = false;

    while (aptMainLoop())
    {
        hidScanInput();

        const u32 keys_down = hidKeysDown();
        if ((keys_down & KEY_START) != 0)
            break;

        if ((keys_down & KEY_SELECT) != 0)
        {
            race_paused = !race_paused;
            if (audio_started)
                audio_set_paused(race_paused);
            hud_set_paused(race_paused);
            simulation_accumulator = 0.0f;
        }

        input_update();

        const u64 current_time = osGetTime();
        float frame_delta = (float)(current_time - previous_time) / 1000.0f;
        previous_time = current_time;

        if (frame_delta > MAX_FRAME_DELTA)
            frame_delta = MAX_FRAME_DELTA;

        if (!race_paused)
        {
            simulation_accumulator += frame_delta;

            while (simulation_accumulator >= VEHICLE_FIXED_STEP)
            {
                vehicle_update(input_get_state(), VEHICLE_FIXED_STEP);
                npc_update(VEHICLE_FIXED_STEP);

                float collision_intensity = 0.0f;
                float collision_pan = 0.0f;
                if (npc_consume_player_collision_event(
                        &collision_intensity, &collision_pan) && audio_started)
                    audio_play_collision(collision_intensity, collision_pan);

                simulation_accumulator -= VEHICLE_FIXED_STEP;
            }

            TrackPose camera_pose;
            if (vehicle_get_track_pose(&camera_pose))
                camera_update(camera_pose.position, camera_pose.forward,
                              vehicle_get_state()->speed, frame_delta);

            if (audio_started)
                audio_update(vehicle_get_state(), npc_get_states(),
                             npc_get_count());
        }

        const float slider = osGet3DSliderState();

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        render_draw(slider);
        hud_draw(slider);
        C3D_FrameEnd(0);
    }

    npc_exit();
    if (audio_started)
        audio_exit();
    hud_exit();
    render_exit();
    gfxExit();
    osSetSpeedupEnable(false);
}
