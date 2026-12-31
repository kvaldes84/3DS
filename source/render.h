#ifndef ARCADRACER_RENDER_H
#define ARCADRACER_RENDER_H

#include <3ds.h>
#include <stdbool.h>

bool render_init(void);
void render_draw(float slider);
void render_exit(void);

#endif
