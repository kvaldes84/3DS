#include "race.h"

#include <math.h>
#include <string.h>

#include "npc.h"
#include "track.h"
#include "vehicle.h"

#define RACE_TOTAL_LAPS 3u
#define RACE_TIME_TRIAL_LAPS 1u
#define RACE_ELIMINATION_LAPS (NPC_RACER_COUNT - 1u)
#define RACE_CHECKPOINT_COUNT 3u
#define RACE_COUNTDOWN_SECONDS 3.0f
#define RACE_GO_DISPLAY_SECONDS 0.75f
#define RACE_GRID_ROW_SPACING 6.0f
#define RACE_GRID_LANE_OFFSET 1.35f

static const float checkpoint_fractions[RACE_CHECKPOINT_COUNT] = {
    0.25f, 0.50f, 0.75f
};

typedef struct
{
    RaceState state;
    GameMode mode;
    float track_length;
    float countdown_remaining;
    float go_display_remaining;
    float elapsed_time;
    float lap_start_time;
    float last_lap_time;
    float best_lap_time;
    float finish_time;
    uint32_t completed_laps;
    uint32_t total_laps;
    uint32_t checkpoint_index;
    uint32_t checkpoint_lap;
    uint32_t position;
    bool player_eliminated;
    uint32_t drift_score;
    uint32_t drift_combo;
    uint32_t drift_best_combo;
    float drift_combo_seconds;
    float drift_score_fraction;
    bool drift_penalty_latched;
} RaceManager;

static RaceManager race_manager;
static RaceSnapshot race_snapshot;
static RaceStanding race_standings[NPC_RACER_COUNT];
static size_t race_standing_count;

static void update_standings(void)
{
    const VehicleState* player = vehicle_get_state();
    const NpcState* opponents = npc_get_states();
    if (player == NULL)
        return;

    race_standing_count = 0u;
    race_standings[race_standing_count++] = (RaceStanding) {
        .racer_id = 0u, .is_player = true,
        .distance = player->distance, .position = 1u
    };

    const size_t opponent_count = npc_get_count();
    if (opponents != NULL)
    {
        for (size_t i = 0; i < opponent_count &&
                           race_standing_count < NPC_RACER_COUNT; i++)
        {
            race_standings[race_standing_count++] = (RaceStanding) {
                .racer_id = opponents[i].racer_id, .is_player = false,
                .distance = opponents[i].distance, .position = 1u
            };
        }
    }

    for (size_t i = 1u; i < race_standing_count; i++)
    {
        const RaceStanding key = race_standings[i];
        size_t j = i;
        while (j > 0u &&
               key.distance > race_standings[j - 1u].distance)
        {
            race_standings[j] = race_standings[j - 1u];
            j--;
        }
        race_standings[j] = key;
    }

    for (size_t i = 0u; i < race_standing_count; i++)
    {
        race_standings[i].position = (uint32_t)(i + 1u);
        if (race_standings[i].is_player)
            race_manager.position = (uint32_t)(i + 1u);
    }
}

static float next_checkpoint_distance(void)
{
    if (race_manager.checkpoint_index < RACE_CHECKPOINT_COUNT)
    {
        return (float)race_manager.checkpoint_lap *
                   race_manager.track_length +
               checkpoint_fractions[race_manager.checkpoint_index] *
                   race_manager.track_length;
    }
    return (float)(race_manager.checkpoint_lap + 1u) *
           race_manager.track_length;
}

static void update_snapshot(void)
{
    race_snapshot.mode = race_manager.mode;
    race_snapshot.state = race_manager.state;
    const VehicleState* player = vehicle_get_state();
    race_snapshot.distance = player != NULL ? player->distance : 0.0f;
    race_snapshot.elapsed_time = race_manager.elapsed_time;
    race_snapshot.current_lap_time =
        race_manager.state == RACE_STATE_FINISHED
            ? race_manager.last_lap_time
            : fmaxf(0.0f, race_manager.elapsed_time -
                           race_manager.lap_start_time);
    race_snapshot.last_lap_time = race_manager.last_lap_time;
    race_snapshot.best_lap_time = race_manager.best_lap_time;
    race_snapshot.finish_time = race_manager.finish_time;
    race_snapshot.countdown_remaining =
        race_manager.countdown_remaining;
    race_snapshot.current_lap =
        race_manager.completed_laps < race_manager.total_laps
            ? race_manager.completed_laps + 1u
            : race_manager.total_laps;
    race_snapshot.total_laps = race_manager.total_laps;
    race_snapshot.position = race_manager.position;
    race_snapshot.player_eliminated = race_manager.player_eliminated;
    race_snapshot.drift_score = race_manager.drift_score;
    race_snapshot.drift_combo = race_manager.drift_combo;
    race_snapshot.drift_best_combo = race_manager.drift_best_combo;
    race_snapshot.checkpoint = race_manager.checkpoint_index;
    race_snapshot.checkpoint_count = race_manager.total_laps > 0u
        ? RACE_CHECKPOINT_COUNT + 1u : 0u;

    if (race_manager.state == RACE_STATE_COUNTDOWN)
    {
        if (race_manager.countdown_remaining > 2.0f)
            race_snapshot.countdown_display = 3;
        else if (race_manager.countdown_remaining > 1.0f)
            race_snapshot.countdown_display = 2;
        else if (race_manager.countdown_remaining > 0.0f)
            race_snapshot.countdown_display = 1;
        else
            race_snapshot.countdown_display = 0;
    }
    else if (race_manager.state == RACE_STATE_RUNNING &&
             race_manager.go_display_remaining > 0.0f)
        race_snapshot.countdown_display = 0;
    else
        race_snapshot.countdown_display = -1;
}

bool race_init(void)
{
    return race_init_mode(GAME_MODE_SINGLE_RACE);
}

bool race_init_mode(GameMode mode)
{
    const float track_length = track_get_length();
    if (track_length <= 0.0f || (unsigned)mode >= GAME_MODE_COUNT)
        return false;

    memset(&race_manager, 0, sizeof(race_manager));
    memset(&race_snapshot, 0, sizeof(race_snapshot));
    memset(race_standings, 0, sizeof(race_standings));
    race_standing_count = 0u;

    race_manager.mode = mode;
    race_manager.track_length = track_length;
    race_manager.total_laps =
        (mode == GAME_MODE_TIME_TRIAL || mode == GAME_MODE_SPRINT ||
         mode == GAME_MODE_DRIFT_CHALLENGE)
            ? RACE_TIME_TRIAL_LAPS
            : (mode == GAME_MODE_ELIMINATION
                ? RACE_ELIMINATION_LAPS
                : (mode == GAME_MODE_ENDLESS ? 0u : RACE_TOTAL_LAPS));
    race_manager.state = RACE_STATE_GRID;
    race_manager.countdown_remaining = RACE_COUNTDOWN_SECONDS;

    npc_init_count((mode == GAME_MODE_TIME_TRIAL ||
                    mode == GAME_MODE_DRIFT_CHALLENGE)
                       ? 0u : NPC_OPPONENT_COUNT);
    vehicle_set_grid_position(0.0f, 0.0f);

    const size_t opponent_count = npc_get_count();
    for (size_t i = 0u; i < opponent_count; i++)
    {
        const float row = (float)(i / 2u);
        const float lane = (i % 2u == 0u)
            ? -RACE_GRID_LANE_OFFSET : RACE_GRID_LANE_OFFSET;
        npc_set_grid_position(
            i, -RACE_GRID_ROW_SPACING * (row + 1.0f), lane);
    }

    race_manager.state = RACE_STATE_COUNTDOWN;
    update_standings();
    update_snapshot();
    return true;
}

bool race_restart(void)
{
    return race_init_mode(race_manager.mode);
}

static void process_checkpoints(void)
{
    const VehicleState* player = vehicle_get_state();
    if (player == NULL)
        return;

    while (race_manager.state == RACE_STATE_RUNNING &&
           player->distance + 0.001f >= next_checkpoint_distance())
    {
        if (race_manager.checkpoint_index < RACE_CHECKPOINT_COUNT)
        {
            race_manager.checkpoint_index++;
            continue;
        }

        race_manager.completed_laps++;
        race_manager.last_lap_time =
            race_manager.elapsed_time - race_manager.lap_start_time;
        if (race_manager.last_lap_time > 0.0f &&
            (race_manager.best_lap_time <= 0.0f ||
             race_manager.last_lap_time < race_manager.best_lap_time))
            race_manager.best_lap_time = race_manager.last_lap_time;

        race_manager.lap_start_time = race_manager.elapsed_time;
        race_manager.checkpoint_index = 0u;
        race_manager.checkpoint_lap++;

        if (race_manager.mode == GAME_MODE_ELIMINATION)
        {
            update_standings();
            if (race_standing_count <= 1u)
            {
                race_manager.state = RACE_STATE_FINISHED;
                race_manager.finish_time = race_manager.elapsed_time;
                return;
            }

            const RaceStanding last = race_standings[race_standing_count - 1u];
            if (last.is_player)
            {
                race_manager.player_eliminated = true;
                race_manager.position = last.position;
                race_manager.state = RACE_STATE_FINISHED;
                race_manager.finish_time = race_manager.elapsed_time;
                return;
            }

            if (!npc_eliminate_racer(last.racer_id))
            {
                race_manager.state = RACE_STATE_FINISHED;
                race_manager.finish_time = race_manager.elapsed_time;
                return;
            }

            update_standings();
            if (race_standing_count <= 1u)
            {
                race_manager.state = RACE_STATE_FINISHED;
                race_manager.position = 1u;
                race_manager.finish_time = race_manager.elapsed_time;
            }
            return;
        }

        if (race_manager.completed_laps >= race_manager.total_laps)
        {
            race_manager.state = RACE_STATE_FINISHED;
            race_manager.finish_time = race_manager.elapsed_time;
        }
    }
}

static void update_drift_score(float delta_time)
{
    if (race_manager.mode != GAME_MODE_DRIFT_CHALLENGE)
        return;

    const VehicleState* player = vehicle_get_state();
    if (player == NULL)
        return;

    const float slip = fabsf(player->slip_angle);
    const float road_limit = track_get_road_width() * 0.5f - 1.0f;
    const bool on_road = fabsf(player->lateral_offset) <= road_limit;
    const bool controlled_drift = on_road &&
        player->speed >= 13.0f &&
        slip >= 0.14f && slip <= 0.48f &&
        player->drift_amount >= 0.35f;

    if (controlled_drift)
    {
        race_manager.drift_penalty_latched = false;
        race_manager.drift_combo_seconds += delta_time;
        uint32_t combo = 1u +
            (uint32_t)(race_manager.drift_combo_seconds / 2.0f);
        if (combo > 5u)
            combo = 5u;
        race_manager.drift_combo = combo;
        if (combo > race_manager.drift_best_combo)
            race_manager.drift_best_combo = combo;

        const float points = (player->speed * 0.75f + slip * 100.0f) *
            delta_time * (float)combo;
        race_manager.drift_score_fraction += points;
        const uint32_t whole_points =
            (uint32_t)race_manager.drift_score_fraction;
        race_manager.drift_score += whole_points;
        race_manager.drift_score_fraction -= (float)whole_points;
        return;
    }

    if (!on_road || slip > 0.50f)
    {
        if (!race_manager.drift_penalty_latched)
        {
            race_manager.drift_score =
                race_manager.drift_score > 100u
                    ? race_manager.drift_score - 100u : 0u;
            race_manager.drift_penalty_latched = true;
        }
        race_manager.drift_combo_seconds = 0.0f;
    }
    else if (player->speed < 8.0f)
        race_manager.drift_combo_seconds = 0.0f;
    else
    {
        race_manager.drift_combo_seconds -= delta_time * 2.0f;
        if (race_manager.drift_combo_seconds < 0.0f)
            race_manager.drift_combo_seconds = 0.0f;
    }

    if (race_manager.drift_combo_seconds <= 0.0f)
        race_manager.drift_combo = 0u;
    else
    {
        uint32_t combo = 1u +
            (uint32_t)(race_manager.drift_combo_seconds / 2.0f);
        race_manager.drift_combo = combo > 5u ? 5u : combo;
    }
}

void race_register_collision(float intensity)
{
    if (race_manager.mode != GAME_MODE_DRIFT_CHALLENGE ||
        !isfinite(intensity) || intensity <= 0.0f)
        return;

    const float bounded = fminf(1.0f, intensity);
    const uint32_t penalty = (uint32_t)(bounded * 150.0f);
    race_manager.drift_score =
        race_manager.drift_score > penalty
            ? race_manager.drift_score - penalty : 0u;
    race_manager.drift_score_fraction = 0.0f;
    race_manager.drift_combo_seconds = 0.0f;
    race_manager.drift_combo = 0u;
    race_manager.drift_penalty_latched = true;
    update_snapshot();
}

void race_update(float delta_time)
{
    if (!isfinite(delta_time) || delta_time <= 0.0f ||
        delta_time > 1.0f)
        return;

    if (race_manager.state == RACE_STATE_COUNTDOWN)
    {
        race_manager.countdown_remaining -= delta_time;
        if (race_manager.countdown_remaining <= 0.0f)
        {
            race_manager.countdown_remaining = 0.0f;
            race_manager.elapsed_time = 0.0f;
            race_manager.lap_start_time = 0.0f;
            race_manager.completed_laps = 0u;
            race_manager.checkpoint_index = 0u;
            race_manager.checkpoint_lap = 0u;
            race_manager.go_display_remaining =
                RACE_GO_DISPLAY_SECONDS;
            race_manager.state = RACE_STATE_RUNNING;
        }
    }
    else if (race_manager.state == RACE_STATE_RUNNING)
    {
        race_manager.elapsed_time += delta_time;
        if (race_manager.go_display_remaining > 0.0f)
        {
            race_manager.go_display_remaining -= delta_time;
            if (race_manager.go_display_remaining < 0.0f)
                race_manager.go_display_remaining = 0.0f;
        }
        if (race_manager.mode == GAME_MODE_DRIFT_CHALLENGE)
            update_drift_score(delta_time);
        if (race_manager.mode != GAME_MODE_ENDLESS)
            process_checkpoints();
    }

    update_standings();
    update_snapshot();
}

const RaceSnapshot* race_get_snapshot(void)
{
    return &race_snapshot;
}

const RaceStanding* race_get_standings(size_t* out_count)
{
    if (out_count != NULL)
        *out_count = race_standing_count;
    return race_standings;
}

RaceState race_get_state(void)
{
    return race_manager.state;
}

void race_exit(void)
{
    memset(&race_manager, 0, sizeof(race_manager));
    memset(&race_snapshot, 0, sizeof(race_snapshot));
    memset(race_standings, 0, sizeof(race_standings));
    race_standing_count = 0u;
}
