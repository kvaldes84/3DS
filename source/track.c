#include "track.h"

#include <math.h>
#include <stdint.h>

#define TRACK_MAX_SAMPLES 208
#define TRACK_MAX_VERTICES 8192

typedef struct
{
    float x;
    float y;
    float z;
    float tangent_x;
    float tangent_z;
} TrackSample;

/* A broad, non-crossing coastal circuit with long sweepers and gentle elevation. */
/* Asymmetric coastal grand-prix layout: long start straight, two broad
   sweepers, a flowing upper section and a slower lower complex. */
static const TrackControlPoint coastal_loop_points[] =
{
    { -25.0f, -0.62f, -22.0f },
    { -11.0f, -0.60f, -25.0f },
    {   5.0f, -0.57f, -25.0f },
    {  19.0f, -0.53f, -21.0f },
    {  27.0f, -0.49f, -13.0f },
    {  30.0f, -0.45f,  -2.0f },
    {  29.0f, -0.42f,  10.0f },
    {  22.0f, -0.39f,  19.0f },
    {  10.0f, -0.36f,  23.0f },
    {  -4.0f, -0.34f,  22.0f },
    { -17.0f, -0.37f,  18.0f },
    { -26.0f, -0.42f,  10.0f },
    { -29.0f, -0.47f,  -1.0f },
    { -27.0f, -0.52f, -14.0f }
};

static const TrackDefinition coastal_loop =
{
    "coastal_loop",
    "Coastal Loop",
    coastal_loop_points,
    sizeof(coastal_loop_points) / sizeof(coastal_loop_points[0]),
    6.0f,
    0.85f,
    12
};

static TrackVertex track_vertices[TRACK_MAX_VERTICES];
static TrackSample track_samples[TRACK_MAX_SAMPLES];
static float sample_distances[TRACK_MAX_SAMPLES];
static float track_length;
static size_t track_vertex_count;
static bool track_ready;
static float track_interior_side;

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

static float catmull_rom_derivative(float p0, float p1, float p2,
                                    float p3, float t)
{
    const float t2 = t * t;
    return 0.5f * (
        (-p0 + p2) +
        2.0f * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t +
        3.0f * (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t2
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
    /* Bake subtle contact shading into the road/shoulder vertex colors. */
    const float ground_ao = 0.94f;
    vertex->color[0] = red * ground_ao;
    vertex->color[1] = green * ground_ao;
    vertex->color[2] = blue * ground_ao;
    vertex->color[3] = 1.0f;
    vertex->texcoord[0] = x * 0.25f;
    vertex->texcoord[1] = z * 0.25f;
}

static void add_triangle(const TrackSample* a,
                         const TrackSample* b,
                         const TrackSample* c,
                         float red, float green, float blue)
{
    const float abx = b->x - a->x;
    const float aby = b->y - a->y;
    const float abz = b->z - a->z;
    const float acx = c->x - a->x;
    const float acy = c->y - a->y;
    const float acz = c->z - a->z;
    const float nx = aby * acz - abz * acy;
    const float ny = abz * acx - abx * acz;
    const float nz = abx * acy - aby * acx;
    const float normal_length = sqrtf(nx * nx + ny * ny + nz * nz);
    float diffuse = 0.0f;
    if (normal_length > 0.0001f)
        diffuse = fabsf((nx * -0.36f + ny * 0.86f + nz * 0.36f) /
                        normal_length);
    /* Warm sunlight with cool ambient fill, baked into the road mesh. */
    const float intensity = 0.68f + 0.32f * diffuse;
    red = fminf(1.0f, red * intensity * 1.04f);
    green = fminf(1.0f, green * intensity * 1.015f);
    blue = fminf(1.0f, blue * intensity * 1.02f);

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

static bool determine_interior_side(const TrackDefinition* definition)
{
    float twice_area = 0.0f;
    for (size_t i = 0; i < definition->control_point_count; i++)
    {
        const TrackControlPoint* a = &definition->control_points[i];
        const TrackControlPoint* b =
            &definition->control_points[(i + 1) % definition->control_point_count];
        twice_area += a->x * b->z - b->x * a->z;
    }

    if (fabsf(twice_area) < 0.001f)
        return false;

    /* TrackPose.right is the left-hand normal in the X/Z plane. */
    track_interior_side = twice_area > 0.0f ? 1.0f : -1.0f;
    return true;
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
        track_samples[i].tangent_x =
            catmull_rom_derivative(p0->x, p1->x, p2->x, p3->x, t);
        track_samples[i].tangent_z =
            catmull_rom_derivative(p0->z, p1->z, p2->z, p3->z, t);
    }

    return true;
}

static void build_distance_table(const TrackDefinition* definition)
{
    const size_t sample_count =
        definition->control_point_count * definition->samples_per_span;

    sample_distances[0] = 0.0f;
    for (size_t i = 1; i < sample_count; i++)
    {
        const TrackSample* previous = &track_samples[i - 1];
        const TrackSample* current = &track_samples[i];
        const float dx = current->x - previous->x;
        const float dy = current->y - previous->y;
        const float dz = current->z - previous->z;

        sample_distances[i] = sample_distances[i - 1] +
            sqrtf(dx * dx + dy * dy + dz * dz);
    }

    const TrackSample* last = &track_samples[sample_count - 1];
    const TrackSample* first = &track_samples[0];
    const float dx = first->x - last->x;
    const float dy = first->y - last->y;
    const float dz = first->z - last->z;

    track_length = sample_distances[sample_count - 1] +
        sqrtf(dx * dx + dy * dy + dz * dz);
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

        const float paint_wear =
            0.78f + 0.17f * (0.5f + 0.5f * sinf((float)i * 1.73f));
        add_quad(&edge_left_a, &edge_left_inner_a,
                 &edge_left_inner_b, &edge_left_b,
                 0.93f * paint_wear, 0.90f * paint_wear,
                 0.78f * paint_wear);
        add_quad(&edge_right_inner_a, &edge_right_a,
                 &edge_right_b, &edge_right_inner_b,
                 0.93f * paint_wear, 0.90f * paint_wear,
                 0.78f * paint_wear);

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

        /* Alternating red/cream kerbs add a clear racing edge cue. */
        const float kerb_inner = half_width + 0.10f;
        const float kerb_outer = half_width + definition->shoulder_width - 0.05f;
        const bool red_kerb = ((i / 3u) & 1u) == 0u;
        const float kerb_red = red_kerb ? 0.88f : 0.92f;
        const float kerb_green = red_kerb ? 0.12f : 0.88f;
        const float kerb_blue = red_kerb ? 0.09f : 0.80f;
        const TrackSample kerb_left_inner_a =
            offset_sample(center, left_x, left_z, kerb_inner, 0.055f);
        const TrackSample kerb_left_outer_a =
            offset_sample(center, left_x, left_z, kerb_outer, 0.055f);
        const TrackSample kerb_left_inner_b =
            offset_sample(next_center, next_left_x, next_left_z, kerb_inner, 0.055f);
        const TrackSample kerb_left_outer_b =
            offset_sample(next_center, next_left_x, next_left_z, kerb_outer, 0.055f);
        const TrackSample kerb_right_inner_a =
            offset_sample(center, left_x, left_z, -kerb_inner, 0.055f);
        const TrackSample kerb_right_outer_a =
            offset_sample(center, left_x, left_z, -kerb_outer, 0.055f);
        const TrackSample kerb_right_inner_b =
            offset_sample(next_center, next_left_x, next_left_z, -kerb_inner, 0.055f);
        const TrackSample kerb_right_outer_b =
            offset_sample(next_center, next_left_x, next_left_z, -kerb_outer, 0.055f);

        add_quad(&kerb_left_inner_a, &kerb_left_outer_a,
                 &kerb_left_outer_b, &kerb_left_inner_b,
                 kerb_red, kerb_green, kerb_blue);
        add_quad(&kerb_right_outer_a, &kerb_right_inner_a,
                 &kerb_right_inner_b, &kerb_right_outer_b,
                 kerb_red, kerb_green, kerb_blue);

        if (track_vertex_count >= TRACK_MAX_VERTICES - 48)
            return false;
    }

    /* A few deterministic braking zones add paired rubber streaks to the
       asphalt. They are static track detail, not per-frame effects. */
    for (unsigned mark = 0; mark < 6; mark++)
    {
        const size_t start = (sample_count * (size_t)(mark + 1u)) / 8u;
        const size_t finish = (start + 7u) % sample_count;
        const TrackSample* from = &track_samples[start];
        const TrackSample* to = &track_samples[finish];
        float dx = to->x - from->x;
        float dz = to->z - from->z;
        const float length = sqrtf(dx * dx + dz * dz);
        if (length < 0.001f)
            continue;
        dx /= length;
        dz /= length;
        const float left_x = -dz;
        const float left_z = dx;
        for (unsigned stripe = 0; stripe < 2; stripe++)
        {
            const float lateral = stripe == 0 ? -0.72f : 0.72f;
            const float half_width = stripe == 0 ? 0.075f : 0.055f;
            const TrackSample a = offset_sample(from, left_x, left_z,
                                                 lateral - half_width, 0.052f);
            const TrackSample b = offset_sample(from, left_x, left_z,
                                                 lateral + half_width, 0.052f);
            const TrackSample c = offset_sample(to, left_x, left_z,
                                                 lateral + half_width, 0.052f);
            const TrackSample d = offset_sample(to, left_x, left_z,
                                                 lateral - half_width, 0.052f);
            const float wear = 0.055f + (float)((mark + stripe) % 3u) * 0.012f;
            add_quad(&a, &b, &c, &d, wear, wear * 1.05f, wear * 1.12f);
        }
    }

    return track_vertex_count > 0;
}

bool track_init(void)
{
    track_ready = false;
    track_vertex_count = 0;

    if (!determine_interior_side(&coastal_loop) ||
        !build_samples(&coastal_loop))
        return false;

    build_distance_table(&coastal_loop);

    if (!build_mesh(&coastal_loop))
        return false;

    track_ready = true;
    return true;
}

void track_exit(void)
{
    track_ready = false;
    track_vertex_count = 0;
    track_length = 0.0f;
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

float track_get_length(void)
{
    return track_ready ? track_length : 0.0f;
}

float track_get_road_width(void)
{
    return coastal_loop.road_width;
}

float track_get_interior_side(void)
{
    return track_ready ? track_interior_side : 0.0f;
}

bool track_sample(float distance, float lateral_offset, TrackPose* pose)
{
    if (!track_ready || pose == NULL || track_length <= 0.0f)
        return false;

    float wrapped_distance = fmodf(distance, track_length);
    if (wrapped_distance < 0.0f)
        wrapped_distance += track_length;

    const size_t sample_count =
        coastal_loop.control_point_count * coastal_loop.samples_per_span;

    size_t low = 0;
    size_t high = sample_count - 1;
    while (low + 1 < high)
    {
        const size_t middle = low + (high - low) / 2;
        if (sample_distances[middle] <= wrapped_distance)
            low = middle;
        else
            high = middle;
    }

    const size_t next = (low + 1) % sample_count;
    const float segment_start = sample_distances[low];
    const float segment_end = (next == 0) ? track_length : sample_distances[next];
    const float segment_length = segment_end - segment_start;
    if (segment_length <= 0.0001f)
        return false;

    const float t = (wrapped_distance - segment_start) / segment_length;
    const TrackSample* a = &track_samples[low];
    const TrackSample* b = &track_samples[next];

    const float center_x = a->x + (b->x - a->x) * t;
    const float center_y = a->y + (b->y - a->y) * t;
    const float center_z = a->z + (b->z - a->z) * t;

    /* Interpolate the analytic spline tangents instead of using each short
       sample chord; this keeps the chase camera orientation continuous. */
    float forward_x = a->tangent_x +
        (b->tangent_x - a->tangent_x) * t;
    float forward_z = a->tangent_z +
        (b->tangent_z - a->tangent_z) * t;
    const float forward_length = sqrtf(forward_x * forward_x +
                                       forward_z * forward_z);
    if (forward_length < 0.0001f)
        return false;

    forward_x /= forward_length;
    forward_z /= forward_length;

    const float right_x = -forward_z;
    const float right_z = forward_x;

    pose->position[0] = center_x + right_x * lateral_offset;
    pose->position[1] = center_y;
    pose->position[2] = center_z + right_z * lateral_offset;

    pose->forward[0] = forward_x;
    pose->forward[1] = 0.0f;
    pose->forward[2] = forward_z;

    pose->right[0] = right_x;
    pose->right[1] = 0.0f;
    pose->right[2] = right_z;

    pose->distance = wrapped_distance;
    return true;
}
