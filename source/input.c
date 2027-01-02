#include "input.h"

#include <3ds.h>

#define CIRCLE_PAD_MAX 156.0f
#define CIRCLE_PAD_DEADZONE 0.12f

static InputState current_input;

static float normalize_steering(float raw_value)
{
    float value = raw_value / CIRCLE_PAD_MAX;

    if (value > 1.0f)
        value = 1.0f;
    else if (value < -1.0f)
        value = -1.0f;

    if (value > -CIRCLE_PAD_DEADZONE && value < CIRCLE_PAD_DEADZONE)
        return 0.0f;

    if (value > 0.0f)
        return (value - CIRCLE_PAD_DEADZONE) / (1.0f - CIRCLE_PAD_DEADZONE);

    return (value + CIRCLE_PAD_DEADZONE) / (1.0f - CIRCLE_PAD_DEADZONE);
}

void input_update(void)
{
    const u32 keys_held = hidKeysHeld();
    const u32 keys_down = hidKeysDown();
    circlePosition circle_pad;
    hidCircleRead(&circle_pad);

    current_input.accelerate = (keys_held & KEY_A) != 0;
    current_input.brake = (keys_held & KEY_B) != 0;
    current_input.handbrake = (keys_held & KEY_Y) != 0;
    current_input.headlights_toggle = (keys_down & KEY_X) != 0;
    current_input.steering = normalize_steering((float)circle_pad.dx);

    if ((keys_held & KEY_DLEFT) != 0)
        current_input.steering = -1.0f;
    else if ((keys_held & KEY_DRIGHT) != 0)
        current_input.steering = 1.0f;
}

const InputState* input_get_state(void)
{
    return &current_input;
}
