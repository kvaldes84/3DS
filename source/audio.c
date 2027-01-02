#include "audio.h"
#include "environment_state.h"

#include <3ds.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "track.h"

#define AUDIO_SAMPLE_RATE 22050.0f
#define AUDIO_MASTER_VOLUME 0.82f
#define AUDIO_FADE_STEPS 5
#define AUDIO_FADE_STEP_NS 12000000LL
#define AUDIO_LOOP_SAMPLES 4410u
#define AUDIO_ENGINE_CHANNEL 0
#define AUDIO_OPPONENT_CHANNEL 1
#define AUDIO_AMBIENCE_CHANNEL 2
#define AUDIO_TIRE_CHANNEL 3
#define AUDIO_CROWD_CHANNEL 4
#define AUDIO_ROAD_CHANNEL 5
#define AUDIO_COLLISION_CHANNEL 6
#define AUDIO_MUSIC_CHANNEL 7
#define AUDIO_MENU_MUSIC_CHANNEL 8
#define AUDIO_RAIN_CHANNEL 8
#define AUDIO_MENU_MUSIC_VOLUME 0.055f
#define AUDIO_MENU_FADE_STEPS 5
#define AUDIO_MENU_FADE_STEP_NS 8000000LL
#define AUDIO_MUSIC_SAMPLES 176400u
#define AUDIO_MUSIC_VOLUME 0.105f
#define AUDIO_COLLISION_SAMPLES 3969u
#define AUDIO_COLLISION_RETRIGGER_MS 180u

typedef enum
{
    AUDIO_BUFFER_ENGINE = 0,
    AUDIO_BUFFER_OPPONENT,
    AUDIO_BUFFER_AMBIENCE,
    AUDIO_BUFFER_TIRE,
    AUDIO_BUFFER_CROWD,
    AUDIO_BUFFER_ROAD,
    AUDIO_BUFFER_RAIN,
    AUDIO_BUFFER_COUNT
} AudioBufferId;

static s16* audio_samples[AUDIO_BUFFER_COUNT];
static ndspWaveBuf audio_wave_buffers[AUDIO_BUFFER_COUNT];
static s16* collision_samples;
static ndspWaveBuf collision_wave_buffer;
static s16* music_samples;
static ndspWaveBuf music_wave_buffer;
static u64 last_collision_time_ms;
static bool audio_ready;
static bool ndsp_started;
static bool race_active;
static bool audio_paused;
static bool menu_music_active;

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

static void crossfade_loop_end(s16* output)
{
    const u32 fade_samples = 256u;
    const float first_sample =
        (float)output[0] / 30000.0f;
    const u32 start = AUDIO_LOOP_SAMPLES - fade_samples;
    for (u32 i = 0; i < fade_samples; i++)
    {
        const float t = (float)(i + 1u) / (float)fade_samples;
        const float tail = (float)output[start + i] / 30000.0f;
        output[start + i] = sample_from_float(
            tail * (1.0f - t) + first_sample * t);
    }
}

static void generate_engine_loop(s16* output)
{
    /* Sixteen 80 Hz cycles fit exactly in the 200 ms loop. Harmonics make
       a compact, original arcade-engine tone without external samples. */
    for (u32 i = 0; i < AUDIO_LOOP_SAMPLES; i++)
    {
        /* Sixteen 80 Hz cycles fit exactly in the 200 ms loop. A clipped
           harmonic pulse plus upper harmonics gives the motor a stronger
           exhaust character than a single smooth oscillator. */
        const float phase = 6.28318530718f * 16.0f *
            (float)i / (float)AUDIO_LOOP_SAMPLES;
        const float cycle = (float)i * 16.0f /
                            (float)AUDIO_LOOP_SAMPLES;
        const float fraction = cycle - floorf(cycle);
        const float triangle = 1.0f - 4.0f * fabsf(fraction - 0.5f);
        const float combustion = 0.88f + 0.12f * sinf(phase * 0.5f);
        const float value = combustion * (
            0.38f * sinf(phase) +
            0.24f * sinf(phase * 2.0f) +
            0.15f * sinf(phase * 3.0f) +
            0.10f * sinf(phase * 4.0f) +
            0.07f * sinf(phase * 6.0f) +
            0.04f * triangle);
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
    crossfade_loop_end(output);
}

static void generate_tire_loop(s16* output)
{
    for (u32 i = 0; i < AUDIO_LOOP_SAMPLES; i++)
    {
        const float phase = 6.28318530718f * 180.0f *
            (float)i / (float)AUDIO_LOOP_SAMPLES;
        const float rasp = sinf(phase) * 0.55f +
                           sinf(phase * 1.5f) * 0.22f +
                           sinf(phase * 2.0f) * 0.12f;
        output[i] = sample_from_float(rasp * 0.42f);
    }
}

static void generate_crowd_loop(s16* output)
{
    /* A quiet, original stadium murmur built from several softly modulated
       tonal groups. All carriers and envelopes complete whole cycles in the
       200 ms buffer, avoiding a hard phase jump at the loop boundary. */
    static const float frequencies[] = {
        140.0f, 185.0f, 225.0f, 270.0f, 310.0f, 365.0f
    };
    static const float phases[] = {
        0.2f, 1.1f, 2.0f, 2.8f, 3.7f, 4.5f
    };
    for (u32 i = 0; i < AUDIO_LOOP_SAMPLES; i++)
    {
        const float time = (float)i / AUDIO_SAMPLE_RATE;
        float murmur = 0.0f;
        for (unsigned voice = 0;
             voice < sizeof(frequencies) / sizeof(frequencies[0]); voice++)
        {
            const float envelope = 0.45f + 0.55f * sinf(
                6.28318530718f * 5.0f * time + phases[voice]);
            const float syllable = sinf(
                6.28318530718f * frequencies[voice] * time +
                0.12f * sinf(6.28318530718f * 5.0f * time + phases[voice]));
            murmur += envelope * syllable;
        }
        output[i] = sample_from_float(murmur * 0.055f);
    }
}

static void generate_rain_loop(s16* output)
{
    /* A soft, original broadband rainfall bed with sparse high-frequency
       droplets. The 200 ms loop is crossfaded and generated only at startup. */
    u32 random_state = 0x51A7E11Du;
    float low_pass = 0.0f;
    float high_pass = 0.0f;
    for (u32 i = 0u; i < AUDIO_LOOP_SAMPLES; i++)
    {
        random_state = random_state * 1664525u + 1013904223u;
        const float noise =
            (float)((random_state >> 16) & 0x7FFFu) / 16383.5f - 1.0f;
        low_pass += (noise - low_pass) * 0.045f;
        high_pass += (noise - high_pass) * 0.42f;
        const float droplets =
            ((i % 277u) < 3u ? high_pass * 0.65f : 0.0f) +
            ((i % 431u) < 2u ? noise * 0.22f : 0.0f);
        output[i] = sample_from_float(
            (low_pass * 0.20f + (high_pass - low_pass) * 0.075f +
             droplets * 0.12f) * 0.48f);
    }
    crossfade_loop_end(output);
}

static void generate_road_loop(s16* output)
{
    u32 random_state = 0x7F4A7C15u;
    float low_pass = 0.0f;
    float mid_pass = 0.0f;
    for (u32 i = 0; i < AUDIO_LOOP_SAMPLES; i++)
    {
        random_state = random_state * 1664525u + 1013904223u;
        const float noise =
            (float)((random_state >> 16) & 0x7FFFu) / 16383.5f - 1.0f;
        low_pass += (noise - low_pass) * 0.055f;
        mid_pass += (noise - mid_pass) * 0.28f;
        const float rumble = low_pass * 0.62f +
                             (mid_pass - low_pass) * 0.24f;
        output[i] = sample_from_float(rumble * 0.34f);
    }
    crossfade_loop_end(output);
}

static void generate_collision_sound(s16* output)
{
    u32 random_state = 0xC0111DE5u;
    float filtered_noise = 0.0f;
    for (u32 i = 0; i < AUDIO_COLLISION_SAMPLES; i++)
    {
        const float time = (float)i / AUDIO_SAMPLE_RATE;
        random_state = random_state * 1664525u + 1013904223u;
        const float noise =
            (float)((random_state >> 16) & 0x7FFFu) / 16383.5f - 1.0f;
        filtered_noise += (noise - filtered_noise) * 0.22f;

        const float low_impact =
            0.62f * sinf(6.28318530718f * 78.0f * time) *
                expf(-time * 22.0f) +
            0.24f * sinf(6.28318530718f * 142.0f * time) *
                expf(-time * 32.0f);
        const float metallic_rattle =
            (noise - filtered_noise) * 0.30f * expf(-time * 38.0f);
        const float click =
            0.10f * sinf(6.28318530718f * 920.0f * time) *
                expf(-time * 58.0f);
        output[i] = sample_from_float(
            (low_impact + metallic_rattle + click) * 0.72f);
    }
}

static bool allocate_collision_buffer(void)
{
    collision_samples = (s16*)linearAlloc(
        AUDIO_COLLISION_SAMPLES * sizeof(s16));
    if (collision_samples == NULL)
        return false;

    memset(&collision_wave_buffer, 0, sizeof(collision_wave_buffer));
    collision_wave_buffer.data_pcm16 = collision_samples;
    collision_wave_buffer.nsamples = AUDIO_COLLISION_SAMPLES;
    collision_wave_buffer.looping = false;
    collision_wave_buffer.status = NDSP_WBUF_FREE;
    return true;
}

static void generate_music_loop(s16* output, unsigned variant)
{
    /* Three original eight-second cues share one PCM buffer. The menu uses
       cue 0; a circuit/mode-selected cue is generated during track loading.
       All synthesis happens outside the per-frame update. */
    static const float melody[3][32] = {
        {
            440.00f, 523.25f, 659.25f, 523.25f,
            392.00f, 440.00f, 523.25f, 659.25f,
            349.23f, 440.00f, 523.25f, 659.25f,
            392.00f, 493.88f, 587.33f, 493.88f,
            440.00f, 523.25f, 659.25f, 783.99f,
            698.46f, 659.25f, 523.25f, 440.00f,
            392.00f, 493.88f, 587.33f, 698.46f,
            659.25f, 587.33f, 523.25f, 440.00f
        },
        {
            293.66f, 349.23f, 440.00f, 523.25f,
            440.00f, 392.00f, 349.23f, 293.66f,
            349.23f, 440.00f, 523.25f, 587.33f,
            523.25f, 440.00f, 392.00f, 349.23f,
            293.66f, 349.23f, 440.00f, 587.33f,
            523.25f, 440.00f, 349.23f, 293.66f,
            261.63f, 349.23f, 440.00f, 523.25f,
            440.00f, 392.00f, 349.23f, 293.66f
        },
        {
            329.63f, 392.00f, 493.88f, 587.33f,
            493.88f, 440.00f, 392.00f, 329.63f,
            392.00f, 493.88f, 587.33f, 659.25f,
            587.33f, 493.88f, 440.00f, 392.00f,
            329.63f, 392.00f, 493.88f, 659.25f,
            587.33f, 493.88f, 392.00f, 329.63f,
            293.66f, 392.00f, 493.88f, 587.33f,
            493.88f, 440.00f, 392.00f, 329.63f
        }
    };
    static const float roots[3][4] = {
        { 110.00f, 87.31f, 130.81f, 98.00f },
        { 73.42f, 58.27f, 87.31f, 65.41f },
        { 82.41f, 65.41f, 98.00f, 73.42f }
    };
    const float tau = 6.28318530718f;
    float lead_phase = 0.0f;
    float bass_phase = 0.0f;
    float pad_root_phase = 0.0f;
    float pad_fifth_phase = 0.0f;
    uint32_t noise_state = 0x735A2D19u ^ (variant * 0x9E3779B9u);
    variant %= 3u;

    for (uint32_t i = 0u; i < AUDIO_MUSIC_SAMPLES; i++)
    {
        const unsigned eighth = (unsigned)(((uint64_t)i * 4u) /
                                            (uint64_t)AUDIO_SAMPLE_RATE);
        const unsigned beat = (unsigned)(((uint64_t)i * 2u) /
                                          (uint64_t)AUDIO_SAMPLE_RATE);
        const unsigned bar = (beat / 4u) & 3u;
        const float lead_frequency = melody[variant][eighth < 32u ? eighth : 31u];
        const float root = roots[variant][bar];

        lead_phase += tau * lead_frequency / AUDIO_SAMPLE_RATE;
        bass_phase += tau * root / AUDIO_SAMPLE_RATE;
        pad_root_phase += tau * root * 2.0f / AUDIO_SAMPLE_RATE;
        pad_fifth_phase += tau * root * 3.0f / AUDIO_SAMPLE_RATE;
        if (lead_phase >= tau) lead_phase -= tau;
        if (bass_phase >= tau) bass_phase -= tau;
        if (pad_root_phase >= tau) pad_root_phase -= tau;
        if (pad_fifth_phase >= tau) pad_fifth_phase -= tau;

        const uint32_t beat_sample = i % 11025u;
        const float beat_time = (float)beat_sample / AUDIO_SAMPLE_RATE;
        const float kick_envelope = fmaxf(0.0f, 1.0f - beat_time * 15.0f);
        const float kick_frequency = 48.0f + 70.0f * kick_envelope;
        const bool kick_on = variant == 2u
            ? (beat % 4u == 0u)
            : (variant == 1u ? (beat % 4u == 0u || beat % 4u == 2u)
                             : (beat % 2u == 0u));
        const float kick = kick_on
            ? sinf(tau * kick_frequency * beat_time) *
              kick_envelope * (variant == 1u ? 0.20f : 0.24f) : 0.0f;

        noise_state = noise_state * 1664525u + 1013904223u;
        const float noise = (float)((noise_state >> 16) & 0x7FFFu) /
                            16383.5f - 1.0f;
        const uint32_t hat_period = variant == 2u ? 3675u : 5512u;
        const float hat_envelope =
            fmaxf(0.0f, 1.0f - (float)(i % hat_period) /
                              (AUDIO_SAMPLE_RATE * 0.045f));
        const float hat = noise * hat_envelope *
            (variant == 1u ? 0.025f : 0.035f);
        const float snare_envelope =
            fmaxf(0.0f, 1.0f - beat_time * 18.0f);
        const bool snare_on = variant == 2u
            ? (beat % 4u == 2u)
            : (variant == 1u ? (beat % 4u == 3u) : (beat % 2u == 1u));
        const float snare = snare_on
            ? noise * snare_envelope * 0.075f : 0.0f;

        const float lead = sinf(lead_phase) * 0.20f +
                           sinf(lead_phase * 2.0f) * 0.055f;
        const float bass = sinf(bass_phase) *
            (variant == 1u ? 0.23f : 0.20f);
        const float pad = sinf(pad_root_phase) *
            (variant == 2u ? 0.095f : 0.075f) +
            sinf(pad_fifth_phase) * 0.055f;
        output[i] = sample_from_float(
            (lead + bass + pad + kick + hat + snare) * 0.78f);
    }

    /* Blend the final 46 ms into the first samples to avoid a loop click. */
    const uint32_t fade_samples = 1024u;
    const uint32_t start = AUDIO_MUSIC_SAMPLES - fade_samples;
    for (uint32_t i = 0u; i < fade_samples; i++)
    {
        const float t = (float)(i + 1u) / (float)fade_samples;
        const float tail = (float)output[start + i] / 30000.0f;
        const float first = (float)output[i] / 30000.0f;
        output[start + i] = sample_from_float(
            tail * (1.0f - t) + first * t);
    }
}

static bool allocate_music_buffer(void)
{
    music_samples = (s16*)linearAlloc(
        AUDIO_MUSIC_SAMPLES * sizeof(s16));
    if (music_samples == NULL)
        return false;

    memset(&music_wave_buffer, 0, sizeof(music_wave_buffer));
    music_wave_buffer.data_pcm16 = music_samples;
    music_wave_buffer.nsamples = AUDIO_MUSIC_SAMPLES;
    music_wave_buffer.looping = true;
    music_wave_buffer.status = NDSP_WBUF_FREE;
    return true;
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

static void set_channel_stereo_volume(int channel, float left, float right)
{
    float mix[12] = {0};
    mix[0] = clampf(left, 0.0f, 1.0f);
    mix[1] = clampf(right, 0.0f, 1.0f);
    ndspChnSetMix(channel, mix);
}

bool audio_init(void)
{
    if (audio_ready)
        return true;

    if (R_FAILED(ndspInit()))
        return false;
    ndsp_started = true;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);

    if (!allocate_audio_buffer(AUDIO_BUFFER_ENGINE) ||
        !allocate_audio_buffer(AUDIO_BUFFER_OPPONENT) ||
        !allocate_audio_buffer(AUDIO_BUFFER_AMBIENCE) ||
        !allocate_audio_buffer(AUDIO_BUFFER_TIRE) ||
        !allocate_audio_buffer(AUDIO_BUFFER_CROWD) ||
        !allocate_audio_buffer(AUDIO_BUFFER_ROAD) ||
        !allocate_audio_buffer(AUDIO_BUFFER_RAIN) ||
        !allocate_collision_buffer() ||
        !allocate_music_buffer())
    {
        audio_exit();
        return false;
    }

    generate_engine_loop(audio_samples[AUDIO_BUFFER_ENGINE]);
    generate_engine_loop(audio_samples[AUDIO_BUFFER_OPPONENT]);
    generate_ambience_loop(audio_samples[AUDIO_BUFFER_AMBIENCE]);
    generate_tire_loop(audio_samples[AUDIO_BUFFER_TIRE]);
    generate_crowd_loop(audio_samples[AUDIO_BUFFER_CROWD]);
    generate_road_loop(audio_samples[AUDIO_BUFFER_ROAD]);
    generate_rain_loop(audio_samples[AUDIO_BUFFER_RAIN]);
    generate_collision_sound(collision_samples);
    generate_music_loop(music_samples, 0u);

    for (unsigned i = 0; i < AUDIO_BUFFER_COUNT; i++)
        DSP_FlushDataCache(audio_samples[i],
                           AUDIO_LOOP_SAMPLES * sizeof(s16));
    DSP_FlushDataCache(collision_samples,
                       AUDIO_COLLISION_SAMPLES * sizeof(s16));
    DSP_FlushDataCache(music_samples,
                       AUDIO_MUSIC_SAMPLES * sizeof(s16));

    audio_ready = true;
    ndspSetMasterVol(AUDIO_MASTER_VOLUME);
    return true;
}

void audio_start_menu(void)
{
    if (!audio_ready || music_samples == NULL)
        return;

    ndspChnWaveBufClear(AUDIO_MENU_MUSIC_CHANNEL);
    ndspChnSetFormat(AUDIO_MENU_MUSIC_CHANNEL, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetInterp(AUDIO_MENU_MUSIC_CHANNEL, NDSP_INTERP_LINEAR);
    ndspChnSetRate(AUDIO_MENU_MUSIC_CHANNEL, AUDIO_SAMPLE_RATE);
    set_channel_volume(AUDIO_MENU_MUSIC_CHANNEL, AUDIO_MENU_MUSIC_VOLUME);
    ndspChnWaveBufAdd(AUDIO_MENU_MUSIC_CHANNEL, &music_wave_buffer);
    menu_music_active = true;
}

void audio_stop_menu(void)
{
    if (!audio_ready || !menu_music_active)
        return;

    for (int step = AUDIO_MENU_FADE_STEPS; step >= 0; step--)
    {
        const float fade = (float)step / (float)AUDIO_MENU_FADE_STEPS;
        set_channel_volume(AUDIO_MENU_MUSIC_CHANNEL,
                           AUDIO_MENU_MUSIC_VOLUME * fade);
        svcSleepThread(AUDIO_MENU_FADE_STEP_NS);
    }
    ndspChnWaveBufClear(AUDIO_MENU_MUSIC_CHANNEL);
    music_wave_buffer.status = NDSP_WBUF_FREE;
    menu_music_active = false;
}

void audio_prepare_race_theme(unsigned theme_index)
{
    if (!audio_ready || music_samples == NULL ||
        race_active || menu_music_active)
        return;

    generate_music_loop(music_samples, theme_index % 3u);
    DSP_FlushDataCache(music_samples,
                       AUDIO_MUSIC_SAMPLES * sizeof(s16));
    music_wave_buffer.status = NDSP_WBUF_FREE;
}

void audio_start_race(void)
{
    if (!audio_ready)
        return;

    audio_stop_menu();
    race_active = true;
    audio_paused = false;
    ndspSetMasterVol(AUDIO_MASTER_VOLUME);
    configure_channel(AUDIO_ENGINE_CHANNEL, AUDIO_BUFFER_ENGINE,
                      0.22f, AUDIO_SAMPLE_RATE);
    configure_channel(AUDIO_OPPONENT_CHANNEL, AUDIO_BUFFER_OPPONENT,
                      0.0f, AUDIO_SAMPLE_RATE);
    configure_channel(AUDIO_AMBIENCE_CHANNEL, AUDIO_BUFFER_AMBIENCE,
                      0.075f, AUDIO_SAMPLE_RATE);
    configure_channel(AUDIO_TIRE_CHANNEL, AUDIO_BUFFER_TIRE,
                      0.0f, AUDIO_SAMPLE_RATE);
    configure_channel(AUDIO_CROWD_CHANNEL, AUDIO_BUFFER_CROWD,
                      0.045f, AUDIO_SAMPLE_RATE);
    configure_channel(AUDIO_ROAD_CHANNEL, AUDIO_BUFFER_ROAD,
                      0.0f, AUDIO_SAMPLE_RATE);
    configure_channel(AUDIO_RAIN_CHANNEL, AUDIO_BUFFER_RAIN,
                      0.0f, AUDIO_SAMPLE_RATE);

    ndspChnWaveBufClear(AUDIO_COLLISION_CHANNEL);
    ndspChnSetFormat(AUDIO_COLLISION_CHANNEL, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetInterp(AUDIO_COLLISION_CHANNEL, NDSP_INTERP_LINEAR);
    ndspChnSetRate(AUDIO_COLLISION_CHANNEL, AUDIO_SAMPLE_RATE);
    set_channel_stereo_volume(AUDIO_COLLISION_CHANNEL, 0.0f, 0.0f);
    collision_wave_buffer.status = NDSP_WBUF_FREE;
    ndspChnWaveBufClear(AUDIO_MUSIC_CHANNEL);
    ndspChnSetFormat(AUDIO_MUSIC_CHANNEL, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetInterp(AUDIO_MUSIC_CHANNEL, NDSP_INTERP_LINEAR);
    ndspChnSetRate(AUDIO_MUSIC_CHANNEL, AUDIO_SAMPLE_RATE);
    set_channel_volume(AUDIO_MUSIC_CHANNEL, AUDIO_MUSIC_VOLUME);
    ndspChnWaveBufAdd(AUDIO_MUSIC_CHANNEL, &music_wave_buffer);
    last_collision_time_ms = 0u;
}

void audio_update(const VehicleState* player,
                  const NpcState* opponents, size_t opponent_count)
{
    if (!audio_ready || !race_active || audio_paused || player == NULL)
        return;
    if (opponents == NULL)
        opponent_count = 0u;

    const EnvironmentState* environment = environment_state_get();
    const float rain_intensity = environment != NULL
        ? clampf(environment->rain_intensity, 0.0f, 1.0f) : 0.0f;
    ndspChnSetRate(AUDIO_RAIN_CHANNEL,
                   AUDIO_SAMPLE_RATE * (0.92f + rain_intensity * 0.18f));
    set_channel_volume(AUDIO_RAIN_CHANNEL, rain_intensity * 0.085f);

    const float speed_ratio = clampf(player->speed / 45.0f, 0.0f, 1.0f);
    const float engine_rate = AUDIO_SAMPLE_RATE *
        (0.78f + speed_ratio * 0.82f);
    ndspChnSetRate(AUDIO_ENGINE_CHANNEL, engine_rate);
    set_channel_volume(AUDIO_ENGINE_CHANNEL,
                       0.16f + speed_ratio * 0.13f);
    ndspChnSetRate(AUDIO_AMBIENCE_CHANNEL,
                   AUDIO_SAMPLE_RATE * (0.90f + speed_ratio * 0.55f));
    set_channel_volume(AUDIO_AMBIENCE_CHANNEL,
                       0.025f + speed_ratio * 0.075f);

    float nearest_distance = 100000.0f;
    float nearest_speed = 0.0f;
    float nearest_lateral = player->lateral_offset;
    const float track_length = track_get_length();
    for (size_t i = 0; i < opponent_count; i++)
    {
        float relative_distance = opponents[i].distance - player->distance;
        if (track_length > 0.0f)
        {
            relative_distance = fmodf(relative_distance, track_length);
            if (relative_distance > track_length * 0.5f)
                relative_distance -= track_length;
            else if (relative_distance < -track_length * 0.5f)
                relative_distance += track_length;
        }
        const float distance = fabsf(relative_distance);
        if (isfinite(distance) && distance < nearest_distance)
        {
            nearest_distance = distance;
            nearest_speed = opponents[i].speed;
            nearest_lateral = opponents[i].lateral_offset;
        }
    }

    if (opponent_count > 0u && nearest_distance < 100.0f)
    {
        const float attenuation = 1.0f - nearest_distance / 100.0f;
        const float volume = attenuation * attenuation * 0.15f;
        const float pan = clampf(
            (nearest_lateral - player->lateral_offset) / 4.0f,
            -1.0f, 1.0f);
        const float left = volume * (pan > 0.0f ? 1.0f - pan * 0.75f : 1.0f);
        const float right = volume * (pan < 0.0f ? 1.0f + pan * 0.75f : 1.0f);
        ndspChnSetRate(AUDIO_OPPONENT_CHANNEL,
            AUDIO_SAMPLE_RATE * (0.78f + nearest_speed / 45.0f * 0.82f));
        set_channel_stereo_volume(AUDIO_OPPONENT_CHANNEL, left, right);
    }
    else
    {
        set_channel_stereo_volume(AUDIO_OPPONENT_CHANNEL, 0.0f, 0.0f);
    }

    /* Tire scrub is tied to high steering demand at racing speed, rather
       than playing continuously or reacting to steering at a standstill. */
    const float steering_demand = fmaxf(
        fabsf(player->steering) * 0.62f, player->drift_amount);
    const float scrub = clampf((steering_demand - 0.34f) * 1.9f, 0.0f, 1.0f) *
                        clampf((player->speed - 12.0f) / 20.0f, 0.0f, 1.0f);
    ndspChnSetRate(AUDIO_TIRE_CHANNEL,
                   AUDIO_SAMPLE_RATE * (0.85f + speed_ratio * 0.50f));
    set_channel_volume(AUDIO_TIRE_CHANNEL, scrub * 0.19f);

    /* A separate rolling-surface bed rises with speed and becomes rougher
       as the car leaves the asphalt. It is intentionally subtle under the
       engine and crowd layers. */
    const float road_width = track_get_road_width();
    const float half_road = fmaxf(0.0f, road_width * 0.5f);
    const float offroad_amount = road_width > 0.0f
        ? clampf((fabsf(player->lateral_offset) - (half_road - 0.25f)) /
                 0.90f, 0.0f, 1.0f)
        : 0.0f;
    ndspChnSetRate(AUDIO_ROAD_CHANNEL, AUDIO_SAMPLE_RATE *
        (0.82f + speed_ratio * 0.58f + offroad_amount * 0.12f));
    set_channel_volume(AUDIO_ROAD_CHANNEL,
        (0.012f + speed_ratio * 0.045f) *
        (1.0f + offroad_amount * 0.55f));

    /* A low stadium bed is audible during a race and is ducked with the
       other channels when the player pauses or exits the event. */
    set_channel_volume(AUDIO_CROWD_CHANNEL, 0.045f);
}

void audio_play_collision(float intensity, float pan)
{
    if (!audio_ready || !race_active || audio_paused ||
        collision_samples == NULL)
        return;

    const u64 now = osGetTime();
    if (last_collision_time_ms != 0u &&
        now - last_collision_time_ms < AUDIO_COLLISION_RETRIGGER_MS)
        return;
    if (collision_wave_buffer.status != NDSP_WBUF_FREE &&
        collision_wave_buffer.status != NDSP_WBUF_DONE)
        return;

    intensity = clampf(intensity, 0.0f, 1.0f);
    pan = clampf(pan, -1.0f, 1.0f);
    const float volume = 0.16f + intensity * 0.24f;
    const float left = volume * (pan > 0.0f ? 1.0f - pan * 0.68f : 1.0f);
    const float right = volume * (pan < 0.0f ? 1.0f + pan * 0.68f : 1.0f);

    ndspChnSetRate(AUDIO_COLLISION_CHANNEL, AUDIO_SAMPLE_RATE);
    set_channel_stereo_volume(AUDIO_COLLISION_CHANNEL, left, right);
    ndspChnWaveBufAdd(AUDIO_COLLISION_CHANNEL, &collision_wave_buffer);
    last_collision_time_ms = now;
}

void audio_set_paused(bool paused)
{
    if (!audio_ready || !race_active)
        return;

    audio_paused = paused;
    const int channels[] = {
        AUDIO_ENGINE_CHANNEL, AUDIO_OPPONENT_CHANNEL,
        AUDIO_AMBIENCE_CHANNEL, AUDIO_TIRE_CHANNEL, AUDIO_CROWD_CHANNEL,
        AUDIO_ROAD_CHANNEL, AUDIO_COLLISION_CHANNEL, AUDIO_MUSIC_CHANNEL,
        AUDIO_RAIN_CHANNEL
    };
    for (size_t i = 0; i < sizeof(channels) / sizeof(channels[0]); i++)
        ndspChnSetPaused(channels[i], paused);
}

void audio_stop_race(void)
{
    if (!audio_ready)
        return;

    /* Unpause first so a paused race can still fade out cleanly. Keep the
       fade short; shutdown should not stall the application noticeably. */
    if (race_active)
    {
        const int channels[] = {
            AUDIO_ENGINE_CHANNEL, AUDIO_OPPONENT_CHANNEL,
            AUDIO_AMBIENCE_CHANNEL, AUDIO_TIRE_CHANNEL, AUDIO_CROWD_CHANNEL,
            AUDIO_ROAD_CHANNEL, AUDIO_COLLISION_CHANNEL,
            AUDIO_MUSIC_CHANNEL, AUDIO_RAIN_CHANNEL
        };
        for (size_t i = 0; i < sizeof(channels) / sizeof(channels[0]); i++)
            ndspChnSetPaused(channels[i], false);

        for (int step = AUDIO_FADE_STEPS; step >= 0; step--)
        {
            const float fade = (float)step / (float)AUDIO_FADE_STEPS;
            ndspSetMasterVol(AUDIO_MASTER_VOLUME * fade);
            svcSleepThread(AUDIO_FADE_STEP_NS);
        }
    }

    race_active = false;
    audio_paused = false;
    ndspChnWaveBufClear(AUDIO_ENGINE_CHANNEL);
    ndspChnWaveBufClear(AUDIO_OPPONENT_CHANNEL);
    ndspChnWaveBufClear(AUDIO_AMBIENCE_CHANNEL);
    ndspChnWaveBufClear(AUDIO_TIRE_CHANNEL);
    ndspChnWaveBufClear(AUDIO_CROWD_CHANNEL);
    ndspChnWaveBufClear(AUDIO_ROAD_CHANNEL);
    ndspChnWaveBufClear(AUDIO_RAIN_CHANNEL);
    ndspChnWaveBufClear(AUDIO_COLLISION_CHANNEL);
    ndspChnWaveBufClear(AUDIO_MUSIC_CHANNEL);
    collision_wave_buffer.status = NDSP_WBUF_FREE;
    music_wave_buffer.status = NDSP_WBUF_FREE;
    last_collision_time_ms = 0u;

    /* Restore menu/UI audio after the race channels have been cleared. */
    ndspSetMasterVol(AUDIO_MASTER_VOLUME);
}

void audio_exit(void)
{
    bool any_audio_samples = collision_samples != NULL || music_samples != NULL;
    for (unsigned i = 0; i < AUDIO_BUFFER_COUNT; i++)
        any_audio_samples = any_audio_samples || audio_samples[i] != NULL;
    if (!ndsp_started && !any_audio_samples)
        return;

    if (audio_ready)
    {
        audio_stop_race();
        audio_stop_menu();
    }

    /* Stop the DSP service before releasing PCM memory. The official
       devkitPro streaming example follows this same shutdown order. */
    if (ndsp_started)
    {
        ndspExit();
        ndsp_started = false;
    }

    for (unsigned i = 0; i < AUDIO_BUFFER_COUNT; i++)
    {
        if (audio_samples[i] != NULL)
        {
            linearFree(audio_samples[i]);
            audio_samples[i] = NULL;
        }
        memset(&audio_wave_buffers[i], 0, sizeof(ndspWaveBuf));
    }

    if (collision_samples != NULL)
    {
        linearFree(collision_samples);
        collision_samples = NULL;
    }
    if (music_samples != NULL)
    {
        linearFree(music_samples);
        music_samples = NULL;
    }
    memset(&collision_wave_buffer, 0, sizeof(collision_wave_buffer));
    memset(&music_wave_buffer, 0, sizeof(music_wave_buffer));
    last_collision_time_ms = 0u;

    audio_ready = false;
    race_active = false;
    audio_paused = false;
}
