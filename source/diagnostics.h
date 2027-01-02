#ifndef ARCADERACER_DIAGNOSTICS_H
#define ARCADERACER_DIAGNOSTICS_H

#include <stdint.h>

#include "render_stats.h"

typedef struct
{
    uint64_t frame_count;
    uint64_t simulation_steps;
    uint64_t frames_over_60fps_budget;
    uint64_t frames_over_30fps_budget;
    float last_frame_ms;
    float average_frame_ms;
    float rolling_average_frame_ms;
    float maximum_frame_ms;
    float last_update_ms;
    float average_update_ms;
    float maximum_update_ms;
    float last_render_ms;
    float average_render_ms;
    float maximum_render_ms;
    uint32_t application_free_bytes;
    uint32_t linear_free_bytes;
    uint32_t application_min_free_bytes;
    uint32_t linear_min_free_bytes;
    RenderStats render;
} DiagnosticsSnapshot;

void diagnostics_reset(void);
void diagnostics_frame_begin(void);
void diagnostics_update_begin(void);
void diagnostics_update_end(void);
void diagnostics_render_begin(void);
void diagnostics_render_end(void);
void diagnostics_frame_end(unsigned simulation_steps);
void diagnostics_set_render_stats(const RenderStats* stats);
const DiagnosticsSnapshot* diagnostics_get_snapshot(void);

#endif
