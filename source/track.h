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
    float texcoord[2];
    float track_uv[2];
} TrackVertex;

typedef struct
{
    float position[3];
    float forward[3];
    float right[3];
    float up[3];
    float distance;
    float curvature;
} TrackPose;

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

bool track_select(const char* track_id);
bool track_init(void);
void track_exit(void);
const TrackVertex* track_get_vertices(void);
size_t track_get_vertex_count(void);
const char* track_get_id(void);
const char* track_get_name(void);
float track_get_length(void);
float track_get_road_width(void);
float track_get_shoulder_width(void);
float track_get_interior_side(void);
float track_ground_height(float x, float z);
bool track_sample_curvature(float distance, float* curvature);
bool track_sample(float distance, float lateral_offset, TrackPose* pose);

#endif
