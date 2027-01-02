#ifndef ARCADERACER_ENVIRONMENT_STATE_H
#define ARCADERACER_ENVIRONMENT_STATE_H

#include <stdbool.h>

typedef enum
{
    ENVIRONMENT_PRESET_CLEAR = 0,
    ENVIRONMENT_PRESET_OVERCAST,
    ENVIRONMENT_PRESET_RAIN,
    ENVIRONMENT_PRESET_DUSK,
    ENVIRONMENT_PRESET_NIGHT,
    ENVIRONMENT_PRESET_COUNT
} EnvironmentPreset;

typedef struct
{
    EnvironmentPreset preset;
    float time_of_day;
    float cloud_cover;
    float rain_intensity;
    float daylight;
    float ambient_tint[3];
    float sky_top[3];
    float sky_horizon[3];
    float elapsed_seconds;
    bool paused;
} EnvironmentState;

bool environment_state_init(EnvironmentPreset preset);
void environment_state_reset(void);
void environment_state_update(float delta_seconds);
void environment_state_set_paused(bool paused);
const EnvironmentState* environment_state_get(void);
bool environment_state_is_initialized(void);
float environment_state_get_wet_grip_multiplier(void);

#endif
