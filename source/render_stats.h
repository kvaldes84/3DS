#ifndef ARCADRACER_RENDER_STATS_H
#define ARCADRACER_RENDER_STATS_H
#include <stdint.h>
typedef struct
{
    uint32_t draw_calls;
    uint32_t triangles;
    uint32_t visible_npcs;
    uint32_t full_detail_npcs;
    uint32_t lod_npcs;
    uint32_t environment_vertices;
    uint32_t track_vertices;
    uint32_t effect_vertices;
    uint32_t shadow_casters;
    uint32_t shadow_map_updates;
    uint32_t stereo_eyes;
} RenderStats;
#endif
