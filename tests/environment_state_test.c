#include "environment_state.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static void test_initialization_and_clear_preset(void)
{
    assert(!environment_state_is_initialized());
    assert(environment_state_get() == NULL);
    assert(!environment_state_init((EnvironmentPreset)99));

    assert(environment_state_init(ENVIRONMENT_PRESET_CLEAR));
    const EnvironmentState* state = environment_state_get();
    assert(state != NULL);
    assert(state->preset == ENVIRONMENT_PRESET_CLEAR);
    assert(state->rain_intensity == 0.0f);
    assert(fabsf(environment_state_get_wet_grip_multiplier() - 1.0f)
           < 0.001f);
    assert(state->cloud_cover < 0.1f);
    assert(state->daylight > 0.99f);
    assert(state->elapsed_seconds == 0.0f);
}

static void test_deterministic_time_and_pause(void)
{
    assert(environment_state_init(ENVIRONMENT_PRESET_CLEAR));
    const EnvironmentState* state = environment_state_get();
    const float initial_time = state->time_of_day;

    environment_state_update(10.0f);
    assert(fabsf(state->elapsed_seconds - 10.0f) < 0.0001f);
    assert(state->time_of_day > initial_time);

    environment_state_set_paused(true);
    const float paused_time = state->time_of_day;
    environment_state_update(5.0f);
    assert(state->time_of_day == paused_time);
    assert(state->elapsed_seconds == 10.0f);

    environment_state_set_paused(false);
    environment_state_update(NAN);
    environment_state_update(-1.0f);
    assert(state->elapsed_seconds == 10.0f);

    environment_state_update(10.0f);
    assert(fabsf(state->elapsed_seconds - 20.0f) < 0.0001f);
    environment_state_reset();
    assert(state->elapsed_seconds == 0.0f);
    assert(fabsf(state->time_of_day - initial_time) < 0.0001f);
    assert(!state->paused);
}

static void test_weather_presets(void)
{
    assert(environment_state_init(ENVIRONMENT_PRESET_OVERCAST));
    const EnvironmentState* state = environment_state_get();
    assert(state->cloud_cover > 0.8f);
    assert(state->rain_intensity == 0.0f);
    const float overcast_top = state->sky_top[0];

    assert(environment_state_init(ENVIRONMENT_PRESET_RAIN));
    state = environment_state_get();
    assert(state->rain_intensity > 0.7f);
    assert(state->cloud_cover > 0.9f);
    assert(fabsf(environment_state_get_wet_grip_multiplier() - 0.82f)
           < 0.001f);
    assert(state->sky_top[0] < overcast_top);

    assert(environment_state_init(ENVIRONMENT_PRESET_DUSK));
    state = environment_state_get();
    assert(state->sky_horizon[0] > state->sky_horizon[2]);

    assert(environment_state_init(ENVIRONMENT_PRESET_NIGHT));
    state = environment_state_get();
    assert(state->daylight < 0.001f);
    assert(state->sky_top[2] < 0.06f);
}

static void test_large_delta_is_bounded(void)
{
    assert(environment_state_init(ENVIRONMENT_PRESET_CLEAR));
    const EnvironmentState* state = environment_state_get();
    environment_state_update(1000.0f);
    assert(fabsf(state->elapsed_seconds - 10.0f) < 0.0001f);
    assert(state->time_of_day >= 0.0f && state->time_of_day < 1.0f);
}

int main(void)
{
    test_initialization_and_clear_preset();
    test_deterministic_time_and_pause();
    test_weather_presets();
    test_large_delta_is_bounded();
    puts("Environment-state tests passed.");
    return 0;
}
