#include "collision.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "npc.h"
#include "track.h"
#include "vehicle.h"

static VehicleState player_state;
static NpcState opponent_states[NPC_OPPONENT_COUNT];

const VehicleState* vehicle_get_state(void)
{
    return &player_state;
}

const VehicleDefinition* vehicle_get_definition(VehicleModelId model_id)
{
    static const VehicleDefinition definition =
    {
        "Test", "Test",
        45.0f, 16.5f, 32.0f, 9.0f, 2.55f,
        13.0f, 0.52f, 0.22f, 2.15f, 0.95f
    };
    (void)model_id;
    return &definition;
}

void vehicle_apply_collision(float delta_forward_speed,
                             float delta_lateral_speed,
                             float heading_impulse,
                             float distance_correction,
                             float lateral_correction)
{
    const float course = player_state.heading_angle - player_state.slip_angle;
    float forward = player_state.speed * cosf(course) + delta_forward_speed;
    float lateral = player_state.speed * sinf(course) + delta_lateral_speed;
    if (forward < 0.0f)
        forward = 0.0f;
    player_state.speed = sqrtf(forward * forward + lateral * lateral);
    player_state.lateral_speed = lateral;
    player_state.heading_angle =
        atan2f(lateral, fmaxf(forward, 0.01f)) + heading_impulse;
    player_state.distance += distance_correction;
    player_state.lateral_offset += lateral_correction;
}

const NpcState* npc_get_states(void)
{
    return opponent_states;
}

size_t npc_get_count(void)
{
    return NPC_OPPONENT_COUNT;
}

void npc_apply_collision(size_t index,
                         float delta_forward_speed,
                         float delta_lateral_speed,
                         float distance_correction,
                         float lateral_correction)
{
    if (index >= NPC_OPPONENT_COUNT)
        return;
    NpcState* npc = &opponent_states[index];
    npc->speed = fmaxf(0.0f, npc->speed + delta_forward_speed);
    npc->impact_lateral_speed += delta_lateral_speed;
    npc->distance += distance_correction;
    npc->lateral_offset += lateral_correction;
}

float track_get_length(void)
{
    return 1000.0f;
}

float track_get_road_width(void)
{
    return 12.0f;
}

float track_get_shoulder_width(void)
{
    return 1.5f;
}

static void reset_scene(void)
{
    memset(&player_state, 0, sizeof(player_state));
    memset(opponent_states, 0, sizeof(opponent_states));
    collision_init();
}

static void test_no_contact(void)
{
    reset_scene();
    player_state.distance = 100.0f;
    player_state.speed = 20.0f;
    opponent_states[0].distance = 140.0f;
    opponent_states[0].speed = 5.0f;

    collision_update(1.0f / 60.0f);
    float intensity = 0.0f;
    float pan = 0.0f;
    assert(!collision_consume_event(&intensity, &pan));
    assert(player_state.speed == 20.0f);
}

static void test_player_npc_rear_impact(void)
{
    reset_scene();
    player_state.distance = 100.0f;
    player_state.speed = 20.0f;
    opponent_states[0].distance = 103.0f;
    opponent_states[0].speed = 5.0f;

    collision_update(1.0f / 60.0f);
    float intensity = 0.0f;
    float pan = 0.0f;
    assert(collision_consume_event(&intensity, &pan));
    assert(intensity > 0.2f);
    assert(player_state.speed < 20.0f);
    assert(opponent_states[0].speed > 5.0f);

    collision_update(1.0f / 60.0f);
    assert(!collision_consume_event(&intensity, &pan));
}

static void test_player_npc_side_impact(void)
{
    reset_scene();
    player_state.distance = 100.0f;
    player_state.speed = 10.0f;
    opponent_states[0].distance = 100.0f;
    opponent_states[0].lateral_offset = 1.4f;
    opponent_states[0].speed = 10.0f;
    opponent_states[0].impact_lateral_speed = -4.0f;

    collision_update(1.0f / 60.0f);
    float intensity = 0.0f;
    float pan = 0.0f;
    assert(collision_consume_event(&intensity, &pan));
    assert(player_state.lateral_speed < 0.0f);
    assert(opponent_states[0].impact_lateral_speed > -4.0f);
    assert(pan > 0.0f);
}

static void test_barrier_impact_and_shoulder_recovery(void)
{
    reset_scene();
    player_state.lateral_offset = 8.0f;
    player_state.speed = 20.0f;
    player_state.lateral_speed = 4.0f;
    player_state.heading_angle = atan2f(4.0f, 20.0f);

    collision_update(1.0f / 60.0f);
    float intensity = 0.0f;
    float pan = 0.0f;
    assert(collision_consume_event(&intensity, &pan));
    assert(player_state.lateral_offset < 8.0f);
    assert(player_state.speed < 20.0f);
    assert(player_state.lateral_speed < 0.0f);

    reset_scene();
    player_state.lateral_offset = 6.5f;
    player_state.speed = 20.0f;
    player_state.lateral_speed = 3.0f;
    player_state.heading_angle = atan2f(3.0f, 20.0f);
    collision_update(1.0f / 60.0f);
    assert(player_state.lateral_speed < 3.0f);
    assert(!collision_consume_event(&intensity, &pan));
}

static void test_npc_to_npc_impact(void)
{
    reset_scene();
    opponent_states[0].distance = 100.0f;
    opponent_states[0].speed = 20.0f;
    opponent_states[1].distance = 103.0f;
    opponent_states[1].speed = 5.0f;

    collision_update(1.0f / 60.0f);
    assert(opponent_states[0].speed < 20.0f);
    assert(opponent_states[1].speed > 5.0f);
}

int main(void)
{
    test_no_contact();
    test_player_npc_rear_impact();
    test_player_npc_side_impact();
    test_barrier_impact_and_shoulder_recovery();
    test_npc_to_npc_impact();
    puts("Collision system tests passed.");
    return 0;
}
