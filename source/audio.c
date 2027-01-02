#include "audio.h"

#include <3ds.h>
#include <math.h>
#include <string.h>

#define AUDIO_SAMPLE_RATE 22050.0f
#define AUDIO_LOOP_SAMPLES 4410u
#define AUDIO_ENGINE_CHANNEL 0
#define AUDIO_OPPONENT_CHANNEL 1
#define AUDIO_AMBIENCE_CHANNEL 2
#define AUDIO_TIRE_CHANNEL 3

typedef enum
{
    AUDIO_BUFFER_ENGINE = 0,
    AUDIO_BUFFER_OPPONENT,
    AUDIO_BUFFER_AMBIENCE,
    AUDIO_BUFFER_TIRE,
    AUDIO_BUFFER_COUNT
} AudioBufferId;

static s16* audio_samples[AUDIO_BUFFER_COUNT];
static ndspWaveBuf audio_wave_buffers[AUDIO_BUFFER_COUNT];
static bool audio_ready;
static bool ndsp_started;
static bool race_active;
static bool audio_paused;

static float clampf(float value, float minimum, float maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

static s16 sample_from_float(float value)
{
    value = clampf(value, -1.0f, 1.0f);
    return (s16)(value * 30000.0f);
}

static void generate_engine_loop(s16* output)
{
    /* 4410 samples contain exactly eleven cycles at 55 Hz, so the loop
       joins without a phase discontinuity. Harmonics make a compact,
       original arcade-engine tone without external copyrighted samples. */
    for (u32 i = 0; i < AUDIO_LOOP_SAMPLES; i++)
    {
        const float phase = 6.28318530718f * 11.0f *
            (float)i / (float)AUDIO_LOOP_SAMPLES;
        const float value =
            0.48f * sinf(phase) +
            0.25f * sinf(phase * 2.0f) +
            0.15f * sinf(phase * 3.0f) +
            0.08f * sinf(phase * 4.0f) +
            0.04f * sinf(phase * 6.0f);
        output[i] = sample_from_float(value * 0.58f);
    }
}

static void generate_ambience_loop(s16* output)
{
    /* Deterministic, low-level filtered wind/road wash. This is a subtle
       synthetic bed, not a substitute for recorded venue crowd samples. */
    u32 random_state = 0x4A3B2C1Du;
    float low_pass = 0.0f;
    for (u32 i = 0; i < AUDIO_LOOP_SAMPLES; i++)
    {
        random_state = random_state * 1664525u + 1013904223u;
        const float noise =
            (float)((random_state >> 16) & 0x7FFFu) / 16383.5f - 1.0f;
        low_pass += (noise - low_pass) * 0.035f;
        output[i] = sample_from_float(low_pass * 0.23f);
    }
}

static void generate_tire_loop(s16* output)
{
    for (u32 i = 0; i < AUDIO_LOOP_SAMPLES; i++)
    {
        const float phase = 6.28318530718f * 176.0f *
            (float)i / (float)AUDIO_LOOP_SAMPLES;
        const float rasp = sinf(phase) * 0.55f +
                           sinf(phase * 1.5f) * 0.22f +
                           sinf(phase * 2.0f) * 0.12f;
        output[i] = sample_from_float(rasp * 0.42f);
    }
}

static bool allocate_audio_buffer(AudioBufferId id)
{
    audio_samples[id] = (s16*)linearAlloc(
        AUDIO_LOOP_SAMPLES * sizeof(s16));
    if (audio_samples[id] == NULL)
        return false;

    memset(&audio_wave_buffers[id], 0, sizeof(ndspWaveBuf));
    audio_wave_buffers[id].data_pcm16 = audio_samples[id];
    audio_wave_buffers[id].nsamples = AUDIO_LOOP_SAMPLES;
    audio_wave_buffers[id].looping = true;
    audio_wave_buffers[id].status = NDSP_WBUF_FREE;
    return true;
}

static void configure_channel(int channel, AudioBufferId buffer,
                              float volume, float rate)
{
    float mix[12] = {0};
    mix[0] = volume;
    mix[1] = volume;
    ndspChnSetFormat(channel, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetInterp(channel, NDSP_INTERP_LINEAR);
    ndspChnSetRate(channel, rate);
    ndspChnSetMix(channel, mix);
    ndspChnWaveBufClear(channel);
    ndspChnWaveBufAdd(channel, &audio_wave_buffers[buffer]);
}

static void set_channel_volume(int channel, float volume)
{
    float mix[12] = {0};
    mix[0] = volume;
    mix[1] = volume;
    ndspChnSetMix(channel, mix);
}

bool audio_init(void)
{
    if (audio_ready)
        return true;

    if (R_FAILED(ndspInit()))
        return false;
    ndsp_started = true;

    if (!allocate_audio_buffer(AUDIO_BUFFER_ENGINE) ||
        !allocate_audio_buffer(AUDIO_BUFFER_OPPONENT) ||
        !allocate_audio_buffer(AUDIO_BUFFER_AMBIENCE) ||
        !allocate_audio_buffer(AUDIO_BUFFER_TIRE))
    {
        audio_exit();
        return false;
    }

    generate_engine_loop(audio_samples[AUDIO_BUFFER_ENGINE]);
    generate_engine_loop(audio_samples[AUDIO_BUFFER_OPPONENT]);
    generate_ambience_loop(audio_samples[AUDIO_BUFFER_AMBIENCE]);
    generate_tire_loop(audio_samples[AUDIO_BUFFER_TIRE]);

    for (unsigned i = 0; i < AUDIO_BUFFER_COUNT; i++)
        DSP_FlushDataCache(audio_samples[i],
                           AUDIO_LOOP_SAMPLES * sizeof(s16));

    audio_ready = true;
    ndspSetMasterVol(0.82f);
    return true;
}

void audio_start_race(void)
{
    if (!audio_ready)
        return;

    race_active = true;
    audio_paused = false;
    configure_channel(AUDIO_ENGINE_CHANNEL, AUDIO_BUFFER_ENGINE,
                      0.22f, AUDIO_SAMPLE_RATE);
    configure_channel(AUDIO_OPPONENT_CHANNEL, AUDIO_BUFFER_ENGINE,
                      0.0f, AUDIO_SAMPLE_RATE);
    configure_channel(AUDIO_AMBIENCE_CHANNEL, AUDIO_BUFFER_AMBIENCE,
                      0.075f, AUDIO_SAMPLE_RATE);
    configure_channel(AUDIO_TIRE_CHANNEL, AUDIO_BUFFER_TIRE,
                      0.0f, AUDIO_SAMPLE_RATE);
}

void audio_update(const VehicleState* player,
                  const NpcState* opponents, size_t opponent_count)
{
    if (!audio_ready || !race_active || audio_paused || player == NULL)
        return;

    const float speed_ratio = clampf(player->speed / 45.0f, 0.0f, 1.0f);
    const float engine_rate = AUDIO_SAMPLE_RATE *
        (0.78f + speed_ratio * 0.82f);
    ndspChnSetRate(AUDIO_ENGINE_CHANNEL, engine_rate);
    set_channel_volume(AUDIO_ENGINE_CHANNEL,
                       0.16f + speed_ratio * 0.13f);

    /* Wind/road wash rises with vehicle speed instead of masking the idle. */
    ndspChnSetRate(AUDIO_AMBIENCE_CHANNEL,
                   AUDIO_SAMPLE_RATE * (0.78f + speed_ratio * 0.48f));
    set_channel_volume(AUDIO_AMBIENCE_CHANNEL,
                       0.018f + speed_ratio * 0.060f);

    float nearest_distance = 100000.0f;
    float nearest_speed = 0.0f;
    for (size_t i = 0; i < opponent_count; i++)
    {
        const float distance = fabsf(opponents[i].distance - player->distance);
        if (distance < nearest_distance)
        {
            nearest_distance = distance;
            nearest_speed = opponents[i].speed;
        }
    }

    if (opponent_count > 0u && nearest_distance < 100.0f)
    {
        const float attenuation = 1.0f - nearest_distance / 100.0f;
        ndspChnSetRate(AUDIO_OPPONENT_CHANNEL,
            AUDIO_SAMPLE_RATE * (0.78f + nearest_speed / 45.0f * 0.82f));
        set_channel_volume(AUDIO_OPPONENT_CHANNEL,
                           attenuation * attenuation * 0.15f);
    }
    else
    {
        set_channel_volume(AUDIO_OPPONENT_CHANNEL, 0.0f);
    }

    /* Tire scrub is tied to high steering demand at racing speed, rather
       than playing continuously or reacting to steering at a standstill. */
    const float steering_demand = fabsf(player->steering);
    const float scrub = clampf((steering_demand - 0.58f) * 2.2f, 0.0f, 1.0f) *
                        clampf((player->speed - 18.0f) / 20.0f, 0.0f, 1.0f);
    set_channel_volume(AUDIO_TIRE_CHANNEL, scrub * 0.19f);
}

void audio_set_paused(bool paused)
{
    if (!audio_ready || !race_active)
        return;

    audio_paused = paused;
    const int channels[] = {
        AUDIO_ENGINE_CHANNEL, AUDIO_OPPONENT_CHANNEL,
        AUDIO_AMBIENCE_CHANNEL, AUDIO_TIRE_CHANNEL
    };
    for (size_t i = 0; i < sizeof(channels) / sizeof(channels[0]); i++)
        ndspChnSetPaused(channels[i], paused);
}

void audio_stop_race(void)
{
    if (!audio_ready)
        return;

    race_active = false;
    audio_paused = false;
    ndspChnWaveBufClear(AUDIO_ENGINE_CHANNEL);
    ndspChnWaveBufClear(AUDIO_OPPONENT_CHANNEL);
    ndspChnWaveBufClear(AUDIO_AMBIENCE_CHANNEL);
    ndspChnWaveBufClear(AUDIO_TIRE_CHANNEL);
}

void audio_exit(void)
{
    if (!ndsp_started && audio_samples[0] == NULL &&
        audio_samples[1] == NULL && audio_samples[2] == NULL &&
        audio_samples[3] == NULL)
        return;

    if (audio_ready)
        audio_stop_race();

    for (unsigned i = 0; i < AUDIO_BUFFER_COUNT; i++)
    {
        if (audio_samples[i] != NULL)
        {
            linearFree(audio_samples[i]);
            audio_samples[i] = NULL;
        }
        memset(&audio_wave_buffers[i], 0, sizeof(ndspWaveBuf));
    }

    audio_ready = false;
    race_active = false;
    audio_paused = false;
    if (ndsp_started)
    {
        ndspExit();
        ndsp_started = false;
    }
}
