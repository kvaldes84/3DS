#include "game.h"

#include <3ds.h>
#include <citro3d.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "camera.h"
#include "collision.h"
#include "environment_state.h"
#include "hud.h"
#include "input.h"
#include "menu.h"
#include "npc.h"
#include "race.h"
#include "render.h"
#include "save.h"
#include "track.h"
#include "vehicle.h"

#define GAME_FIXED_STEP (1.0f / 60.0f)
#define GAME_MAX_FRAME_DELTA 0.25f
#define GAME_CHAMPIONSHIP_ROUNDS 5u

static const char* const game_track_ids[GAME_CHAMPIONSHIP_ROUNDS] =
{
    "north_ridge_circuit",
    "long_beach_1983",
    "laguna_seca_1987",
    "mesa_run_desert",
    "silverpine_pass"
};

static const uint32_t championship_points_table[8] =
{
    10u, 8u, 6u, 5u, 4u, 3u, 2u, 1u
};

static GameState game_state = GAME_STATE_MENU;
static bool audio_ready;
static bool save_ready;
static bool render_attempted;
static bool hud_attempted;
static bool npc_initialized;
static float simulation_accumulator;
static GameMode active_mode = GAME_MODE_SINGLE_RACE;
static NpcColor active_color = NPC_COLOR_RED;
static EnvironmentPreset active_environment_preset = ENVIRONMENT_PRESET_CLEAR;
static char active_track_id[32];
static unsigned championship_start_track;
static unsigned championship_heat;
static uint32_t championship_points;
static uint32_t championship_positions[GAME_CHAMPIONSHIP_ROUNDS];
static uint32_t championship_racer_points[NPC_RACER_COUNT];
static bool championship_heat_scored;

static unsigned game_find_track_index(const char* track_id)
{
    if (track_id == NULL)
        return 0u;

    for (unsigned i = 0u; i < GAME_CHAMPIONSHIP_ROUNDS; i++)
    {
        if (strcmp(track_id, game_track_ids[i]) == 0)
            return i;
    }
    return 0u;
}

static void game_unload_track(void)
{
    race_exit();

    if (npc_initialized)
    {
        collision_exit();
        npc_exit();
        npc_initialized = false;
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
}

static bool game_load_track(const char* track_id)
{
    game_state = GAME_STATE_LOADING;
    if (!track_select(track_id))
        return false;
    (void)snprintf(active_track_id, sizeof(active_track_id), "%s",
                   track_id);
    if (audio_ready)
    {
        const unsigned track_index = game_find_track_index(track_id);
        const unsigned theme_index =
            (track_index + (unsigned)active_mode * 2u) % 3u;
        audio_prepare_race_theme(theme_index);
    }
    if (!environment_state_init(active_environment_preset))
        return false;

    render_attempted = true;
    if (!render_init())
        return false;

    hud_attempted = true;
    if (!hud_init())
        return false;

    render_set_player_color(active_color);
    if (!race_init_mode(active_mode))
        return false;

    npc_initialized = true;
    collision_init();
    simulation_accumulator = 0.0f;
    hud_set_paused(false);
    game_state = GAME_STATE_COUNTDOWN;
    return true;
}

static uint32_t game_championship_points(unsigned position)
{
    if (position == 0u)
        return 0u;
    if (position > 8u)
        position = 8u;
    return championship_points_table[position - 1u];
}

static void game_record_championship_heat(void)
{
    if (active_mode != GAME_MODE_CHAMPIONSHIP || championship_heat_scored)
        return;

    const RaceSnapshot* race = race_get_snapshot();
    if (race == NULL)
        return;

    const unsigned position = race->position;
    championship_positions[championship_heat] = position;

    size_t standing_count = 0u;
    const RaceStanding* standings =
        race_get_standings(&standing_count);
    for (size_t i = 0u; standings != NULL && i < standing_count; i++)
    {
        const unsigned racer = standings[i].is_player
            ? 0u : (unsigned)standings[i].racer_id;
        if (racer < NPC_RACER_COUNT)
            championship_racer_points[racer] +=
                game_championship_points(standings[i].position);
    }

    championship_points = championship_racer_points[0];
    championship_heat_scored = true;

    if (championship_heat + 1u == GAME_CHAMPIONSHIP_ROUNDS)
    {
        bool won = true;
        for (unsigned i = 1u; i < NPC_RACER_COUNT; i++)
        {
            if (championship_racer_points[i] >
                championship_racer_points[0])
            {
                won = false;
                break;
            }
        }
        if (save_ready)
        {
            (void)save_record_championship(championship_points, won);
            if (won)
                (void)save_unlock_paint_all(
                    SAVE_PAINT_CHAMPIONSHIP_GOLD);
        }
        hud_set_championship_summary(championship_points,
                                     championship_positions);
    }
}

static void game_record_race_result(void)
{
    if (!save_ready)
        return;

    const RaceSnapshot* race = race_get_snapshot();
    if (race == NULL)
        return;

    const unsigned track_index = game_find_track_index(active_track_id);
    const uint32_t finish_ms =
        (uint32_t)(race->finish_time * 1000.0f + 0.5f);
    const uint32_t best_lap_ms =
        (uint32_t)(race->best_lap_time * 1000.0f + 0.5f);

    if (active_mode == GAME_MODE_SINGLE_RACE)
    {
        (void)save_record_single(track_index, finish_ms, best_lap_ms,
                                 race->position);
    }
    else if (active_mode == GAME_MODE_SPRINT)
    {
        (void)save_record_sprint(track_index, finish_ms, race->position);
    }
    else if (active_mode == GAME_MODE_ELIMINATION)
    {
        (void)save_record_elimination(
            track_index, finish_ms, race->position,
            !race->player_eliminated);
    }
    else if (active_mode == GAME_MODE_DRIFT_CHALLENGE)
    {
        (void)save_record_drift(
            track_index, race->drift_score, race->drift_best_combo);
        if (race->drift_best_combo >= 5u)
            (void)save_unlock_paint_all(SAVE_PAINT_DRIFT_CYAN);
    }
    else if (active_mode == GAME_MODE_TIME_TRIAL)
    {
        (void)save_record_time_trial(
            track_index, (unsigned)vehicle_get_selected_model(),
            best_lap_ms, finish_ms);
    }
    else if (active_mode == GAME_MODE_CHAMPIONSHIP)
    {
        game_record_championship_heat();
    }
}

static bool game_advance_championship(void)
{
    if (championship_heat + 1u < GAME_CHAMPIONSHIP_ROUNDS)
    {
        championship_heat++;
        championship_heat_scored = false;
    }
    else
    {
        championship_heat = 0u;
        championship_points = 0u;
        championship_heat_scored = false;
        memset(championship_positions, 0,
               sizeof(championship_positions));
        memset(championship_racer_points, 0,
               sizeof(championship_racer_points));
    }

    const unsigned track_index =
        (championship_start_track + championship_heat) %
        GAME_CHAMPIONSHIP_ROUNDS;
    game_unload_track();
    return game_load_track(game_track_ids[track_index]);
}

bool game_init(void)
{
    char selected_track[32] = {0};
    NpcColor selected_color = NPC_COLOR_RED;
    VehicleModelId selected_vehicle = vehicle_get_selected_model();
    GameMode selected_mode = GAME_MODE_SINGLE_RACE;
    EnvironmentPreset selected_environment = ENVIRONMENT_PRESET_CLEAR;

    game_state = GAME_STATE_MENU;
    audio_ready = false;
    save_ready = save_init();
    if (save_ready)
    {
        const SaveData* saved = save_get_data();
        if (saved != NULL &&
            saved->selected_vehicle < VEHICLE_MODEL_COUNT &&
            save_is_vehicle_unlocked(saved->selected_vehicle))
        {
            selected_vehicle = (VehicleModelId)saved->selected_vehicle;
            if (saved->selected_paint[selected_vehicle] < NPC_COLOR_COUNT)
                selected_color =
                    (NpcColor)saved->selected_paint[selected_vehicle];
        }
    }
    render_attempted = false;
    hud_attempted = false;
    npc_initialized = false;
    simulation_accumulator = 0.0f;

    gfxSet3D(false);
    audio_ready = audio_init();
    if (audio_ready)
        audio_start_menu();

    if (!menu_run(selected_track, sizeof(selected_track),
                  &selected_vehicle, &selected_color, &selected_mode,
                  &selected_environment))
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
    if (save_ready)
        (void)save_set_selection((unsigned)selected_vehicle,
                                 (unsigned)selected_color);

    active_mode = selected_mode;
    active_color = selected_color;
    active_environment_preset = selected_environment;
    (void)snprintf(active_track_id, sizeof(active_track_id), "%s",
                   selected_track);
    championship_start_track = game_find_track_index(active_track_id);
    championship_heat = 0u;
    championship_points = 0u;
    championship_heat_scored = false;
    memset(championship_positions, 0, sizeof(championship_positions));
    memset(championship_racer_points, 0,
           sizeof(championship_racer_points));

    gfxSet3D(true);
    if (!game_load_track(active_track_id))
    {
        game_state = GAME_STATE_EXITING;
        return false;
    }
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
        if ((keys_down & KEY_A) != 0u)
        {
            if (active_mode == GAME_MODE_CHAMPIONSHIP)
            {
                if (audio_ready)
                    audio_stop_race();
                if (!game_advance_championship())
                    game_state = GAME_STATE_EXITING;
            }
            else if (race_restart())
            {
                collision_init();
                environment_state_reset();
                simulation_accumulator = 0.0f;
                hud_set_paused(false);
                if (audio_ready)
                {
                    audio_stop_race();
                    audio_set_paused(false);
                }
                game_state = GAME_STATE_COUNTDOWN;
            }
        }
        return 0u;
    }

    if ((keys_down & KEY_SELECT) != 0u)
    {
        const bool pause = game_state == GAME_STATE_RACING;
        game_state = pause ? GAME_STATE_PAUSED : GAME_STATE_RACING;
        if (audio_ready)
            audio_set_paused(pause);
        environment_state_set_paused(pause);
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
                &collision_intensity, &collision_pan))
        {
            race_register_collision(collision_intensity);
            if (audio_ready)
                audio_play_collision(collision_intensity, collision_pan);
        }

        race_update(GAME_FIXED_STEP);
        environment_state_update(GAME_FIXED_STEP);
        simulation_accumulator -= GAME_FIXED_STEP;
        simulation_steps++;

        if (race_get_state() == RACE_STATE_FINISHED)
        {
            game_state = GAME_STATE_RESULTS;
            simulation_accumulator = 0.0f;
            game_record_race_result();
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
    if (save_ready && active_mode == GAME_MODE_ENDLESS && npc_initialized)
    {
        const RaceSnapshot* race = race_get_snapshot();
        if (race != NULL && race->distance > 0.0f &&
            race->elapsed_time > 0.0f)
        {
            const unsigned track_index = game_find_track_index(active_track_id);
            const uint32_t distance_m =
                (uint32_t)(race->distance + 0.5f);
            const uint32_t elapsed_ms =
                (uint32_t)(race->elapsed_time * 1000.0f + 0.5f);
            (void)save_record_endless(track_index, distance_m, elapsed_ms);
        }
    }

    game_unload_track();

    if (save_ready)
    {
        save_exit();
        save_ready = false;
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
