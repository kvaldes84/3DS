#ifndef ARCADRACER_NPC_H
#define ARCADRACER_NPC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NPC_OPPONENT_COUNT 7u
#define NPC_RACER_COUNT (NPC_OPPONENT_COUNT + 1u)

typedef enum
{
    NPC_COLOR_RED = 0,
    NPC_COLOR_YELLOW,
    NPC_COLOR_BLUE,
    NPC_COLOR_BLACK,
    NPC_COLOR_WHITE,
    NPC_COLOR_COUNT
} NpcColor;

typedef struct
{
    float distance;
    float lateral_offset;
    float speed;
    float steering;
    bool braking;
    NpcColor color;
} NpcState;

void npc_init(void);
void npc_update(float delta_time);
void npc_exit(void);
const NpcState* npc_get_states(void);
size_t npc_get_count(void);
unsigned npc_get_player_position(void);
bool npc_consume_player_collision_event(float* out_intensity,
                                        float* out_pan);

#endif
