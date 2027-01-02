#include "track.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#define TRACK_MAX_SAMPLES 2048u
#define TRACK_MAX_VERTICES 65536u
#define TRACK_ROAD_WIDTH 12.0f
#define TRACK_SHOULDER_WIDTH 1.5f
#define TRACK_SAMPLES_PER_SPAN 44u
#define TRACK_MINIMUM_RACING_LINE_METRES 3218.688f
#define TRACK_PI 3.14159265359f

typedef struct
{
    float x;
    float y;
    float z;
    float tangent_x;
    float tangent_y;
    float tangent_z;
    float curvature;
    float distance;
    float lateral;
} TrackSample;

/*
 * North Ridge Circuit: an original inland permanent road course.
 * The 32-point centreline describes a 3.9 km asymmetric loop. The start line
 * is on the long southern straight; the northern section contains a flowing
 * S-bend. Coordinates and dimensions are metres.
 */
static const TrackControlPoint track_control_points[] =
{
    {     0.00f, 0.0f,  -450.00f },
    {   287.10f, 0.0f,  -445.65f },
    {   402.10f, 0.0f,  -432.53f },
    {   485.07f, 0.0f,  -410.83f },
    {   546.34f, 0.0f,  -378.24f },
    {   580.42f, 0.0f,  -328.46f },
    {   593.70f, 0.0f,  -264.53f },
    {   616.62f, 0.0f,  -190.39f },
    {   652.81f, 0.0f,     0.00f },
    {   675.40f, 0.0f,   208.54f },
    {   672.85f, 0.0f,   299.80f },
    {   641.80f, 0.0f,   363.20f },
    {   572.97f, 0.0f,   396.67f },
    {   472.73f, 0.0f,   400.38f },
    {   368.61f, 0.0f,   396.51f },
    {   280.00f, 0.0f,   410.00f },
    {   120.00f, 0.0f,   360.00f },
    {  -100.00f, 0.0f,   390.00f },
    {  -270.00f, 0.0f,   440.00f },
    {  -474.09f, 0.0f,   401.53f },
    {  -548.02f, 0.0f,   379.40f },
    {  -626.73f, 0.0f,   354.67f },
    {  -676.09f, 0.0f,   301.24f },
    {  -676.44f, 0.0f,   208.86f },
    {  -647.19f, 0.0f,     0.00f },
    {  -617.48f, 0.0f,  -190.66f },
    {  -595.66f, 0.0f,  -265.40f },
    {  -574.97f, 0.0f,  -325.38f },
    {  -542.16f, 0.0f,  -375.34f },
    {  -485.15f, 0.0f,  -410.89f },
    {  -402.48f, 0.0f,  -432.94f },
    {  -287.11f, 0.0f,  -445.68f }
};

static const TrackDefinition north_ridge_circuit =
{
    "north_ridge_circuit",
    "North Ridge Circuit",
    track_control_points,
    sizeof(track_control_points) / sizeof(track_control_points[0]),
    TRACK_ROAD_WIDTH,
    TRACK_SHOULDER_WIDTH,
    TRACK_SAMPLES_PER_SPAN
};


/*
 * Provisional 1983 Long Beach street circuit.
 * This is deliberately an arcade-oriented approximation, not a surveyed
 * historical trace. The route sequence follows the documented Shoreline /
 * Toyota / central garage / Seaside / return topology. Coordinates are metres.
 */
/*
 * Long Beach 1983 route traced from the 1983 course diagram and scaled to
 * the documented 3,275 m centreline. The lower Shoreline Drive sweep, west
 * hairpin/Pine-Michelob section, Seaside Way straight and east-end hairpin
 * are retained as distinct geographic features. The trace remains an
 * arcade approximation because the published map is schematic, not surveyed.
 */
/*
 * Long Beach 1983: map-traced arcade approximation, clockwise, scaled to
 * the documented 3,275 m centreline. The 1983 layout bypassed the old west
 * hairpin; the route instead kinks at Linden and transitions onto Pine Ave,
 * through the Hyatt/Convention Center section and along Seaside Way.
 */
/*
 * Long Beach 1983: map-traced arcade approximation, clockwise, scaled to
 * the documented 3,275 m centreline. The Shoreline section includes the
 * early chicane; the old west hairpin is bypassed at Linden before the Pine
 * Avenue / Michelob / Hyatt garage / Convention Center / Seaside Way sequence.
 */
static const TrackControlPoint long_beach_control_points[] =
{
    { 0.000f, 0.0f, 0.000f },
    { -87.449f, 0.0f, -27.045f },
    { -177.130f, 0.0f, -45.026f },
    { -268.416f, 0.0f, -49.059f },
    { -359.180f, 0.0f, -38.573f },
    { -434.025f, 0.0f, 13.221f },
    { -516.717f, 0.0f, -8.290f },
    { -587.489f, 0.0f, -57.304f },
    { -671.239f, 0.0f, -22.638f },
    { -750.204f, 0.0f, 23.611f },
    { -828.062f, 0.0f, 71.743f },
    { -907.333f, 0.0f, 117.459f },
    { -966.534f, 0.0f, 182.094f },
    { -974.252f, 0.0f, 272.333f },
    { -934.152f, 0.0f, 350.216f },
    { -845.789f, 0.0f, 371.103f },
    { -765.230f, 0.0f, 414.505f },
    { -683.543f, 0.0f, 455.018f },
    { -594.946f, 0.0f, 468.203f },
    { -503.509f, 0.0f, 466.567f },
    { -411.996f, 0.0f, 468.563f },
    { -320.469f, 0.0f, 469.633f },
    { -228.935f, 0.0f, 470.169f },
    { -137.400f, 0.0f, 470.334f },
    { -45.865f, 0.0f, 470.376f },
    { 45.669f, 0.0f, 470.894f },
    { 137.200f, 0.0f, 471.671f },
    { 228.708f, 0.0f, 473.907f },
    { 319.479f, 0.0f, 467.582f },
    { 390.894f, 0.0f, 414.986f },
    { 415.020f, 0.0f, 329.449f },
    { 379.596f, 0.0f, 246.948f },
    { 299.535f, 0.0f, 207.293f },
    { 220.767f, 0.0f, 162.984f },
    { 148.243f, 0.0f, 107.141f },
    { 75.876f, 0.0f, 51.101f }
};

static const TrackDefinition long_beach_circuit =
{
    "long_beach_1983",
    "Long Beach 1983",
    long_beach_control_points,
    sizeof(long_beach_control_points) / sizeof(long_beach_control_points[0]),
    12.0f,
    2.0f,
    TRACK_SAMPLES_PER_SPAN
};

/*
 * Laguna Seca, 1987-era original nine-turn course.
 * The 1988 infield extension is omitted: the old course ran directly from
 * the former Turn 2 to the old Turn 3. This 24-point arcade reconstruction
 * is shaped around the long front straight, fast sweepers, uphill approach,
 * left-right Corkscrew and descending final sector. Its 3,061 m sampled
 * centreline approximates the documented 3,058 m / 1.9-mile layout.
 *
 * Elevation is an arcade profile, not surveyed topography. The Corkscrew
 * drops 18 m across its left-right sequence; the following descent reaches
 * 33 m below the entry crest by the old Turn 9 / final sector.
 * Coordinates and elevation are metres.
 */
static const TrackControlPoint laguna_seca_control_points[] =
{
    {    0.000,  0.00, -539.983 } /* Start/finish straight */,
    { -212.416,  0.00, -539.983 },
    { -368.933,  0.00, -531.040 },
    { -458.371,  1.00, -469.551 },
    { -519.860,  2.00, -368.933 } /* Turn 1 */,
    { -525.450,  3.00, -257.135 },
    { -469.551,  5.00, -167.697 },
    { -380.113,  7.00, -128.567 } /* Turn 2 hairpin exit */,
    { -279.494, 10.00,  -78.258 },
    { -229.185, 14.00,   22.360 },
    { -206.826, 20.00,  162.107 },
    { -145.337, 28.00,  301.854 },
    {  -44.719, 38.00,  396.882 } /* Turn 4 / uphill crest */,
    {   83.848, 40.00,  430.422 },
    {  218.006, 36.00,  402.472 },
    {  335.393, 30.00,  335.393 },
    {  408.062, 22.00,  245.955 } /* Turn 5: Corkscrew entry */,
    {  385.702, 14.00,  167.697 } /* Turn 6: Corkscrew exit */,
    {  430.422,  4.00,   95.028 } /* Turn 7: downhill sweep */,
    {  391.292, -2.00,    5.590 },
    {  301.854, -11.00,  -89.438 } /* Turn 8: final sector */,
    {  190.056, -5.00, -201.236 },
    {  100.618, -2.00, -335.393 },
    {   33.539,  0.00, -458.371 }
};
static const TrackDefinition laguna_seca_circuit =
{
    "laguna_seca_1987",
    "Laguna Seca 1987",
    laguna_seca_control_points,
    sizeof(laguna_seca_control_points) / sizeof(laguna_seca_control_points[0]),
    12.0f,
    3.0f,
    TRACK_SAMPLES_PER_SPAN
};

static const TrackDefinition* active_track = &north_ridge_circuit;
static bool active_track_is_long_beach = false;
static bool active_track_has_elevation = false;

static TrackVertex track_vertices[TRACK_MAX_VERTICES];
static TrackSample track_samples[TRACK_MAX_SAMPLES + 1u];
static float sample_distances[TRACK_MAX_SAMPLES];
static float track_length;
static size_t track_vertex_count;
static bool track_ready;
static float track_interior_side;

/* Laguna's terrain height field needs only a coarse nearest-road profile.
   Cache its 96 road probes once after track construction instead of calling
   track_sample() 96 times for every generated terrain/scenery vertex. */
#define TRACK_GROUND_PROBE_COUNT 96u
static float ground_probe_x[TRACK_GROUND_PROBE_COUNT];
static float ground_probe_y[TRACK_GROUND_PROBE_COUNT];
static float ground_probe_z[TRACK_GROUND_PROBE_COUNT];
static size_t ground_probe_count;
static bool ground_probe_cache_ready;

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

static float catmull_rom_second_derivative(float p0, float p1,
                                           float p2, float p3, float t)
{
    return 0.5f * (
        2.0f * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) +
        6.0f * (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t
    );
}

/* Shared inland terrain height field; the track and environment use it. */
float track_ground_height(float x, float z)
{
    if (active_track_is_long_beach)
        return 0.0f;

    if (active_track_has_elevation)
    {
        /* Laguna's bowl terrain is derived from the completed racing line.
           During track construction track_ready is false, so the road
           centreline itself remains the zero-ground reference. */
        if (!track_ready)
            return 0.0f;

        if (!ground_probe_cache_ready)
        {
            ground_probe_count = 0u;
            for (unsigned i = 0; i < TRACK_GROUND_PROBE_COUNT; i++)
            {
                TrackPose pose;
                const float distance = track_length *
                    (float)i / (float)TRACK_GROUND_PROBE_COUNT;
                if (!track_sample(distance, 0.0f, &pose))
                    continue;

                ground_probe_x[ground_probe_count] = pose.position[0];
                ground_probe_y[ground_probe_count] = pose.position[1] - 0.50f;
                ground_probe_z[ground_probe_count] = pose.position[2];
                ground_probe_count++;
            }
            ground_probe_cache_ready = ground_probe_count > 0u;
        }

        float nearest_distance_squared = 1.0e30f;
        float nearest_height = 0.0f;
        for (size_t i = 0; i < ground_probe_count; i++)
        {
            const float dx = x - ground_probe_x[i];
            const float dz = z - ground_probe_z[i];
            const float distance_squared = dx * dx + dz * dz;
            if (distance_squared < nearest_distance_squared)
            {
                nearest_distance_squared = distance_squared;
                nearest_height = ground_probe_y[i];
            }
        }

        const float distance = sqrtf(nearest_distance_squared);
        const float hill_rise = fminf(
            fmaxf(distance - 8.0f, 0.0f) * 0.05f, 20.0f);
        const float hill_blend = fminf(
            fmaxf((distance - 8.0f) / 110.0f, 0.0f), 1.0f);
        const float rolling = hill_blend *
            (2.4f * sinf(x * 0.0065f) * cosf(z * 0.0071f) +
             1.6f * sinf((x - z) * 0.010f));
        return nearest_height + hill_rise + rolling;
    }

    return 5.0f * sinf(x * 0.0017f) +
           4.0f * cosf(z * 0.0021f) +
           2.2f * sinf((x + z) * 0.0011f);
}

static void add_vertex(const TrackSample* sample,
                       float red, float green, float blue)
{
    if (track_vertex_count >= TRACK_MAX_VERTICES)
        return;

    TrackVertex* vertex = &track_vertices[track_vertex_count++];
    vertex->position[0] = sample->x;
    vertex->position[1] = sample->y;
    vertex->position[2] = sample->z;
    vertex->color[0] = red;
    vertex->color[1] = green;
    vertex->color[2] = blue;
    vertex->color[3] = 1.0f;
    vertex->texcoord[0] = sample->x * 0.08f;
    vertex->texcoord[1] = sample->z * 0.08f;

    const float half_extent =
        active_track->road_width * 0.5f + active_track->shoulder_width;
    const float safe_extent = fmaxf(half_extent, 0.1f);
    vertex->track_uv[0] =
        fminf(fmaxf((sample->lateral / safe_extent + 1.0f) * 0.5f,
                    0.0f), 1.0f);
    vertex->track_uv[1] = track_length > 0.0f
        ? sample->distance / track_length : 0.0f;
}

static void add_triangle(const TrackSample* a,
                         const TrackSample* b,
                         const TrackSample* c,
                         float red, float green, float blue)
{
    if (track_vertex_count + 3u > TRACK_MAX_VERTICES)
        return;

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

    const float intensity = 0.72f + 0.28f * diffuse;
    add_vertex(a, red * intensity, green * intensity, blue * intensity);
    add_vertex(b, red * intensity, green * intensity, blue * intensity);
    add_vertex(c, red * intensity, green * intensity, blue * intensity);
}

static void add_quad(const TrackSample* a, const TrackSample* b,
                     const TrackSample* c, const TrackSample* d,
                     float red, float green, float blue)
{
    add_triangle(a, b, c, red, green, blue);
    add_triangle(a, c, d, red, green, blue);
}

static TrackSample offset_sample(const TrackSample* center,
                                 float left_x, float left_z,
                                 float lateral, float height)
{
    TrackSample result = *center;
    result.x += left_x * lateral;
    result.y += height;
    result.z += left_z * lateral;
    result.lateral = lateral;
    return result;
}

static bool determine_interior_side(void)
{
    const size_t count = active_track->control_point_count;
    float twice_area = 0.0f;

    for (size_t i = 0; i < count; i++)
    {
        const TrackControlPoint* a = &active_track->control_points[i];
        const TrackControlPoint* b = &active_track->control_points[(i + 1u) % count];
        twice_area += a->x * b->z - b->x * a->z;
    }

    if (fabsf(twice_area) < 1.0f)
        return false;

    /* TrackPose.right is the left-hand normal in the X/Z plane. */
    track_interior_side = twice_area > 0.0f ? 1.0f : -1.0f;
    return true;
}

static bool build_samples(void)
{
    const size_t point_count = active_track->control_point_count;
    const size_t sample_count =
        point_count * active_track->samples_per_span;

    if (point_count < 4u ||
        active_track->samples_per_span < 2u ||
        sample_count > TRACK_MAX_SAMPLES)
        return false;

    for (size_t i = 0; i < sample_count; i++)
    {
        const size_t span = i / active_track->samples_per_span;
        const size_t step = i % active_track->samples_per_span;
        const float t = (float)step /
                        (float)active_track->samples_per_span;
        const size_t count = point_count;

        const TrackControlPoint* p0 =
            &active_track->control_points[(span + count - 1u) % count];
        const TrackControlPoint* p1 = &active_track->control_points[span % count];
        const TrackControlPoint* p2 =
            &active_track->control_points[(span + 1u) % count];
        const TrackControlPoint* p3 =
            &active_track->control_points[(span + 2u) % count];

        TrackSample* sample = &track_samples[i];
        sample->x = catmull_rom(p0->x, p1->x, p2->x, p3->x, t);
        sample->z = catmull_rom(p0->z, p1->z, p2->z, p3->z, t);
        sample->distance = 0.0f;
        sample->lateral = 0.0f;
        sample->y = track_ground_height(sample->x, sample->z) +
                    catmull_rom(p0->y, p1->y, p2->y, p3->y, t) + 0.50f;

        const float dx = catmull_rom_derivative(
            p0->x, p1->x, p2->x, p3->x, t);
        const float dy = catmull_rom_derivative(
            p0->y, p1->y, p2->y, p3->y, t);
        const float dz = catmull_rom_derivative(
            p0->z, p1->z, p2->z, p3->z, t);
        const float ddx = catmull_rom_second_derivative(
            p0->x, p1->x, p2->x, p3->x, t);
        const float ddz = catmull_rom_second_derivative(
            p0->z, p1->z, p2->z, p3->z, t);
        const float tangent_length = sqrtf(dx * dx + dz * dz);

        if (tangent_length < 0.0001f)
            return false;

        sample->tangent_x = dx / tangent_length;
        sample->tangent_y = active_track_has_elevation
            ? dy / tangent_length
            : 0.0f;
        sample->tangent_z = dz / tangent_length;
        sample->curvature = (dx * ddz - dz * ddx) /
            (tangent_length * tangent_length * tangent_length);
    }

    return true;
}

static void build_distance_table(void)
{
    const size_t sample_count =
        active_track->control_point_count *
        active_track->samples_per_span;

    sample_distances[0] = 0.0f;
    for (size_t i = 1; i < sample_count; i++)
    {
        const TrackSample* previous = &track_samples[i - 1u];
        const TrackSample* current = &track_samples[i];
        const float dx = current->x - previous->x;
        const float dy = current->y - previous->y;
        const float dz = current->z - previous->z;

        sample_distances[i] = sample_distances[i - 1u] +
            sqrtf(dx * dx + dy * dy + dz * dz);
    }

    const TrackSample* last = &track_samples[sample_count - 1u];
    const TrackSample* first = &track_samples[0];
    const float dx = first->x - last->x;
    const float dy = first->y - last->y;
    const float dz = first->z - last->z;

    track_length = sample_distances[sample_count - 1u] +
        sqrtf(dx * dx + dy * dy + dz * dz);

    for (size_t i = 0; i < sample_count; i++)
        track_samples[i].distance = sample_distances[i];

    /* A closing sentinel lets the final segment's lightmap V coordinate
       approach 1.0 instead of jumping back to zero halfway through a quad. */
    track_samples[sample_count] = track_samples[0];
    track_samples[sample_count].distance = track_length;
}

static bool build_mesh(void)
{
    const size_t sample_count =
        active_track->control_point_count *
        active_track->samples_per_span;
    const float half_width = active_track->road_width * 0.5f;
    const float outer_width = half_width + active_track->shoulder_width;

    track_vertex_count = 0;

    for (size_t i = 0; i < sample_count; i++)
    {
        const TrackSample* center = &track_samples[i];
        const TrackSample* next_center = &track_samples[i + 1u];

        const float left_x = -center->tangent_z;
        const float left_z = center->tangent_x;
        const float next_left_x = -next_center->tangent_z;
        const float next_left_z = next_center->tangent_x;

        const TrackSample road_left_a =
            offset_sample(center, left_x, left_z, half_width, 0.025f);
        const TrackSample road_right_a =
            offset_sample(center, left_x, left_z, -half_width, 0.025f);
        const TrackSample road_left_b =
            offset_sample(next_center, next_left_x, next_left_z,
                          half_width, 0.025f);
        const TrackSample road_right_b =
            offset_sample(next_center, next_left_x, next_left_z,
                          -half_width, 0.025f);

        const TrackSample shoulder_left_a =
            offset_sample(center, left_x, left_z, outer_width, 0.012f);
        const TrackSample shoulder_right_a =
            offset_sample(center, left_x, left_z, -outer_width, 0.012f);
        const TrackSample shoulder_left_b =
            offset_sample(next_center, next_left_x, next_left_z,
                          outer_width, 0.012f);
        const TrackSample shoulder_right_b =
            offset_sample(next_center, next_left_x, next_left_z,
                          -outer_width, 0.012f);

        add_quad(&road_left_a, &road_right_a, &road_right_b, &road_left_b,
                 0.23f, 0.24f, 0.25f);
        add_quad(&shoulder_left_a, &road_left_a, &road_left_b,
                 &shoulder_left_b, 0.42f, 0.43f, 0.40f);
        add_quad(&road_right_a, &shoulder_right_a, &shoulder_right_b,
                 &road_right_b, 0.42f, 0.43f, 0.40f);

        /* Continuous white edge lines replace the old road centre dashes. */
        const TrackSample edge_left_inner_a =
            offset_sample(center, left_x, left_z, half_width - 0.18f, 0.042f);
        const TrackSample edge_left_outer_a =
            offset_sample(center, left_x, left_z, half_width - 0.04f, 0.042f);
        const TrackSample edge_left_inner_b =
            offset_sample(next_center, next_left_x, next_left_z,
                          half_width - 0.18f, 0.042f);
        const TrackSample edge_left_outer_b =
            offset_sample(next_center, next_left_x, next_left_z,
                          half_width - 0.04f, 0.042f);
        const TrackSample edge_right_inner_a =
            offset_sample(center, left_x, left_z, -half_width + 0.04f, 0.042f);
        const TrackSample edge_right_outer_a =
            offset_sample(center, left_x, left_z, -half_width + 0.18f, 0.042f);
        const TrackSample edge_right_inner_b =
            offset_sample(next_center, next_left_x, next_left_z,
                          -half_width + 0.04f, 0.042f);
        const TrackSample edge_right_outer_b =
            offset_sample(next_center, next_left_x, next_left_z,
                          -half_width + 0.18f, 0.042f);

        add_quad(&edge_left_outer_a, &edge_left_inner_a,
                 &edge_left_inner_b, &edge_left_outer_b,
                 0.88f, 0.87f, 0.82f);
        add_quad(&edge_right_inner_a, &edge_right_outer_a,
                 &edge_right_outer_b, &edge_right_inner_b,
                 0.88f, 0.87f, 0.82f);

        /* Red/white rumble strips only appear on the inside of real corners. */
        if (fabsf(center->curvature) > 0.0035f)
        {
            const float inside = center->curvature > 0.0f ? 1.0f : -1.0f;
            const float kerb_inner = half_width - 0.04f;
            const float kerb_outer = half_width + 0.88f;
            const TrackSample kerb_inner_a =
                offset_sample(center, left_x, left_z,
                              inside * kerb_inner, 0.060f);
            const TrackSample kerb_outer_a =
                offset_sample(center, left_x, left_z,
                              inside * kerb_outer, 0.060f);
            const TrackSample kerb_inner_b =
                offset_sample(next_center, next_left_x, next_left_z,
                              inside * kerb_inner, 0.060f);
            const TrackSample kerb_outer_b =
                offset_sample(next_center, next_left_x, next_left_z,
                              inside * kerb_outer, 0.060f);
            const bool red = (((unsigned)(sample_distances[i] / 4.0f)) & 1u) == 0u;

            add_quad(&kerb_inner_a, &kerb_outer_a,
                     &kerb_outer_b, &kerb_inner_b,
                     red ? 0.88f : 0.90f,
                     red ? 0.10f : 0.88f,
                     red ? 0.08f : 0.82f);
        }

        if (track_vertex_count >= TRACK_MAX_VERTICES - 48u)
            return false;
    }

    return track_vertex_count > 0u;
}

bool track_select(const char* track_id)
{
    if (track_ready || track_id == NULL)
        return false;

    if (strcmp(track_id, "north_ridge_circuit") == 0)
        active_track = &north_ridge_circuit;
    else if (strcmp(track_id, "long_beach_1983") == 0)
        active_track = &long_beach_circuit;
    else if (strcmp(track_id, "laguna_seca_1987") == 0)
        active_track = &laguna_seca_circuit;
    else
        return false;

    active_track_is_long_beach = active_track == &long_beach_circuit;
    active_track_has_elevation = active_track == &laguna_seca_circuit;
    return true;
}

bool track_init(void)
{
    track_ready = false;
    track_vertex_count = 0;
    track_length = 0.0f;
    ground_probe_count = 0u;
    ground_probe_cache_ready = false;

    if (!determine_interior_side() || !build_samples())
        return false;

    build_distance_table();

    /* North Ridge retains its 2-mile-plus design requirement. Laguna Seca
       deliberately uses the historic 1.9-mile pre-1988 configuration. */
    const float minimum_length = active_track_has_elevation
        ? 2900.0f
        : TRACK_MINIMUM_RACING_LINE_METRES;
    if (track_length - TRACK_PI * TRACK_ROAD_WIDTH < minimum_length)
        return false;

    if (!build_mesh())
        return false;

    track_ready = true;
    return true;
}

void track_exit(void)
{
    track_ready = false;
    track_vertex_count = 0;
    track_length = 0.0f;
    ground_probe_count = 0u;
    ground_probe_cache_ready = false;
}

const TrackVertex* track_get_vertices(void)
{
    return track_ready ? track_vertices : NULL;
}

size_t track_get_vertex_count(void)
{
    return track_ready ? track_vertex_count : 0u;
}

const char* track_get_id(void)
{
    return active_track->id;
}

const char* track_get_name(void)
{
    return active_track->name;
}

float track_get_length(void)
{
    return track_ready ? track_length : 0.0f;
}

float track_get_road_width(void)
{
    return active_track != NULL ? active_track->road_width : 0.0f;
}

float track_get_shoulder_width(void)
{
    return active_track != NULL ? active_track->shoulder_width : 0.0f;
}

float track_get_interior_side(void)
{
    return track_ready ? track_interior_side : 0.0f;
}

bool track_sample_curvature(float distance, float* curvature)
{
    if (!track_ready || curvature == NULL || track_length <= 0.0f)
        return false;

    float wrapped_distance = fmodf(distance, track_length);
    if (wrapped_distance < 0.0f)
        wrapped_distance += track_length;

    const size_t sample_count =
        active_track->control_point_count *
        active_track->samples_per_span;
    size_t low = 0u;
    size_t high = sample_count - 1u;
    while (low + 1u < high)
    {
        const size_t middle = low + (high - low) / 2u;
        if (sample_distances[middle] <= wrapped_distance)
            low = middle;
        else
            high = middle;
    }

    const size_t next = (low + 1u) % sample_count;
    const float segment_start = sample_distances[low];
    const float segment_end = next == 0u
        ? track_length
        : sample_distances[next];
    const float segment_length = segment_end - segment_start;
    if (segment_length <= 0.0001f)
        return false;

    const float t = (wrapped_distance - segment_start) / segment_length;
    const TrackSample* a = &track_samples[low];
    const TrackSample* b = &track_samples[next];
    *curvature = a->curvature + (b->curvature - a->curvature) * t;
    return true;
}

bool track_sample(float distance, float lateral_offset, TrackPose* pose)
{
    if (!track_ready || pose == NULL || track_length <= 0.0f)
        return false;

    float wrapped_distance = fmodf(distance, track_length);
    if (wrapped_distance < 0.0f)
        wrapped_distance += track_length;

    const size_t sample_count =
        active_track->control_point_count *
        active_track->samples_per_span;

    size_t low = 0u;
    size_t high = sample_count - 1u;
    while (low + 1u < high)
    {
        const size_t middle = low + (high - low) / 2u;
        if (sample_distances[middle] <= wrapped_distance)
            low = middle;
        else
            high = middle;
    }

    const size_t next = (low + 1u) % sample_count;
    const float segment_start = sample_distances[low];
    const float segment_end =
        (next == 0u) ? track_length : sample_distances[next];
    const float segment_length = segment_end - segment_start;
    if (segment_length <= 0.0001f)
        return false;

    const float t = (wrapped_distance - segment_start) / segment_length;
    const TrackSample* a = &track_samples[low];
    const TrackSample* b = &track_samples[next];

    const float center_x = a->x + (b->x - a->x) * t;
    const float center_y = a->y + (b->y - a->y) * t;
    const float center_z = a->z + (b->z - a->z) * t;

    float forward_x = a->tangent_x + (b->tangent_x - a->tangent_x) * t;
    float forward_z = a->tangent_z + (b->tangent_z - a->tangent_z) * t;
    const float horizontal_length = sqrtf(forward_x * forward_x +
                                          forward_z * forward_z);
    if (horizontal_length < 0.0001f)
        return false;

    forward_x /= horizontal_length;
    forward_z /= horizontal_length;

    const float right_x = -forward_z;
    const float right_z = forward_x;
    float forward_y = 0.0f;
    if (active_track_has_elevation)
    {
        const float slope = a->tangent_y + (b->tangent_y - a->tangent_y) * t;
        const float frame_length = sqrtf(1.0f + slope * slope);
        forward_x /= frame_length;
        forward_y = slope / frame_length;
        forward_z /= frame_length;
    }

    pose->position[0] = center_x + right_x * lateral_offset;
    pose->position[1] = center_y;
    pose->position[2] = center_z + right_z * lateral_offset;
    pose->forward[0] = forward_x;
    pose->forward[1] = forward_y;
    pose->forward[2] = forward_z;
    pose->right[0] = right_x;
    pose->right[1] = 0.0f;
    pose->right[2] = right_z;
    pose->up[0] = -right_z * forward_y;
    pose->up[1] = right_z * forward_x - right_x * forward_z;
    pose->up[2] = right_x * forward_y;
    const float up_length = sqrtf(
        pose->up[0] * pose->up[0] +
        pose->up[1] * pose->up[1] +
        pose->up[2] * pose->up[2]);
    if (up_length > 0.0001f)
    {
        pose->up[0] /= up_length;
        pose->up[1] /= up_length;
        pose->up[2] /= up_length;
    }
    pose->distance = wrapped_distance;
    pose->curvature = a->curvature +
        (b->curvature - a->curvature) * t;
    return true;
}
