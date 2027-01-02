#ifndef ARCADERACER_COLLISION_H
#define ARCADERACER_COLLISION_H

#include <stdbool.h>

void collision_init(void);
void collision_update(float delta_time);
bool collision_consume_event(float* out_intensity, float* out_pan);
void collision_exit(void);

#endif
