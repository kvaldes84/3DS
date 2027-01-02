#include "npc.h"
#include "environment_state.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "track.h"
#include "vehicle.h"

typedef enum
{
    PROFILE_FLAT = 0,
    PROFILE_APPROACH,
    PROFILE_APEX,
    PROFILE_EXIT,
    PROFILE_BRAKING
} TestCurvatureProfile;

static VehicleState player_state;
static TestCurvatureProfile curvature_profile;

const VehicleState* vehicle_get_state(void)
{
    return &player_state;
}

float track_get_length(void)
{
    return 1000.0f;
}

float track_get_road_width(void)
{
    return 12.0f;
}

bool track_sample_curvature(float distance, float* curvature)
{
    if (curvature == NULL)
        return false;

    float wrapped = fmodf(distance, 1000.0f);
    if (wrapped < 0.0f)
        wrapped += 1000.0f;

    *curvature = 0.0f;
    switch (curvature_profile)
    {
        case PROFILE_APPROACH:
            if (wrapped >= 3.0f && wrapped <= 45.0f)
                *curvature = 0.006f;
            break;
        case PROFILE_APEX:
            if (wrapped <= 40.0f)
                *curvature = 0.006f;
            break;
        case PROFILE_EXIT:
            if (wrapped < 2.0f)
                *curvature = 0.006f;
            else if (wrapped < 7.0f)
                *curvature = 0.003f;
            break;
        case PROFILE_BRAKING:
            if (wrapped >= 2.0f && wrapped <= 10.0f)
                *curvature = 0.030f;
            break;
        case PROFILE_FLAT:
        default:
            break;
    }
    return true;
}

static void reset_scene(TestCurvatureProfile profile)
{
    memset(&player_state, 0, sizeof(player_state));
    curvature_profile = profile;
    npc_init();
    for (size_t i = 0u; i < NPC_OPPONENT_COUNT; i++)
        npc_set_grid_position(i, -100.0f - (float)i * 100.0f, -2.55f);
}

static const NpcState* get_rival_zero(void)
{
    return &npc_get_states()[0];
}

static void test_corner_braking(void)
{
    reset_scene(PROFILE_BRAKING);
    npc_set_grid_position(0u, 0.0f, -2.55f);
    npc_apply_collision(0u, 30.0f, 0.0f, 0.0f, 0.0f);
    npc_update(1.0f / 60.0f);

    const NpcState* rival = get_rival_zero();
    assert(rival->corner_braking);
    assert(rival->braking);
    assert(rival->target_speed < 30.0f);
    assert(rival->speed < 30.0f);
}


static void test_rain_reduces_npc_corner_speed(void)
{
    assert(environment_state_init(ENVIRONMENT_PRESET_CLEAR));
    reset_scene(PROFILE_BRAKING);
    npc_set_grid_position(0u, 0.0f, -2.55f);
    npc_apply_collision(0u, 30.0f, 0.0f, 0.0f, 0.0f);
    npc_update(1.0f / 60.0f);
    const float dry_target = get_rival_zero()->target_speed;

    assert(environment_state_init(ENVIRONMENT_PRESET_RAIN));
    reset_scene(PROFILE_BRAKING);
    npc_set_grid_position(0u, 0.0f, -2.55f);
    npc_apply_collision(0u, 30.0f, 0.0f, 0.0f, 0.0f);
    npc_update(1.0f / 60.0f);
    const float wet_target = get_rival_zero()->target_speed;
    assert(wet_target < dry_target);

    assert(environment_state_init(ENVIRONMENT_PRESET_CLEAR));
}

static void test_racing_line_phases(void)
{
    reset_scene(PROFILE_APPROACH);
    npc_set_grid_position(0u, 0.0f, -2.55f);
    npc_update(1.0f / 60.0f);
    const float approach_target = get_rival_zero()->target_lateral;
    assert(approach_target > -2.55f);

    reset_scene(PROFILE_APEX);
    npc_set_grid_position(0u, 0.0f, -2.55f);
    npc_update(1.0f / 60.0f);
    const float apex_target = get_rival_zero()->target_lateral;
    assert(apex_target < -2.55f);

    reset_scene(PROFILE_EXIT);
    npc_set_grid_position(0u, 0.0f, -2.55f);
    npc_update(1.0f / 60.0f);
    const float exit_target = get_rival_zero()->target_lateral;
    assert(exit_target > -2.55f);
}

static void test_overtaking_and_defending(void)
{
    reset_scene(PROFILE_FLAT);
    player_state.distance = 110.0f;
    player_state.lateral_offset = -2.55f;
    player_state.speed = 0.0f;
    npc_set_grid_position(0u, 100.0f, -2.55f);
    npc_apply_collision(0u, 30.0f, 0.0f, 0.0f, 0.0f);
    npc_update(1.0f / 60.0f);
    assert(get_rival_zero()->overtaking);
    assert(get_rival_zero()->target_lateral > -2.55f);

    reset_scene(PROFILE_FLAT);
    player_state.distance = 94.0f;
    player_state.lateral_offset = -2.55f;
    player_state.speed = 40.0f;
    npc_set_grid_position(0u, 100.0f, -2.55f);
    npc_apply_collision(0u, 30.0f, 0.0f, 0.0f, 0.0f);
    npc_update(1.0f / 60.0f);
    assert(get_rival_zero()->defending);
    assert(fabsf(get_rival_zero()->target_lateral + 2.55f) < 0.05f);
}

static void test_following_braking_and_recovery(void)
{
    reset_scene(PROFILE_FLAT);
    player_state.distance = 500.0f;
    npc_set_grid_position(0u, 100.0f, -2.55f);
    npc_set_grid_position(1u, 107.0f, -2.55f);
    npc_set_grid_position(2u, 106.0f, 0.25f);
    npc_apply_collision(0u, 30.0f, 0.0f, 0.0f, 0.0f);
    npc_apply_collision(1u, 10.0f, 0.0f, 0.0f, 0.0f);
    npc_apply_collision(2u, 10.0f, 0.0f, 0.0f, 0.0f);
    npc_update(1.0f / 60.0f);
    assert(!get_rival_zero()->overtaking);
    assert(get_rival_zero()->braking);
    assert(get_rival_zero()->target_speed < 10.0f);

    reset_scene(PROFILE_FLAT);
    npc_set_grid_position(0u, 0.0f, 4.5f);
    npc_update(1.0f / 60.0f);
    assert(get_rival_zero()->target_lateral <= 3.85f);
    assert(get_rival_zero()->lateral_offset < 4.5f);
}

static void test_stable_racer_ids_and_elimination(void)
{
    reset_scene(PROFILE_FLAT);
    const NpcState* states = npc_get_states();
    assert(states[0].racer_id == 1u);
    assert(states[0].profile_id == 0u);
    assert(states[6].racer_id == 7u);
    assert(states[6].profile_id == 6u);

    assert(npc_eliminate_racer(3u));
    assert(npc_get_count() == 6u);
    states = npc_get_states();
    for (size_t i = 0u; i < npc_get_count(); i++)
        assert(states[i].racer_id != 3u);

    bool found_seven = false;
    for (size_t i = 0u; i < npc_get_count(); i++)
    {
        if (states[i].racer_id == 7u)
        {
            found_seven = true;
            assert(states[i].profile_id == 6u);
        }
    }
    assert(found_seven);
    assert(!npc_eliminate_racer(3u));
    assert(npc_eliminate_racer(7u));
    assert(npc_get_count() == 5u);

    npc_update(1.0f / 60.0f);
    states = npc_get_states();
    for (size_t i = 0u; i < npc_get_count(); i++)
        assert(states[i].racer_id != 3u && states[i].racer_id != 7u);
}

static void test_distinct_personality_tuning(void)
{
    reset_scene(PROFILE_FLAT);
    npc_update(1.0f / 60.0f);
    const NpcState* states = npc_get_states();
    assert(fabsf(states[0].target_speed - states[4].target_speed) > 0.1f);
    assert(states[0].target_lateral != states[3].target_lateral);
}

int main(void)
{
    test_corner_braking();
    test_rain_reduces_npc_corner_speed();
    test_racing_line_phases();
    test_overtaking_and_defending();
    test_following_braking_and_recovery();
    test_distinct_personality_tuning();
    test_stable_racer_ids_and_elimination();
    puts("Opponent AI tests passed.");
    return 0;
}
