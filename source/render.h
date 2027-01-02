#ifndef ARCADRACER_RENDER_H
#define ARCADRACER_RENDER_H

#include <3ds.h>
#include <stdbool.h>

#include "npc.h"

bool render_init(void);
void render_set_player_color(NpcColor color);
void render_draw(float slider);
void render_exit(void);

#endif
