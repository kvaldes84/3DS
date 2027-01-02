#ifndef ARCADRACER_NPC_H
#define ARCADRACER_NPC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NPC_OPPONENT_COUNT 7u
#define NPC_RACER_COUNT (NPC_OPPONENT_COUNT + 1u)
#define NPC_TRAFFIC_COLOR_COUNT 6u

typedef enum
{
    NPC_COLOR_RED = 0,
    NPC_COLOR_YELLOW,
    NPC_COLOR_BLUE,
    NPC_COLOR_BLACK,
    NPC_COLOR_WHITE,
    NPC_COLOR_PURPLE,
    NPC_COLOR_CHAMPIONSHIP_GOLD,
    NPC_COLOR_DRIFT_CYAN,
    NPC_COLOR_COUNT
} NpcColor;

typedef struct
{
    uint8_t racer_id;
    uint8_t profile_id;
    float distance;
    float lateral_offset;
    float speed;
    float steering;
    float impact_lateral_speed;
    float target_speed;
    float target_lateral;
    bool braking;
    bool corner_braking;
    bool overtaking;
    bool defending;
    NpcColor color;
} NpcState;

void npc_init(void);
void npc_init_count(size_t opponent_count);
void npc_set_grid_position(size_t index, float distance, float lateral_offset);
void npc_update(float delta_time);
bool npc_eliminate_racer(uint8_t racer_id);
void npc_exit(void);
const NpcState* npc_get_states(void);
size_t npc_get_count(void);
unsigned npc_get_player_position(void);
void npc_apply_collision(size_t index,
                         float delta_forward_speed,
                         float delta_lateral_speed,
                         float distance_correction,
                         float lateral_correction);

#endif
