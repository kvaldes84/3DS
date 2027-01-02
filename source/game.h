#ifndef ARCADERACER_GAME_H
#define ARCADERACER_GAME_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    GAME_STATE_MENU = 0,
    GAME_STATE_LOADING,
    GAME_STATE_COUNTDOWN,
    GAME_STATE_RACING,
    GAME_STATE_PAUSED,
    GAME_STATE_RESULTS,
    GAME_STATE_EXITING
} GameState;

bool game_init(void);
unsigned game_update(float frame_delta, uint32_t keys_down);
void game_draw(float slider);
void game_exit(void);
bool game_is_running(void);
GameState game_get_state(void);

#endif
