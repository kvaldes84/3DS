#ifndef ARCADERACER_RACE_H
#define ARCADERACER_RACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "game_mode.h"

typedef enum
{
    RACE_STATE_GRID = 0,
    RACE_STATE_COUNTDOWN,
    RACE_STATE_RUNNING,
    RACE_STATE_FINISHED
} RaceState;

typedef struct
{
    GameMode mode;
    RaceState state;
    float distance;
    float elapsed_time;
    float current_lap_time;
    float last_lap_time;
    float best_lap_time;
    float finish_time;
    float countdown_remaining;
    uint32_t current_lap;
    uint32_t total_laps;
    uint32_t position;
    bool player_eliminated;
    uint32_t drift_score;
    uint32_t drift_combo;
    uint32_t drift_best_combo;
    uint32_t checkpoint;
    uint32_t checkpoint_count;
    int countdown_display;
} RaceSnapshot;

typedef struct
{
    uint8_t racer_id;
    bool is_player;
    float distance;
    uint32_t position;
} RaceStanding;

bool race_init(void);
bool race_init_mode(GameMode mode);
bool race_restart(void);
void race_update(float delta_time);
void race_register_collision(float intensity);
const RaceSnapshot* race_get_snapshot(void);
const RaceStanding* race_get_standings(size_t* out_count);
RaceState race_get_state(void);
void race_exit(void);

#endif
