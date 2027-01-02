#include "environment_state.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define ENVIRONMENT_DAY_CYCLE_SECONDS 600.0f
#define ENVIRONMENT_TWO_PI 6.28318530718f

typedef struct
{
    float initial_time;
    float cloud_cover;
    float rain_intensity;
} EnvironmentPresetDefinition;

static const EnvironmentPresetDefinition preset_definitions[
    ENVIRONMENT_PRESET_COUNT] =
{
    { 0.25f, 0.08f, 0.00f }, /* Clear daytime */
    { 0.28f, 0.88f, 0.00f }, /* Overcast daytime */
    { 0.30f, 0.96f, 0.72f }, /* Rainy daytime */
    { 0.46f, 0.24f, 0.00f }, /* Dusk */
    { 0.75f, 0.12f, 0.00f }  /* Night */
};

static EnvironmentState environment_state;
static bool environment_initialized;

static float clamp_unit(float value)
{
    if (value < 0.0f)
        return 0.0f;
    if (value > 1.0f)
        return 1.0f;
    return value;
}

static float lerp(float a, float b, float amount)
{
    return a + (b - a) * amount;
}

static void update_derived_colours(void)
{
    static const float day_top[3] = { 0.16f, 0.31f, 0.55f };
    static const float day_horizon[3] = { 0.67f, 0.73f, 0.74f };
    static const float night_top[3] = { 0.012f, 0.020f, 0.055f };
    static const float night_horizon[3] = { 0.055f, 0.075f, 0.13f };
    static const float dusk_horizon[3] = { 0.78f, 0.36f, 0.19f };

    const float sun = sinf(environment_state.time_of_day *
                           ENVIRONMENT_TWO_PI);
    const float daylight = clamp_unit(sun);
    const float cloud_dim = 1.0f -
        environment_state.cloud_cover * 0.30f;
    const float rain_dim = 1.0f -
        environment_state.rain_intensity * 0.12f;
    const float ambient = (0.18f + daylight * 0.82f) *
                          cloud_dim * rain_dim;
    const float dusk = environment_state.preset == ENVIRONMENT_PRESET_DUSK
        ? 0.82f : 0.0f;
    const float overcast = 1.0f -
        environment_state.cloud_cover * 0.28f;

    environment_state.daylight = daylight;
    for (unsigned channel = 0u; channel < 3u; channel++)
    {
        const float top = lerp(night_top[channel], day_top[channel],
                               daylight);
        const float horizon_day = lerp(night_horizon[channel],
                                       day_horizon[channel], daylight);
        const float horizon = lerp(horizon_day, dusk_horizon[channel], dusk);

        environment_state.sky_top[channel] = top * overcast;
        environment_state.sky_horizon[channel] = horizon * overcast;
        environment_state.ambient_tint[channel] = ambient;
    }
}

bool environment_state_init(EnvironmentPreset preset)
{
    if (preset < ENVIRONMENT_PRESET_CLEAR ||
        preset >= ENVIRONMENT_PRESET_COUNT)
        return false;

    memset(&environment_state, 0, sizeof(environment_state));
    environment_state.preset = preset;
    environment_initialized = true;
    environment_state_reset();
    return true;
}

void environment_state_reset(void)
{
    if (!environment_initialized)
        return;

    const EnvironmentPresetDefinition* definition =
        &preset_definitions[environment_state.preset];
    environment_state.time_of_day = definition->initial_time;
    environment_state.cloud_cover = definition->cloud_cover;
    environment_state.rain_intensity = definition->rain_intensity;
    environment_state.elapsed_seconds = 0.0f;
    environment_state.paused = false;
    update_derived_colours();
}

void environment_state_update(float delta_seconds)
{
    if (!environment_initialized || environment_state.paused ||
        !isfinite(delta_seconds) || delta_seconds <= 0.0f)
        return;

    if (delta_seconds > 10.0f)
        delta_seconds = 10.0f;

    environment_state.elapsed_seconds += delta_seconds;
    environment_state.time_of_day +=
        delta_seconds / ENVIRONMENT_DAY_CYCLE_SECONDS;
    if (environment_state.time_of_day >= 1.0f)
        environment_state.time_of_day -= 1.0f;

    update_derived_colours();
}

void environment_state_set_paused(bool paused)
{
    if (environment_initialized)
        environment_state.paused = paused;
}

const EnvironmentState* environment_state_get(void)
{
    return environment_initialized ? &environment_state : NULL;
}

bool environment_state_is_initialized(void)
{
    return environment_initialized;
}

float environment_state_get_wet_grip_multiplier(void)
{
    if (!environment_initialized)
        return 1.0f;

    return 1.0f - clamp_unit(environment_state.rain_intensity) * 0.25f;
}
