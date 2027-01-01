#ifndef ARCADRACER_INPUT_H
#define ARCADRACER_INPUT_H

#include <stdbool.h>

typedef struct
{
    bool accelerate;
    bool brake;
    bool headlights_toggle;
    float steering;
} InputState;

void input_update(void);
const InputState* input_get_state(void);

#endif
