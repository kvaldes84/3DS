#ifndef ARCADRACER_TRACK_H
#define ARCADRACER_TRACK_H

#include <stdbool.h>
#include <stddef.h>

typedef struct
{
    float x;
    float y;
    float z;
} TrackControlPoint;

typedef struct
{
    float position[3];
    float color[4];
} TrackVertex;

typedef struct
{
    const char* id;
    const char* name;
    const TrackControlPoint* control_points;
    size_t control_point_count;
    float road_width;
    float shoulder_width;
    size_t samples_per_span;
} TrackDefinition;

bool track_init(void);
void track_exit(void);
const TrackVertex* track_get_vertices(void);
size_t track_get_vertex_count(void);
const char* track_get_id(void);
const char* track_get_name(void);

#endif
