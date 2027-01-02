#ifndef ARCADERACER_ENVIRONMENT_H
#define ARCADERACER_ENVIRONMENT_H

#include <stdbool.h>
#include <stddef.h>

typedef struct
{
    float position[3];
    float color[4];
} EnvironmentVertex;

typedef float (*EnvironmentShadowSampler)(const float position[3]);

typedef struct
{
    float position[3];
    float height;
    float radius;
    float strength;
} EnvironmentShadowCaster;

bool environment_init(void);
void environment_exit(void);
const EnvironmentVertex* environment_get_vertices(void);
size_t environment_get_vertex_count(void);
size_t environment_get_ground_vertex_count(void);
void environment_bake_ground_shadows(EnvironmentShadowSampler sampler);
const EnvironmentShadowCaster* environment_get_shadow_casters(
    size_t* out_count);
#ifdef ENVIRONMENT_TESTING
size_t environment_debug_vertex_count(void);
bool environment_debug_vertex_overflowed(void);
#endif

#endif
