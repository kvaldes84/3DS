#include "game.h"

#include <3ds.h>
#include <citro3d.h>
#include <math.h>

#include "audio.h"
#include "camera.h"
#include "collision.h"
#include "hud.h"
#include "input.h"
#include "menu.h"
#include "npc.h"
#include "race.h"
#include "render.h"
#include "track.h"
#include "vehicle.h"

#define GAME_FIXED_STEP (1.0f / 60.0f)
#define GAME_MAX_FRAME_DELTA 0.25f

static GameState game_state = GAME_STATE_MENU;
static bool audio_ready;
static bool render_attempted;
static bool hud_attempted;
static bool npc_initialized;
static float simulation_accumulator;

bool game_init(void)
{
    char selected_track[32] = {0};
    NpcColor selected_color = NPC_COLOR_RED;
    VehicleModelId selected_vehicle = vehicle_get_selected_model();
    GameMode selected_mode = GAME_MODE_SINGLE_RACE;

    game_state = GAME_STATE_MENU;
    audio_ready = false;
    render_attempted = false;
    hud_attempted = false;
    npc_initialized = false;
    simulation_accumulator = 0.0f;

    gfxSet3D(false);
    audio_ready = audio_init();
    if (audio_ready)
        audio_start_menu();

    if (!menu_run(selected_track, sizeof(selected_track),
                  &selected_vehicle, &selected_color, &selected_mode))
    {
        game_state = GAME_STATE_EXITING;
        return false;
    }

    if (audio_ready)
        audio_stop_menu();

    if (!vehicle_set_selected_model(selected_vehicle))
    {
        game_state = GAME_STATE_EXITING;
        return false;
    }

    game_state = GAME_STATE_LOADING;
    if (!track_select(selected_track))
    {
        game_state = GAME_STATE_EXITING;
        return false;
    }

    gfxSet3D(true);

    render_attempted = true;
    if (!render_init())
    {
        game_state = GAME_STATE_EXITING;
        return false;
    }

    hud_attempted = true;
    if (!hud_init())
    {
        game_state = GAME_STATE_EXITING;
        return false;
    }

    render_set_player_color(selected_color);
    if (!race_init_mode(selected_mode))
    {
        game_state = GAME_STATE_EXITING;
        return false;
    }
    npc_initialized = true;
    collision_init();

    game_state = GAME_STATE_COUNTDOWN;
    return true;
}

unsigned game_update(float frame_delta, uint32_t keys_down)
{
    if (game_state == GAME_STATE_EXITING ||
        game_state == GAME_STATE_MENU ||
        game_state == GAME_STATE_LOADING)
        return 0u;

    if ((keys_down & KEY_START) != 0u)
    {
        game_state = GAME_STATE_EXITING;
        return 0u;
    }

    input_update();

    if (!isfinite(frame_delta) || frame_delta <= 0.0f)
        return 0u;
    if (frame_delta > GAME_MAX_FRAME_DELTA)
        frame_delta = GAME_MAX_FRAME_DELTA;

    if (game_state == GAME_STATE_COUNTDOWN)
    {
        race_update(frame_delta);
        if (race_get_state() == RACE_STATE_RUNNING)
        {
            game_state = GAME_STATE_RACING;
            if (audio_ready)
                audio_start_race();
        }
        return 0u;
    }

    if (game_state == GAME_STATE_RESULTS)
    {
        if ((keys_down & KEY_A) != 0u && race_restart())
        {
            collision_init();
            simulation_accumulator = 0.0f;
            hud_set_paused(false);
            if (audio_ready)
            {
                audio_stop_race();
                audio_set_paused(false);
            }
            game_state = GAME_STATE_COUNTDOWN;
        }
        return 0u;
    }

    if ((keys_down & KEY_SELECT) != 0u)
    {
        const bool pause = game_state == GAME_STATE_RACING;
        game_state = pause ? GAME_STATE_PAUSED : GAME_STATE_RACING;
        if (audio_ready)
            audio_set_paused(pause);
        hud_set_paused(pause);
        simulation_accumulator = 0.0f;
    }

    if (game_state != GAME_STATE_RACING)
        return 0u;

    simulation_accumulator += frame_delta;
    unsigned simulation_steps = 0u;

    while (simulation_accumulator >= GAME_FIXED_STEP)
    {
        vehicle_update(input_get_state(), GAME_FIXED_STEP);
        npc_update(GAME_FIXED_STEP);
        collision_update(GAME_FIXED_STEP);

        float collision_intensity = 0.0f;
        float collision_pan = 0.0f;
        if (collision_consume_event(
                &collision_intensity, &collision_pan) && audio_ready)
            audio_play_collision(collision_intensity, collision_pan);

        race_update(GAME_FIXED_STEP);
        simulation_accumulator -= GAME_FIXED_STEP;
        simulation_steps++;

        if (race_get_state() == RACE_STATE_FINISHED)
        {
            game_state = GAME_STATE_RESULTS;
            simulation_accumulator = 0.0f;
            if (audio_ready)
                audio_stop_race();
            break;
        }
    }

    TrackPose camera_pose;
    if (vehicle_get_track_pose(&camera_pose))
        camera_update(camera_pose.position, camera_pose.forward,
                      vehicle_get_state()->speed, frame_delta);

    if (audio_ready && game_state == GAME_STATE_RACING)
        audio_update(vehicle_get_state(), npc_get_states(), npc_get_count());

    return simulation_steps;
}

void game_draw(float slider)
{
    if (game_state != GAME_STATE_COUNTDOWN &&
        game_state != GAME_STATE_RACING &&
        game_state != GAME_STATE_PAUSED &&
        game_state != GAME_STATE_RESULTS)
        return;

    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    render_draw(slider);
    hud_draw(slider);
    C3D_FrameEnd(0);
}

void game_exit(void)
{
    race_exit();

    if (npc_initialized)
    {
        collision_exit();
        npc_exit();
        npc_initialized = false;
    }

    if (audio_ready)
    {
        audio_exit();
        audio_ready = false;
    }

    if (hud_attempted)
    {
        hud_exit();
        hud_attempted = false;
    }

    if (render_attempted)
    {
        render_exit();
        render_attempted = false;
    }

    simulation_accumulator = 0.0f;
    game_state = GAME_STATE_EXITING;
}

bool game_is_running(void)
{
    return game_state == GAME_STATE_COUNTDOWN ||
           game_state == GAME_STATE_RACING ||
           game_state == GAME_STATE_PAUSED ||
           game_state == GAME_STATE_RESULTS;
}

GameState game_get_state(void)
{
    return game_state;
}
