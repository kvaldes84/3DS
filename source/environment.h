#ifndef ARCADERACER_ENVIRONMENT_H
#define ARCADERACER_ENVIRONMENT_H

#include <stdbool.h>
#include <stddef.h>

typedef struct
{
    float position[3];
    float color[4];
} EnvironmentVertex;

bool environment_init(void);
void environment_exit(void);
const EnvironmentVertex* environment_get_vertices(void);
size_t environment_get_vertex_count(void);

#endif
