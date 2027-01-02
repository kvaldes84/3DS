#ifndef ARCADRACER_HUD_H
#define ARCADRACER_HUD_H

#include <stdbool.h>
#include <stdint.h>

bool hud_init(void);
void hud_draw(float slider);
void hud_set_paused(bool paused);
void hud_set_championship_summary(uint32_t points,
                                  const uint32_t positions[4]);
void hud_exit(void);

#endif
