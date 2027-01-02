#include "diagnostics.h"

#include <3ds.h>
#include <3ds/allocator/linear.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define DIAGNOSTICS_ROLLING_WINDOW 120u
#define FRAME_60FPS_BUDGET_MS 16.666667f
#define FRAME_30FPS_BUDGET_MS 33.333333f

typedef struct
{
    TickCounter counter;
    bool active;
} DiagnosticsTimer;

static DiagnosticsSnapshot snapshot;
static DiagnosticsTimer frame_timer;
static DiagnosticsTimer update_timer;
static DiagnosticsTimer render_timer;
static float frame_samples[DIAGNOSTICS_ROLLING_WINDOW];
static size_t frame_sample_count;
static size_t frame_sample_cursor;
static float frame_sample_total;

static void timer_begin(DiagnosticsTimer* timer)
{
    osTickCounterStart(&timer->counter);
    timer->active = true;
}

static float timer_end(DiagnosticsTimer* timer)
{
    if (!timer->active)
        return 0.0f;

    osTickCounterUpdate(&timer->counter);
    timer->active = false;

    const double elapsed_ms = osTickCounterRead(&timer->counter);
    if (!isfinite(elapsed_ms) || elapsed_ms < 0.0 || elapsed_ms > 10000.0)
        return 0.0f;

    return (float)elapsed_ms;
}

static void update_average(float sample, uint64_t sample_count,
                           float* average, float* maximum)
{
    if (sample_count == 0u)
        return;

    *average += (sample - *average) / (float)sample_count;
    if (sample > *maximum)
        *maximum = sample;
}

void diagnostics_reset(void)
{
    memset(&snapshot, 0, sizeof(snapshot));
    memset(&frame_timer, 0, sizeof(frame_timer));
    memset(&update_timer, 0, sizeof(update_timer));
    memset(&render_timer, 0, sizeof(render_timer));
    memset(frame_samples, 0, sizeof(frame_samples));
    frame_sample_count = 0u;
    frame_sample_cursor = 0u;
    frame_sample_total = 0.0f;
    snapshot.application_free_bytes =
        osGetMemRegionFree(MEMREGION_APPLICATION);
    snapshot.linear_free_bytes = linearSpaceFree();
    snapshot.application_min_free_bytes = snapshot.application_free_bytes;
    snapshot.linear_min_free_bytes = snapshot.linear_free_bytes;
}

void diagnostics_frame_begin(void)
{
    timer_begin(&frame_timer);
}

void diagnostics_update_begin(void)
{
    timer_begin(&update_timer);
}

void diagnostics_update_end(void)
{
    const float elapsed_ms = timer_end(&update_timer);
    snapshot.last_update_ms = elapsed_ms;
    update_average(elapsed_ms, snapshot.frame_count + 1u,
                   &snapshot.average_update_ms,
                   &snapshot.maximum_update_ms);
}

void diagnostics_render_begin(void)
{
    timer_begin(&render_timer);
}

void diagnostics_render_end(void)
{
    const float elapsed_ms = timer_end(&render_timer);
    snapshot.last_render_ms = elapsed_ms;
    update_average(elapsed_ms, snapshot.frame_count + 1u,
                   &snapshot.average_render_ms,
                   &snapshot.maximum_render_ms);
}

void diagnostics_frame_end(unsigned simulation_steps)
{
    const float elapsed_ms = timer_end(&frame_timer);
    snapshot.frame_count++;
    snapshot.simulation_steps += simulation_steps;
    snapshot.last_frame_ms = elapsed_ms;
    update_average(elapsed_ms, snapshot.frame_count,
                   &snapshot.average_frame_ms,
                   &snapshot.maximum_frame_ms);

    if (elapsed_ms > FRAME_60FPS_BUDGET_MS)
        snapshot.frames_over_60fps_budget++;
    if (elapsed_ms > FRAME_30FPS_BUDGET_MS)
        snapshot.frames_over_30fps_budget++;

    frame_sample_total -= frame_samples[frame_sample_cursor];
    frame_samples[frame_sample_cursor] = elapsed_ms;
    frame_sample_total += elapsed_ms;
    frame_sample_cursor =
        (frame_sample_cursor + 1u) % DIAGNOSTICS_ROLLING_WINDOW;
    if (frame_sample_count < DIAGNOSTICS_ROLLING_WINDOW)
        frame_sample_count++;

    if (frame_sample_count > 0u)
        snapshot.rolling_average_frame_ms =
            frame_sample_total / (float)frame_sample_count;

    if ((snapshot.frame_count % 60u) == 0u)
    {
        snapshot.application_free_bytes =
            osGetMemRegionFree(MEMREGION_APPLICATION);
        snapshot.linear_free_bytes = linearSpaceFree();
        if (snapshot.application_free_bytes <
            snapshot.application_min_free_bytes)
            snapshot.application_min_free_bytes =
                snapshot.application_free_bytes;
        if (snapshot.linear_free_bytes < snapshot.linear_min_free_bytes)
            snapshot.linear_min_free_bytes = snapshot.linear_free_bytes;
    }
}

void diagnostics_set_render_stats(const RenderStats* stats)
{
    if (stats != NULL)
        snapshot.render = *stats;
}

const DiagnosticsSnapshot* diagnostics_get_snapshot(void)
{
    return &snapshot;
}
