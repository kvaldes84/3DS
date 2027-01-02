#include "race.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "npc.h"
#include "track.h"
#include "vehicle.h"

static VehicleState player_state;
static NpcState opponents[NPC_OPPONENT_COUNT];
static size_t active_opponent_count = NPC_OPPONENT_COUNT;

void vehicle_init(void)
{
    memset(&player_state, 0, sizeof(player_state));
    player_state.lap = 1u;
}

void vehicle_set_grid_position(float distance, float lateral_offset)
{
    vehicle_init();
    player_state.distance = distance;
    player_state.lateral_offset = lateral_offset;
}

const VehicleState* vehicle_get_state(void)
{
    return &player_state;
}

void npc_init_count(size_t opponent_count)
{
    active_opponent_count = opponent_count > NPC_OPPONENT_COUNT
        ? NPC_OPPONENT_COUNT : opponent_count;
    memset(opponents, 0, sizeof(opponents));
    for (size_t i = 0u; i < active_opponent_count; i++)
    {
        opponents[i].racer_id = (uint8_t)(i + 1u);
        opponents[i].profile_id = (uint8_t)i;
    }
}

void npc_init(void)
{
    npc_init_count(NPC_OPPONENT_COUNT);
}

void npc_set_grid_position(size_t index, float distance, float lateral_offset)
{
    if (index >= active_opponent_count)
        return;
    opponents[index].distance = distance;
    opponents[index].lateral_offset = lateral_offset;
}

const NpcState* npc_get_states(void)
{
    return opponents;
}

bool npc_eliminate_racer(uint8_t racer_id)
{
    for (size_t i = 0u; i < active_opponent_count; i++)
    {
        if (opponents[i].racer_id != racer_id)
            continue;
        const size_t last = active_opponent_count - 1u;
        if (i != last)
            opponents[i] = opponents[last];
        active_opponent_count--;
        return true;
    }
    return false;
}

size_t npc_get_count(void)
{
    return active_opponent_count;
}

float track_get_length(void)
{
    return 1000.0f;
}

float track_get_road_width(void)
{
    return 12.0f;
}

static void advance_countdown(void)
{
    for (unsigned i = 0; i < 12u; i++)
        race_update(0.25f);
}

static void test_starting_grid_and_countdown(void)
{
    assert(race_init());
    assert(race_get_state() == RACE_STATE_COUNTDOWN);
    assert(player_state.distance == 0.0f);
    assert(opponents[0].distance == -6.0f);
    assert(opponents[1].distance == -6.0f);
    assert(opponents[6].distance == -24.0f);

    const RaceSnapshot* snapshot = race_get_snapshot();
    assert(snapshot->countdown_display == 3);
    race_update(1.0f);
    assert(race_get_snapshot()->countdown_display == 2);
    race_update(1.0f);
    assert(race_get_snapshot()->countdown_display == 1);
    race_update(1.0f);
    assert(race_get_state() == RACE_STATE_RUNNING);
    assert(race_get_snapshot()->countdown_display == 0);
    race_update(0.5f);
    race_update(0.25f);
    assert(race_get_snapshot()->countdown_display == -1);
}

static void test_checkpoints_lap_timing_and_finish(void)
{
    assert(race_init());
    advance_countdown();

    player_state.distance = 250.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_snapshot()->checkpoint == 1u);

    player_state.distance = 500.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_snapshot()->checkpoint == 2u);

    player_state.distance = 750.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_snapshot()->checkpoint == 3u);

    player_state.distance = 1000.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_snapshot()->current_lap == 2u);
    assert(race_get_snapshot()->last_lap_time > 0.0f);

    player_state.distance = 3000.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_state() == RACE_STATE_FINISHED);
    assert(race_get_snapshot()->current_lap == 3u);
    assert(race_get_snapshot()->finish_time > 0.0f);
    assert(race_get_snapshot()->best_lap_time > 0.0f);
}

static void test_standings_and_restart(void)
{
    assert(race_init());
    opponents[0].distance = 100.0f;
    opponents[1].distance = 50.0f;
    race_update(0.1f);

    size_t count = 0u;
    const RaceStanding* standings = race_get_standings(&count);
    assert(count == NPC_RACER_COUNT);
    assert(!standings[0].is_player);
    assert(standings[0].racer_id == 1u);
    assert(standings[0].position == 1u);
    assert(standings[2].is_player);
    assert(race_get_snapshot()->position == 3u);

    assert(race_restart());
    assert(race_get_state() == RACE_STATE_COUNTDOWN);
    assert(player_state.distance == 0.0f);
    assert(opponents[0].distance == -6.0f);
}


static void test_time_trial_mode(void)
{
    assert(race_init_mode(GAME_MODE_TIME_TRIAL));
    assert(race_get_snapshot()->mode == GAME_MODE_TIME_TRIAL);
    assert(race_get_snapshot()->total_laps == 1u);
    assert(npc_get_count() == 0u);

    size_t count = 0u;
    (void)race_get_standings(&count);
    assert(count == 1u);

    advance_countdown();
    player_state.distance = 1000.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_state() == RACE_STATE_FINISHED);
    assert(race_get_snapshot()->current_lap == 1u);
    assert(race_get_snapshot()->finish_time > 0.0f);
    assert(race_restart());
    assert(race_get_snapshot()->mode == GAME_MODE_TIME_TRIAL);
    assert(npc_get_count() == 0u);
}

static void test_sprint_mode(void)
{
    assert(race_init_mode(GAME_MODE_SPRINT));
    assert(race_get_snapshot()->mode == GAME_MODE_SPRINT);
    assert(race_get_snapshot()->total_laps == 1u);
    assert(npc_get_count() == NPC_OPPONENT_COUNT);

    size_t count = 0u;
    (void)race_get_standings(&count);
    assert(count == NPC_RACER_COUNT);

    advance_countdown();
    player_state.distance = 1000.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_state() == RACE_STATE_FINISHED);
    assert(race_get_snapshot()->current_lap == 1u);
    assert(race_get_snapshot()->finish_time > 0.0f);
    assert(race_restart());
    assert(race_get_snapshot()->mode == GAME_MODE_SPRINT);
    assert(npc_get_count() == NPC_OPPONENT_COUNT);
}

static void test_elimination_mode(void)
{
    assert(race_init_mode(GAME_MODE_ELIMINATION));
    assert(race_get_snapshot()->mode == GAME_MODE_ELIMINATION);
    assert(race_get_snapshot()->total_laps == NPC_RACER_COUNT - 1u);
    assert(npc_get_count() == NPC_OPPONENT_COUNT);

    advance_countdown();
    player_state.distance = 1000.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_state() == RACE_STATE_RUNNING);
    assert(npc_get_count() == NPC_OPPONENT_COUNT - 1u);

    size_t count = 0u;
    const RaceStanding* standings = race_get_standings(&count);
    assert(count == NPC_RACER_COUNT - 1u);
    for (size_t i = 0u; i < count; i++)
        assert(standings[i].racer_id != 7u);

    for (size_t i = 0u; i < npc_get_count(); i++)
        opponents[i].distance = 2500.0f + (float)i;
    player_state.distance = 2000.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_state() == RACE_STATE_FINISHED);
    assert(race_get_snapshot()->player_eliminated);
    assert(race_get_snapshot()->position == NPC_RACER_COUNT - 1u);
    assert(race_restart());
    assert(!race_get_snapshot()->player_eliminated);
    assert(npc_get_count() == NPC_OPPONENT_COUNT);
}

static void test_drift_challenge_scoring(void)
{
    assert(race_init_mode(GAME_MODE_DRIFT_CHALLENGE));
    assert(race_get_snapshot()->mode == GAME_MODE_DRIFT_CHALLENGE);
    assert(race_get_snapshot()->total_laps == 1u);
    assert(npc_get_count() == 0u);

    advance_countdown();
    player_state.speed = 25.0f;
    player_state.slip_angle = 0.25f;
    player_state.drift_amount = 0.65f;
    for (unsigned i = 0u; i < 24u; i++)
        race_update(0.1f);

    const uint32_t score_before_collision = race_get_snapshot()->drift_score;
    assert(score_before_collision > 0u);
    assert(race_get_snapshot()->drift_combo >= 2u);
    assert(race_get_snapshot()->drift_best_combo >= 2u);

    race_register_collision(0.8f);
    assert(race_get_snapshot()->drift_combo == 0u);
    assert(race_get_snapshot()->drift_score < score_before_collision);

    /* Recover controlled drift before testing a separate spinout penalty. */
    player_state.slip_angle = 0.25f;
    player_state.drift_amount = 0.65f;
    race_update(0.1f);
    const uint32_t score_before_spinout =
        race_get_snapshot()->drift_score;
    player_state.slip_angle = 0.55f;
    player_state.drift_amount = 1.0f;
    race_update(0.1f);
    assert(race_get_snapshot()->drift_score < score_before_spinout);

    /* Re-establish control so the off-road event is a distinct penalty. */
    player_state.slip_angle = 0.25f;
    player_state.drift_amount = 0.65f;
    race_update(0.1f);
    const uint32_t score_before_offroad =
        race_get_snapshot()->drift_score;
    player_state.lateral_offset = 6.0f;
    race_update(0.1f);
    assert(race_get_snapshot()->drift_score < score_before_offroad);

    player_state.lateral_offset = 0.0f;
    player_state.slip_angle = 0.25f;
    player_state.drift_amount = 0.65f;
    for (unsigned i = 0u; i < 4u; i++)
        race_update(0.1f);
    assert(race_get_snapshot()->drift_score > 0u);

    player_state.distance = 1000.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_state() == RACE_STATE_FINISHED);
    assert(race_get_snapshot()->current_lap == 1u);
    assert(race_get_snapshot()->drift_score > 0u);
    assert(race_restart());
    assert(race_get_snapshot()->drift_score == 0u);
    assert(race_get_snapshot()->drift_combo == 0u);
    assert(npc_get_count() == 0u);
}

static void test_championship_mode_configuration(void)
{
    assert(race_init_mode(GAME_MODE_CHAMPIONSHIP));
    assert(race_get_snapshot()->total_laps == 3u);
    assert(npc_get_count() == NPC_OPPONENT_COUNT);
    assert(race_get_snapshot()->mode == GAME_MODE_CHAMPIONSHIP);
}

static void test_endless_mode(void)
{
    assert(race_init_mode(GAME_MODE_ENDLESS));
    assert(race_get_snapshot()->mode == GAME_MODE_ENDLESS);
    assert(race_get_snapshot()->total_laps == 0u);
    assert(race_get_snapshot()->checkpoint_count == 0u);
    assert(npc_get_count() == NPC_OPPONENT_COUNT);

    advance_countdown();
    player_state.distance = 5200.0f;
    race_update(1.0f / 60.0f);
    assert(race_get_state() == RACE_STATE_RUNNING);
    assert(race_get_snapshot()->distance == 5200.0f);
    assert(race_get_snapshot()->current_lap == 0u);
}

int main(void)
{
    test_starting_grid_and_countdown();
    test_checkpoints_lap_timing_and_finish();
    test_standings_and_restart();
    test_time_trial_mode();
    test_sprint_mode();
    test_elimination_mode();
    test_drift_challenge_scoring();
    test_championship_mode_configuration();
    test_endless_mode();
    puts("Race framework tests passed.");
    return 0;
}
