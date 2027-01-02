#ifndef ARCADRACER_HUD_H
#define ARCADRACER_HUD_H

#include <stdbool.h>

bool hud_init(void);
void hud_draw(float slider);
void hud_set_paused(bool paused);
void hud_exit(void);

#endif
