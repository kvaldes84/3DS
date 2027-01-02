#ifndef ARCADRACER_AUDIO_H
#define ARCADRACER_AUDIO_H

#include <stdbool.h>
#include <stddef.h>

#include "npc.h"
#include "vehicle.h"

bool audio_init(void);
void audio_start_menu(void);
void audio_stop_menu(void);
void audio_prepare_race_theme(unsigned theme_index);
void audio_start_race(void);
void audio_update(const VehicleState* player,
                  const NpcState* opponents, size_t opponent_count);
void audio_play_collision(float intensity, float pan);
void audio_set_paused(bool paused);
void audio_stop_race(void);
void audio_exit(void);

#endif
