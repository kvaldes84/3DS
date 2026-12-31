#include "track.h"

#include <math.h>
#include <stdint.h>

#define TRACK_MAX_SAMPLES 160
#define TRACK_MAX_VERTICES 4096

typedef struct
{
    float x;
    float y;
    float z;
} TrackSample;

static const TrackControlPoint coastal_loop_points[] =
{
    {   0.0f, -1.04f,  -4.0f },
    {   0.0f, -1.04f, -20.0f },
    {  12.0f, -0.42f, -34.0f },
    {  28.0f,  0.02f, -28.0f },
    {  34.0f,  0.34f,  -8.0f },
    {  26.0f,  0.12f,  12.0f },
    {   8.0f, -0.42f,  18.0f },
    { -10.0f, -0.30f,  12.0f },
    { -16.0f,  0.08f,  -5.0f },
    {   0.0f, -1.04f,   5.0f }
};

static const TrackDefinition coastal_loop =
{
    "coastal_loop",
    "Coastal Loop",
    coastal_loop_points,
    sizeof(coastal_loop_points) / sizeof(coastal_loop_points[0]),
    6.0f,
    0.85f,
    8
};

static TrackVertex track_vertices[TRACK_MAX_VERTICES];
static TrackSample track_samples[TRACK_MAX_SAMPLES];
static size_t track_vertex_count;
static bool track_ready;

static float catmull_rom(float p0, float p1, float p2, float p3, float t)
{
    const float t2 = t * t;
    const float t3 = t2 * t;

    return 0.5f * (
        (2.0f * p1) +
        (-p0 + p2) * t +
        (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
        (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3
    );
}

static void add_vertex(float x, float y, float z,
                       float red, float green, float blue)
{
    if (track_vertex_count >= TRACK_MAX_VERTICES)
        return;

    TrackVertex* vertex = &track_vertices[track_vertex_count++];
    vertex->position[0] = x;
    vertex->position[1] = y;
    vertex->position[2] = z;
    vertex->color[0] = red;
    vertex->color[1] = green;
    vertex->color[2] = blue;
    vertex->color[3] = 1.0f;
}

static void add_triangle(const TrackSample* a,
                         const TrackSample* b,
                         const TrackSample* c,
                         float red, float green, float blue)
{
    add_vertex(a->x, a->y, a->z, red, green, blue);
    add_vertex(b->x, b->y, b->z, red, green, blue);
    add_vertex(c->x, c->y, c->z, red, green, blue);
}

static void add_quad(const TrackSample* a,
                     const TrackSample* b,
                     const TrackSample* c,
                     const TrackSample* d,
                     float red, float green, float blue)
{
    add_triangle(a, b, c, red, green, blue);
    add_triangle(a, c, d, red, green, blue);
}

static TrackSample offset_sample(const TrackSample* center,
                                 float left_x, float left_z,
                                 float distance, float height_offset)
{
    TrackSample result =
    {
        center->x + left_x * distance,
        center->y + height_offset,
        center->z + left_z * distance
    };
    return result;
}

static bool build_samples(const TrackDefinition* definition)
{
    const size_t sample_count =
        definition->control_point_count * definition->samples_per_span;

    if (definition->control_point_count < 4 ||
        definition->samples_per_span < 2 ||
        sample_count > TRACK_MAX_SAMPLES)
        return false;

    for (size_t i = 0; i < sample_count; i++)
    {
        const size_t span = i / definition->samples_per_span;
        const size_t step = i % definition->samples_per_span;
        const float t = (float)step / (float)definition->samples_per_span;
        const size_t count = definition->control_point_count;

        const TrackControlPoint* p0 =
            &definition->control_points[(span + count - 1) % count];
        const TrackControlPoint* p1 =
            &definition->control_points[span % count];
        const TrackControlPoint* p2 =
            &definition->control_points[(span + 1) % count];
        const TrackControlPoint* p3 =
            &definition->control_points[(span + 2) % count];

        track_samples[i].x = catmull_rom(p0->x, p1->x, p2->x, p3->x, t);
        track_samples[i].y = catmull_rom(p0->y, p1->y, p2->y, p3->y, t);
        track_samples[i].z = catmull_rom(p0->z, p1->z, p2->z, p3->z, t);
    }

    return true;
}

static bool build_mesh(const TrackDefinition* definition)
{
    const size_t sample_count =
        definition->control_point_count * definition->samples_per_span;
    const float half_width = definition->road_width * 0.5f;
    const float outer_width = half_width + definition->shoulder_width;

    track_vertex_count = 0;

    for (size_t i = 0; i < sample_count; i++)
    {
        const size_t previous = (i + sample_count - 1) % sample_count;
        const size_t next = (i + 1) % sample_count;
        const TrackSample* center = &track_samples[i];
        const TrackSample* before = &track_samples[previous];
        const TrackSample* after = &track_samples[next];

        float tangent_x = after->x - before->x;
        float tangent_z = after->z - before->z;
        const float tangent_length = sqrtf(tangent_x * tangent_x +
                                           tangent_z * tangent_z);
        if (tangent_length < 0.0001f)
            return false;

        tangent_x /= tangent_length;
        tangent_z /= tangent_length;

        const float left_x = -tangent_z;
        const float left_z = tangent_x;

        const TrackSample road_left_a =
            offset_sample(center, left_x, left_z, half_width, 0.025f);
        const TrackSample road_right_a =
            offset_sample(center, left_x, left_z, -half_width, 0.025f);
        const TrackSample shoulder_left_a =
            offset_sample(center, left_x, left_z, outer_width, 0.010f);
        const TrackSample shoulder_right_a =
            offset_sample(center, left_x, left_z, -outer_width, 0.010f);

        const TrackSample* next_center = &track_samples[next];
        float next_tangent_x = track_samples[(next + 1) % sample_count].x -
                               track_samples[(next + sample_count - 1) % sample_count].x;
        float next_tangent_z = track_samples[(next + 1) % sample_count].z -
                               track_samples[(next + sample_count - 1) % sample_count].z;
        const float next_length = sqrtf(next_tangent_x * next_tangent_x +
                                        next_tangent_z * next_tangent_z);
        if (next_length < 0.0001f)
            return false;

        next_tangent_x /= next_length;
        next_tangent_z /= next_length;

        const float next_left_x = -next_tangent_z;
        const float next_left_z = next_tangent_x;

        const TrackSample road_left_b =
            offset_sample(next_center, next_left_x, next_left_z, half_width, 0.025f);
        const TrackSample road_right_b =
            offset_sample(next_center, next_left_x, next_left_z, -half_width, 0.025f);
        const TrackSample shoulder_left_b =
            offset_sample(next_center, next_left_x, next_left_z, outer_width, 0.010f);
        const TrackSample shoulder_right_b =
            offset_sample(next_center, next_left_x, next_left_z, -outer_width, 0.010f);

        add_quad(&road_left_a, &road_right_a, &road_right_b, &road_left_b,
                 0.20f, 0.21f, 0.23f);
        add_quad(&shoulder_left_a, &road_left_a, &road_left_b, &shoulder_left_b,
                 0.72f, 0.63f, 0.46f);
        add_quad(&road_right_a, &shoulder_right_a, &shoulder_right_b, &road_right_b,
                 0.72f, 0.63f, 0.46f);

        const TrackSample edge_left_a =
            offset_sample(center, left_x, left_z, half_width - 0.20f, 0.040f);
        const TrackSample edge_left_b =
            offset_sample(next_center, next_left_x, next_left_z, half_width - 0.20f, 0.040f);
        const TrackSample edge_left_inner_a =
            offset_sample(center, left_x, left_z, half_width - 0.34f, 0.040f);
        const TrackSample edge_left_inner_b =
            offset_sample(next_center, next_left_x, next_left_z, half_width - 0.34f, 0.040f);

        const TrackSample edge_right_a =
            offset_sample(center, left_x, left_z, -half_width + 0.20f, 0.040f);
        const TrackSample edge_right_b =
            offset_sample(next_center, next_left_x, next_left_z, -half_width + 0.20f, 0.040f);
        const TrackSample edge_right_inner_a =
            offset_sample(center, left_x, left_z, -half_width + 0.34f, 0.040f);
        const TrackSample edge_right_inner_b =
            offset_sample(next_center, next_left_x, next_left_z, -half_width + 0.34f, 0.040f);

        add_quad(&edge_left_a, &edge_left_inner_a,
                 &edge_left_inner_b, &edge_left_b,
                 0.93f, 0.90f, 0.78f);
        add_quad(&edge_right_inner_a, &edge_right_a,
                 &edge_right_b, &edge_right_inner_b,
                 0.93f, 0.90f, 0.78f);

        /* Dashed center line, spaced by generated sample intervals. */
        if ((i % 10) < 3)
        {
            const TrackSample dash_left_a =
                offset_sample(center, left_x, left_z, 0.055f, 0.045f);
            const TrackSample dash_right_a =
                offset_sample(center, left_x, left_z, -0.055f, 0.045f);
            const TrackSample dash_left_b =
                offset_sample(next_center, next_left_x, next_left_z, 0.055f, 0.045f);
            const TrackSample dash_right_b =
                offset_sample(next_center, next_left_x, next_left_z, -0.055f, 0.045f);

            add_quad(&dash_left_a, &dash_right_a,
                     &dash_right_b, &dash_left_b,
                     0.96f, 0.86f, 0.60f);
        }

        if (track_vertex_count >= TRACK_MAX_VERTICES - 48)
            return false;
    }

    return track_vertex_count > 0;
}

bool track_init(void)
{
    track_ready = false;
    track_vertex_count = 0;

    if (!build_samples(&coastal_loop))
        return false;

    if (!build_mesh(&coastal_loop))
        return false;

    track_ready = true;
    return true;
}

void track_exit(void)
{
    track_ready = false;
    track_vertex_count = 0;
}

const TrackVertex* track_get_vertices(void)
{
    return track_ready ? track_vertices : NULL;
}

size_t track_get_vertex_count(void)
{
    return track_ready ? track_vertex_count : 0;
}

const char* track_get_id(void)
{
    return coastal_loop.id;
}

const char* track_get_name(void)
{
    return coastal_loop.name;
}
