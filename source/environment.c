#include "environment.h"

#include <math.h>
#include <string.h>
#ifdef ENVIRONMENT_TESTING
#include <stdio.h>
#define ENVIRONMENT_TEST_TRACE(label) \
    fprintf(stderr, "ENVTRACE %-28s %zu vertices\\n", label, environment_vertex_count)
#else
#define ENVIRONMENT_TEST_TRACE(label) ((void)0)
#endif

#include "track.h"
#include "long_beach_city_assets.h"

#define ENVIRONMENT_MAX_VERTICES 81920u
static EnvironmentVertex environment_vertices[ENVIRONMENT_MAX_VERTICES];
static size_t environment_vertex_count;
static size_t environment_ground_vertex_count;
static bool environment_ready;
static bool environment_vertex_overflow;
#define TERRAIN_ROUTE_CACHE_MAX 1024u
static float terrain_route_x[TERRAIN_ROUTE_CACHE_MAX];
static float terrain_route_z[TERRAIN_ROUTE_CACHE_MAX];
static size_t terrain_route_count;
static bool terrain_route_cache_ready;
#define ENVIRONMENT_MAX_SHADOW_CASTERS 512u
static EnvironmentShadowCaster environment_shadow_casters[
    ENVIRONMENT_MAX_SHADOW_CASTERS];
static size_t environment_shadow_caster_count;

static bool terrain_cell_near_track(float x0, float z0,
                                   float x1, float z1);

static void register_shadow_caster(float x, float ground_y, float z,
                                    float height, float radius,
                                    float strength)
{
    if (environment_shadow_caster_count >=
            ENVIRONMENT_MAX_SHADOW_CASTERS ||
        height < 3.0f || radius < 1.5f || strength <= 0.0f)
        return;

    EnvironmentShadowCaster* caster =
        &environment_shadow_casters[environment_shadow_caster_count++];
    caster->position[0] = x;
    caster->position[1] = ground_y;
    caster->position[2] = z;
    caster->height = height;
    caster->radius = radius;
    caster->strength = fminf(fmaxf(strength, 0.0f), 0.35f);
}

static void add_vertex(const float position[3],
                       float red, float green, float blue)
{
    if (environment_vertex_count >= ENVIRONMENT_MAX_VERTICES)
    {
        environment_vertex_overflow = true;
        return;
    }

    EnvironmentVertex* vertex =
        &environment_vertices[environment_vertex_count++];
    vertex->position[0] = position[0];
    vertex->position[1] = position[1];
    vertex->position[2] = position[2];

    const float ao_height = fminf(1.0f, fmaxf(0.0f,
        (position[1] + 1.0f) * 0.08f));
    const float ambient = 0.84f + ao_height * 0.16f;
    vertex->color[0] = red * ambient;
    vertex->color[1] = green * ambient;
    vertex->color[2] = blue * ambient;
    vertex->color[3] = 1.0f;
}

static void add_triangle(const float a[3], const float b[3],
                         const float c[3],
                         float red, float green, float blue)
{
    if (environment_vertex_count + 3u > ENVIRONMENT_MAX_VERTICES)
    {
        environment_vertex_overflow = true;
        return;
    }

    const float abx = b[0] - a[0];
    const float aby = b[1] - a[1];
    const float abz = b[2] - a[2];
    const float acx = c[0] - a[0];
    const float acy = c[1] - a[1];
    const float acz = c[2] - a[2];
    const float nx = aby * acz - abz * acy;
    const float ny = abz * acx - abx * acz;
    const float nz = abx * acy - aby * acx;
    const float normal_length = sqrtf(nx * nx + ny * ny + nz * nz);
    float diffuse = 0.0f;

    if (normal_length > 0.0001f)
        diffuse = fabsf((nx * -0.36f + ny * 0.86f + nz * 0.36f) /
                        normal_length);

    const float intensity = 0.66f + 0.34f * diffuse;
    add_vertex(a, red * intensity, green * intensity, blue * intensity);
    add_vertex(b, red * intensity, green * intensity, blue * intensity);
    add_vertex(c, red * intensity, green * intensity, blue * intensity);
}

static void add_quad(const float a[3], const float b[3],
                     const float c[3], const float d[3],
                     float red, float green, float blue)
{
    add_triangle(a, b, c, red, green, blue);
    add_triangle(a, c, d, red, green, blue);
}

static void point_on_pose(const TrackPose* pose, float lateral,
                          float height, float forward, float output[3])
{
    output[0] = pose->position[0] +
        pose->right[0] * lateral + pose->forward[0] * forward;
    output[1] = pose->position[1] + height;
    output[2] = pose->position[2] +
        pose->right[2] * lateral + pose->forward[2] * forward;
}

static void terrain_point(float x, float z, float lift, float output[3])
{
    output[0] = x;
    output[1] = track_ground_height(x, z) + lift;
    output[2] = z;
}

static void point_on_ground_pose(const TrackPose* pose, float lateral,
                                 float height, float forward, float output[3])
{
    point_on_pose(pose, lateral, 0.0f, forward, output);
    output[1] = track_ground_height(output[0], output[2]) + height;
}

/* Refine only terrain cells that touch the road exclusion corridor. This
   avoids the broad holes produced by discarding an entire large parcel. */
static void add_adaptive_inland_cell(float x0, float z0,
                                     float x1, float z1)
{
    if (!terrain_cell_near_track(x0, z0, x1, z1))
    {
        float a[3], b[3], c[3], d[3];
        terrain_point(x0, z0, -0.15f, a);
        terrain_point(x1, z0, -0.15f, b);
        terrain_point(x1, z1, -0.15f, c);
        terrain_point(x0, z1, -0.15f, d);
        const float variation =
            0.5f + 0.5f * sinf(x0 * 0.006f + z0 * 0.004f);
        add_quad(a, b, c, d,
                 0.13f + variation * 0.025f,
                 0.27f + variation * 0.045f,
                 0.10f + variation * 0.018f);
        return;
    }

    if (fmaxf(fabsf(x1 - x0), fabsf(z1 - z0)) <= 24.0f)
        return;

    const float mx = (x0 + x1) * 0.5f;
    const float mz = (z0 + z1) * 0.5f;
    add_adaptive_inland_cell(x0, z0, mx, mz);
    add_adaptive_inland_cell(mx, z0, x1, mz);
    add_adaptive_inland_cell(mx, mz, x1, z1);
    add_adaptive_inland_cell(x0, mz, mx, z1);
}

static void add_adaptive_flat_ground_cell(float x0, float z0,
                                         float x1, float z1, float y,
                                         float red, float green, float blue)
{
    if (!terrain_cell_near_track(x0, z0, x1, z1))
    {
        const float a[3] = { x0, y, z0 };
        const float b[3] = { x1, y, z0 };
        const float c[3] = { x1, y, z1 };
        const float d[3] = { x0, y, z1 };
        add_quad(a, b, c, d, red, green, blue);
        return;
    }

    if (fmaxf(fabsf(x1 - x0), fabsf(z1 - z0)) <= 24.0f)
        return;

    const float mx = (x0 + x1) * 0.5f;
    const float mz = (z0 + z1) * 0.5f;
    add_adaptive_flat_ground_cell(x0, z0, mx, mz, y, red, green, blue);
    add_adaptive_flat_ground_cell(mx, z0, x1, mz, y, red, green, blue);
    add_adaptive_flat_ground_cell(mx, mz, x1, z1, y, red, green, blue);
    add_adaptive_flat_ground_cell(x0, mz, mx, z1, y, red, green, blue);
}

static void build_inland_terrain(void)
{
    /* A broad rolling parkland terrain mesh replaces the former island,
       water plane, beach and distant coastal shelf. */
    const unsigned columns = 33u;
    const unsigned rows = 27u;
    const float min_x = -800.0f;
    const float max_x = 800.0f;
    const float min_z = -650.0f;
    const float max_z = 650.0f;

    for (unsigned row = 0; row + 1u < rows; row++)
    {
        for (unsigned column = 0; column + 1u < columns; column++)
        {
            const float x0 = min_x + (max_x - min_x) *
                (float)column / (float)(columns - 1u);
            const float x1 = min_x + (max_x - min_x) *
                (float)(column + 1u) / (float)(columns - 1u);
            const float z0 = min_z + (max_z - min_z) *
                (float)row / (float)(rows - 1u);
            const float z1 = min_z + (max_z - min_z) *
                (float)(row + 1u) / (float)(rows - 1u);

            add_adaptive_inland_cell(x0, z0, x1, z1);
        }
    }

    /* Low, layered ridges sit beyond the circuit parkland. */
    for (unsigned ridge = 0; ridge < 2u; ridge++)
    {
        const float z = ridge == 0u ? -610.0f : 610.0f;
        for (unsigned segment = 0; segment < 18u; segment++)
        {
            const float x0 = -760.0f + (float)segment * 84.0f;
            const float x1 = x0 + 84.0f;
            const float peak_x = (x0 + x1) * 0.5f;
            const float ridge_direction = ridge == 0u ? -1.0f : 1.0f;
            const float peak_z = z + ridge_direction *
                (25.0f + (float)((segment + ridge) % 3u) * 14.0f);
            float a[3], b[3], peak[3];
            terrain_point(x0, z, 0.0f, a);
            terrain_point(x1, z, 0.0f, b);
            terrain_point(peak_x, peak_z, 17.0f + (float)(segment % 4u) * 2.5f,
                          peak);
            add_triangle(a, peak, b,
                         0.20f + ridge * 0.012f,
                         0.29f + ridge * 0.015f,
                         0.19f + ridge * 0.010f);
        }
    }
}

static void build_grass_verges(void)
{
    const float road_half = track_get_road_width() * 0.5f;
    const float verge_inner = road_half + 3.5f;
    const float verge_outer = road_half + 17.0f;
    const unsigned segments = (unsigned)(track_get_length() / 10.0f);

    for (unsigned i = 0; i < segments; i++)
    {
        const float distance_a = track_get_length() *
            (float)i / (float)segments;
        const float distance_b = track_get_length() *
            (float)(i + 1u) / (float)segments;
        TrackPose pose_a, pose_b;

        if (!track_sample(distance_a, 0.0f, &pose_a) ||
            !track_sample(distance_b, 0.0f, &pose_b))
            continue;

        for (int side_index = -1; side_index <= 1; side_index += 2)
        {
            const float side = (float)side_index;
            float near_a[3], far_a[3], far_b[3], near_b[3];

            point_on_pose(&pose_a, side * verge_inner, 0.04f, 0.0f, near_a);
            point_on_pose(&pose_b, side * verge_inner, 0.04f, 0.0f, near_b);
            point_on_pose(&pose_a, side * verge_outer, 0.0f, 0.0f, far_a);
            point_on_pose(&pose_b, side * verge_outer, 0.0f, 0.0f, far_b);

            if (strcmp(track_get_id(), "laguna_seca_1987") == 0)
            {
                point_on_ground_pose(&pose_a, side * verge_outer,
                                     0.02f, 0.0f, far_a);
                point_on_ground_pose(&pose_b, side * verge_outer,
                                     0.02f, 0.0f, far_b);
            }
            else
            {
                far_a[1] = track_ground_height(far_a[0], far_a[2]) + 0.02f;
                far_b[1] = track_ground_height(far_b[0], far_b[2]) + 0.02f;
            }
            const float tint = ((i / 4u) & 1u) ? 0.96f : 1.0f;
            add_quad(near_a, far_a, far_b, near_b,
                     0.22f * tint, 0.39f * tint, 0.17f * tint);
        }
    }
}

static void build_gravel_runoff(void)
{
    const float road_half = track_get_road_width() * 0.5f;
    const unsigned segments = (unsigned)(track_get_length() / 8.0f);

    for (unsigned i = 0; i < segments; i++)
    {
        const float distance_a = track_get_length() *
            (float)i / (float)segments;
        const float distance_b = track_get_length() *
            (float)(i + 1u) / (float)segments;
        TrackPose pose_a, pose_b;

        if (!track_sample(distance_a, 0.0f, &pose_a) ||
            !track_sample(distance_b, 0.0f, &pose_b))
            continue;
        if (fabsf(pose_a.curvature) < 0.0035f)
            continue;

        const float outside = pose_a.curvature > 0.0f ? -1.0f : 1.0f;
        const float inner = road_half + 3.5f;
        const float outer = road_half + 25.0f;
        float a[3], b[3], c[3], d[3];

        point_on_pose(&pose_a, outside * inner, 0.07f, 0.0f, a);
        point_on_pose(&pose_a, outside * outer, 0.0f, 0.0f, b);
        point_on_pose(&pose_b, outside * outer, 0.0f, 0.0f, c);
        point_on_pose(&pose_b, outside * inner, 0.07f, 0.0f, d);
        if (strcmp(track_get_id(), "laguna_seca_1987") == 0)
        {
            point_on_ground_pose(&pose_a, outside * outer, 0.04f, 0.0f, b);
            point_on_ground_pose(&pose_b, outside * outer, 0.04f, 0.0f, c);
        }
        else
        {
            b[1] = track_ground_height(b[0], b[2]) + 0.04f;
            c[1] = track_ground_height(c[0], c[2]) + 0.04f;
        }

        const float gravel = ((i / 3u) & 1u) ? 0.49f : 0.43f;
        add_quad(a, b, c, d, gravel, gravel * 0.91f, gravel * 0.79f);
    }
}

static void add_barrier_post(const TrackPose* pose, float lateral)
{
    const float half = 0.16f;
    const float height = 1.05f;
    float base[4][3];
    float top[4][3];

    for (unsigned i = 0; i < 4u; i++)
    {
        const float side = (i == 0u || i == 3u) ? -half : half;
        const float forward = (i < 2u) ? -half : half;
        point_on_ground_pose(pose, lateral + side, 0.05f, forward, base[i]);
        point_on_ground_pose(pose, lateral + side, height, forward, top[i]);
    }

    for (unsigned i = 0; i < 4u; i++)
    {
        const unsigned next = (i + 1u) & 3u;
        add_quad(base[i], base[next], top[next], top[i],
                 0.42f, 0.45f, 0.47f);
    }
}

static void build_safety_barriers(void)
{
    const float road_half = track_get_road_width() * 0.5f;
    const unsigned segments = (unsigned)(track_get_length() / 18.0f);

    for (unsigned i = 0; i < segments; i++)
    {
        const float distance_a = track_get_length() *
            (float)i / (float)segments;
        const float distance_b = track_get_length() *
            (float)(i + 1u) / (float)segments;
        TrackPose pose_a, pose_b;

        if (!track_sample(distance_a, 0.0f, &pose_a) ||
            !track_sample(distance_b, 0.0f, &pose_b))
            continue;
        if (fabsf(pose_a.curvature) < 0.0035f)
            continue;

        const float outside = pose_a.curvature > 0.0f ? -1.0f : 1.0f;
        const float lateral = outside * (road_half + 29.0f);
        float lower_a[3], upper_a[3], lower_b[3], upper_b[3];

        point_on_ground_pose(&pose_a, lateral, 0.55f, 0.0f, lower_a);
        point_on_ground_pose(&pose_a, lateral, 0.88f, 0.0f, upper_a);
        point_on_ground_pose(&pose_b, lateral, 0.88f, 0.0f, upper_b);
        point_on_ground_pose(&pose_b, lateral, 0.55f, 0.0f, lower_b);
        add_quad(lower_a, upper_a, upper_b, lower_b,
                 0.63f, 0.68f, 0.70f);

        if ((i % 2u) == 0u)
            add_barrier_post(&pose_a, lateral);
    }
}

static void add_pine_tree(const TrackPose* pose, float height, float width)
{
    float ground[3];
    point_on_ground_pose(pose, 0.0f, 0.03f, 0.0f, ground);
    register_shadow_caster(ground[0], ground[1] - 0.03f, ground[2],
                           height, width * 0.48f, 0.22f);

    const float trunk = width * 0.09f;
    float trunk_base[4][3];
    float trunk_top[4][3];

    for (unsigned i = 0; i < 4u; i++)
    {
        const float angle = (float)i * 1.57079632679f;
        const float dx = cosf(angle) * trunk;
        const float dz = sinf(angle) * trunk;
        point_on_ground_pose(pose, dx, 0.03f, dz, trunk_base[i]);
        point_on_ground_pose(pose, dx * 0.55f, height * 0.48f,
                             dz * 0.55f, trunk_top[i]);
    }

    for (unsigned i = 0; i < 4u; i++)
        add_quad(trunk_base[i], trunk_base[(i + 1u) & 3u],
                 trunk_top[(i + 1u) & 3u], trunk_top[i],
                 0.30f, 0.18f, 0.10f);

    for (unsigned tier = 0; tier < 3u; tier++)
    {
        const float base_height = height * (0.38f + tier * 0.18f);
        const float radius = width * (0.48f - tier * 0.09f);
        float ring[8][3];
        float apex[3];

        point_on_ground_pose(pose, 0.0f, base_height + height * 0.30f,
                             0.0f, apex);
        for (unsigned slice = 0; slice < 8u; slice++)
        {
            const float angle = (float)slice * 0.78539816339f;
            point_on_ground_pose(pose, cosf(angle) * radius, base_height,
                                 sinf(angle) * radius, ring[slice]);
        }

        const float shade = 0.23f + tier * 0.025f;
        for (unsigned slice = 0; slice < 8u; slice++)
        {
            const unsigned next = (slice + 1u) & 7u;
            add_triangle(ring[slice], ring[next], apex,
                         0.045f, shade, 0.12f + tier * 0.012f);
        }
    }
}

static void add_tree_billboard(const TrackPose* pose,
                               float height, float width)
{
    float base[3], top[3], left[3], right[3];
    point_on_ground_pose(pose, 0.0f, 0.03f, 0.0f, base);
    point_on_ground_pose(pose, 0.0f, height, 0.0f, top);
    point_on_ground_pose(pose, -width * 0.5f, height * 0.20f, 0.0f, left);
    point_on_ground_pose(pose, width * 0.5f, height * 0.20f, 0.0f, right);
    add_quad(base, left, top, right, 0.035f, 0.20f, 0.10f);

    point_on_ground_pose(pose, 0.0f, 0.03f, 0.0f, base);
    point_on_ground_pose(pose, 0.0f, height, 0.0f, top);
    point_on_ground_pose(pose, 0.0f, height * 0.20f, -width * 0.5f, left);
    point_on_ground_pose(pose, 0.0f, height * 0.20f, width * 0.5f, right);
    add_quad(base, left, top, right, 0.045f, 0.24f, 0.12f);
}

static void build_woodland(void)
{
    const float road_half = track_get_road_width() * 0.5f;
    const unsigned count = (unsigned)(track_get_length() / 68.0f);

    for (unsigned i = 0; i < count; i++)
    {
        const float distance = track_get_length() *
            (float)i / (float)count;
        TrackPose pose;

        if (!track_sample(distance, 0.0f, &pose))
            continue;

        const float variation = (float)(i % 4u) * 5.0f;
        for (int side_index = -1; side_index <= 1; side_index += 2)
        {
            const float side = (float)side_index;
            TrackPose tree_pose;
            const float offset = road_half + 43.0f + variation;
            if (!track_sample(distance, side * offset, &tree_pose))
                continue;

            if ((i % 4u) == 0u)
                add_pine_tree(&tree_pose, 10.0f + (float)(i % 3u),
                              5.0f + (float)(i % 2u));
            else
                add_tree_billboard(&tree_pose, 9.0f + (float)(i % 3u),
                                   5.0f + (float)(i % 2u));
        }
    }
}

static void add_box(const TrackPose* pose, float center_lateral,
                    float center_forward, float half_lateral,
                    float half_forward, float height,
                    float red, float green, float blue)
{
    if (height >= 3.0f && half_lateral >= 1.5f &&
        half_forward >= 1.5f)
    {
        float center[3];
        point_on_ground_pose(pose, center_lateral, 0.05f,
                             center_forward, center);
        register_shadow_caster(center[0], center[1] - 0.05f, center[2],
            height, sqrtf(half_lateral * half_lateral +
                          half_forward * half_forward), 0.18f);
    }

    float p[8][3];
    const float lateral[4] =
    {
        center_lateral - half_lateral,
        center_lateral + half_lateral,
        center_lateral + half_lateral,
        center_lateral - half_lateral
    };
    const float forward[4] =
    {
        center_forward - half_forward,
        center_forward - half_forward,
        center_forward + half_forward,
        center_forward + half_forward
    };

    for (unsigned i = 0; i < 4u; i++)
    {
        point_on_ground_pose(pose, lateral[i], 0.05f, forward[i], p[i]);
        p[i + 4u][0] = p[i][0];
        p[i + 4u][1] = p[i][1] + height;
        p[i + 4u][2] = p[i][2];
    }

    add_quad(p[0], p[1], p[2], p[3], red * 0.72f, green * 0.72f, blue * 0.72f);
    add_quad(p[4], p[7], p[6], p[5], red, green, blue);
    add_quad(p[0], p[4], p[5], p[1], red * 0.88f, green * 0.88f, blue * 0.88f);
    add_quad(p[1], p[5], p[6], p[2], red * 0.80f, green * 0.80f, blue * 0.80f);
    add_quad(p[2], p[6], p[7], p[3], red * 0.76f, green * 0.76f, blue * 0.76f);
    add_quad(p[3], p[7], p[4], p[0], red * 0.92f, green * 0.92f, blue * 0.92f);
}

static void add_garage(const TrackPose* pose, float lateral,
                       float forward, unsigned index)
{
    add_box(pose, lateral, forward, 9.0f, 8.0f, 6.0f,
            0.66f, 0.68f, 0.67f);

    const float face_lateral = lateral -
        (lateral > 0.0f ? 9.02f : -9.02f);
    float a[3], b[3], c[3], d[3];
    point_on_ground_pose(pose, face_lateral, 0.30f, forward - 5.2f, a);
    point_on_ground_pose(pose, face_lateral, 0.30f, forward + 5.2f, b);
    point_on_ground_pose(pose, face_lateral, 4.25f, forward + 5.2f, c);
    point_on_ground_pose(pose, face_lateral, 4.25f, forward - 5.2f, d);
    add_quad(a, b, c, d, 0.15f, 0.18f, 0.19f);

    /* Garage-number panel, rendered as a clean coloured fascia. */
    point_on_ground_pose(pose, face_lateral, 4.70f, forward - 2.2f, a);
    point_on_ground_pose(pose, face_lateral, 4.70f, forward + 2.2f, b);
    point_on_ground_pose(pose, face_lateral, 5.50f, forward + 2.2f, c);
    point_on_ground_pose(pose, face_lateral, 5.50f, forward - 2.2f, d);
    const float accent = (index & 1u) ? 0.78f : 0.82f;
    add_quad(a, b, c, d, accent, 0.18f, 0.10f);
}

static void build_pit_lane_and_paddock(void)
{
    const float road_half = track_get_road_width() * 0.5f;
    const float inside = track_get_interior_side();
    const float pit_center = inside * (road_half + 10.0f);
    const float pit_half = 4.0f;
    const float start = 65.0f;
    const float finish = 425.0f;
    const unsigned segments = 48u;

    for (unsigned i = 0; i < segments; i++)
    {
        const float da = start + (finish - start) *
            (float)i / (float)segments;
        const float db = start + (finish - start) *
            (float)(i + 1u) / (float)segments;
        TrackPose pa, pb;
        if (!track_sample(da, 0.0f, &pa) || !track_sample(db, 0.0f, &pb))
            continue;

        float a[3], b[3], c[3], d[3];
        point_on_pose(&pa, pit_center - pit_half, 0.06f, 0.0f, a);
        point_on_pose(&pa, pit_center + pit_half, 0.06f, 0.0f, b);
        point_on_pose(&pb, pit_center + pit_half, 0.06f, 0.0f, c);
        point_on_pose(&pb, pit_center - pit_half, 0.06f, 0.0f, d);
        add_quad(a, b, c, d, 0.18f, 0.19f, 0.20f);

        /* Pit-lane edge lines. */
        for (int side_index = -1; side_index <= 1; side_index += 2)
        {
            const float side = (float)side_index;
            float l0[3], l1[3], l2[3], l3[3];
            point_on_pose(&pa, pit_center + side * (pit_half - 0.12f),
                          0.085f, 0.0f, l0);
            point_on_pose(&pa, pit_center + side * pit_half,
                          0.085f, 0.0f, l1);
            point_on_pose(&pb, pit_center + side * pit_half,
                          0.085f, 0.0f, l2);
            point_on_pose(&pb, pit_center + side * (pit_half - 0.12f),
                          0.085f, 0.0f, l3);
            add_quad(l0, l1, l2, l3, 0.86f, 0.85f, 0.79f);
        }
    }

    /* Continuous pit wall and signalling platform. */
    const float wall_lateral = inside * (road_half + 3.4f);
    const unsigned wall_segments = 32u;
    for (unsigned i = 0; i < wall_segments; i++)
    {
        const float da = start + (finish - start) *
            (float)i / (float)wall_segments;
        const float db = start + (finish - start) *
            (float)(i + 1u) / (float)wall_segments;
        TrackPose pa, pb;
        if (!track_sample(da, 0.0f, &pa) || !track_sample(db, 0.0f, &pb))
            continue;

        float a[3], b[3], c[3], d[3];
        point_on_pose(&pa, wall_lateral, 0.15f, 0.0f, a);
        point_on_pose(&pa, wall_lateral, 1.15f, 0.0f, b);
        point_on_pose(&pb, wall_lateral, 1.15f, 0.0f, c);
        point_on_pose(&pb, wall_lateral, 0.15f, 0.0f, d);
        add_quad(a, b, c, d, 0.72f, 0.73f, 0.70f);
    }

    /* Permanent pit garages behind the lane. */
    for (unsigned garage = 0; garage < 10u; garage++)
    {
        const float distance = 115.0f + (float)garage * 27.0f;
        TrackPose pose;
        if (track_sample(distance, 0.0f, &pose))
            add_garage(&pose, inside * (road_half + 37.0f),
                       0.0f, garage + 1u);
    }

    TrackPose tower_pose;
    if (track_sample(350.0f, 0.0f, &tower_pose))
    {
        add_box(&tower_pose, inside * (road_half + 66.0f), 0.0f,
                10.0f, 13.0f, 16.0f, 0.70f, 0.72f, 0.70f);

        float a[3], b[3], c[3], d[3];
        point_on_pose(&tower_pose, inside * (road_half + 55.9f),
                      11.0f, -5.0f, a);
        point_on_pose(&tower_pose, inside * (road_half + 55.9f),
                      11.0f, 5.0f, b);
        point_on_pose(&tower_pose, inside * (road_half + 55.9f),
                      14.0f, 5.0f, c);
        point_on_pose(&tower_pose, inside * (road_half + 55.9f),
                      14.0f, -5.0f, d);
        add_quad(a, b, c, d, 0.12f, 0.18f, 0.20f);
    }
}

static void build_grandstand_crowd(const TrackPose* pose, float lateral)
{
    static const float clothing[6][3] =
    {
        { 0.78f, 0.19f, 0.13f }, { 0.88f, 0.69f, 0.24f },
        { 0.18f, 0.31f, 0.48f }, { 0.82f, 0.82f, 0.73f },
        { 0.22f, 0.42f, 0.27f }, { 0.62f, 0.28f, 0.48f }
    };

    /* Flat, two-quad spectators fill the stepped seating. The figures are
       intentionally baked into the venue mesh: no per-frame animation,
       transparency, skeletal updates or extra draw calls. */
    for (unsigned row = 0; row < 5u; row++)
    {
        const float forward = ((float)row - 2.0f) * 7.0f;
        const float seat_height = 2.35f + (float)row * 0.95f;
        for (unsigned person = 0; person < 22u; person++)
        {
            const float across = ((float)person - 10.5f) * 2.25f;
            const float half_width = 0.16f;
            const unsigned palette = (person * 3u + row * 5u) % 6u;
            const float* color = clothing[palette];
            float a[3], b[3], c[3], d[3];
            point_on_ground_pose(pose, lateral + across - half_width,
                                 seat_height, forward, a);
            point_on_ground_pose(pose, lateral + across + half_width,
                                 seat_height, forward, b);
            point_on_ground_pose(pose, lateral + across + half_width,
                                 seat_height + 0.62f, forward, c);
            point_on_ground_pose(pose, lateral + across - half_width,
                                 seat_height + 0.62f, forward, d);
            add_quad(a, b, c, d, color[0], color[1], color[2]);

            const float head_width = 0.105f;
            point_on_ground_pose(pose, lateral + across - head_width,
                                 seat_height + 0.64f, forward, a);
            point_on_ground_pose(pose, lateral + across + head_width,
                                 seat_height + 0.64f, forward, b);
            point_on_ground_pose(pose, lateral + across + head_width,
                                 seat_height + 0.86f, forward, c);
            point_on_ground_pose(pose, lateral + across - head_width,
                                 seat_height + 0.86f, forward, d);
            add_quad(a, b, c, d, 0.72f, 0.59f, 0.43f);
        }
    }
}

static void build_grandstand(const TrackPose* pose, float lateral)
{
    /* Five stepped seating rows and a light roof create a permanent venue
       silhouette without skeletal crowd or expensive transparent materials. */
    add_box(pose, lateral, 0.0f, 30.0f, 20.0f, 0.65f,
            0.28f, 0.30f, 0.30f);
    for (unsigned row = 0; row < 5u; row++)
    {
        const float row_forward = ((float)row - 2.0f) * 7.0f;
        add_box(pose, lateral, row_forward, 29.0f, 2.6f,
                2.0f + (float)row * 0.95f,
                0.34f + row * 0.025f, 0.37f + row * 0.025f,
                0.39f + row * 0.025f);
    }

    add_box(pose, lateral - 30.0f, -18.0f, 0.6f, 0.6f, 8.5f,
            0.42f, 0.43f, 0.42f);
    add_box(pose, lateral + 30.0f, -18.0f, 0.6f, 0.6f, 8.5f,
            0.42f, 0.43f, 0.42f);
    add_box(pose, lateral - 30.0f, 18.0f, 0.6f, 0.6f, 8.5f,
            0.42f, 0.43f, 0.42f);
    add_box(pose, lateral + 30.0f, 18.0f, 0.6f, 0.6f, 8.5f,
            0.42f, 0.43f, 0.42f);

    float a[3], b[3], c[3], d[3];
    point_on_ground_pose(pose, lateral - 33.0f, 9.0f, -22.0f, a);
    point_on_ground_pose(pose, lateral + 33.0f, 9.0f, -22.0f, b);
    point_on_ground_pose(pose, lateral + 33.0f, 9.0f, 22.0f, c);
    point_on_ground_pose(pose, lateral - 33.0f, 9.0f, 22.0f, d);
    add_quad(a, b, c, d, 0.64f, 0.66f, 0.65f);

    build_grandstand_crowd(pose, lateral);
}

static void build_start_finish(void)
{
    TrackPose start_pose;
    if (!track_sample(0.0f, 0.0f, &start_pose))
        return;

    /* Checkered start/finish stripe across the full racing surface. */
    for (unsigned block = 0; block < 12u; block++)
    {
        const float lateral_a = -6.0f + (float)block;
        const float lateral_b = lateral_a + 1.0f;
        float a[3], b[3], c[3], d[3];
        point_on_pose(&start_pose, lateral_a, 0.075f, -0.35f, a);
        point_on_pose(&start_pose, lateral_b, 0.075f, -0.35f, b);
        point_on_pose(&start_pose, lateral_b, 0.075f, 0.35f, c);
        point_on_pose(&start_pose, lateral_a, 0.075f, 0.35f, d);
        const bool white = (block & 1u) == 0u;
        add_quad(a, b, c, d, white ? 0.90f : 0.08f,
                 white ? 0.90f : 0.08f, white ? 0.86f : 0.08f);
    }

    /* Grid boxes on the approach to the first corner. */
    for (unsigned row = 0; row < 7u; row++)
    {
        const float distance = 32.0f + (float)row * 16.0f;
        TrackPose pose;
        if (!track_sample(distance, 0.0f, &pose))
            continue;

        for (int side_index = -1; side_index <= 1; side_index += 2)
        {
            const float side = (float)side_index;
            float a[3], b[3], c[3], d[3];
            point_on_pose(&pose, side * 3.7f, 0.078f, -2.4f, a);
            point_on_pose(&pose, side * 1.4f, 0.078f, -2.4f, b);
            point_on_pose(&pose, side * 1.4f, 0.078f, 2.4f, c);
            point_on_pose(&pose, side * 3.7f, 0.078f, 2.4f, d);
            add_quad(a, b, c, d, 0.88f, 0.88f, 0.83f);
        }
    }

    TrackPose gantry_pose;
    if (!track_sample(24.0f, 0.0f, &gantry_pose))
        return;

    add_box(&gantry_pose, -8.0f, 0.0f, 0.65f, 0.65f, 9.0f,
            0.30f, 0.32f, 0.33f);
    add_box(&gantry_pose, 8.0f, 0.0f, 0.65f, 0.65f, 9.0f,
            0.30f, 0.32f, 0.33f);
    add_box(&gantry_pose, 0.0f, 0.0f, 8.8f, 0.75f, 0.75f,
            0.24f, 0.26f, 0.28f);
}

static void build_marshal_posts_and_signage(void)
{
    const float road_half = track_get_road_width() * 0.5f;
    const unsigned count = 12u;

    for (unsigned i = 0; i < count; i++)
    {
        const float distance = track_get_length() *
            ((float)i + 0.35f) / (float)count;
        TrackPose pose;
        if (!track_sample(distance, 0.0f, &pose))
            continue;

        const float side = pose.curvature >= 0.0f ? -1.0f : 1.0f;
        const float lateral = side * (road_half + 31.0f);
        add_box(&pose, lateral, 0.0f, 2.0f, 2.0f, 2.4f,
                0.78f, 0.56f, 0.12f);

        float a[3], b[3], c[3], d[3];
        point_on_pose(&pose, lateral - 2.4f, 2.8f, -3.0f, a);
        point_on_pose(&pose, lateral + 2.4f, 2.8f, -3.0f, b);
        point_on_pose(&pose, lateral + 2.4f, 2.8f, 3.0f, c);
        point_on_pose(&pose, lateral - 2.4f, 2.8f, 3.0f, d);
        add_quad(a, b, c, d, 0.82f, 0.84f, 0.78f);
    }
}


/* Long Beach is a coastal city circuit: unlike North Ridge it needs a
   continuous urban ground plane and a visible waterfront beyond the road. */
static void add_world_quad(float x0, float z0, float x1, float z1,
                           float y, float red, float green, float blue)
{
    float a[3] = { x0, y, z0 };
    float b[3] = { x1, y, z0 };
    float c[3] = { x1, y, z1 };
    float d[3] = { x0, y, z1 };
    add_quad(a, b, c, d, red, green, blue);
}

/* Large city-street strips are divided into short parcels and omitted only
   where they approach the actual circuit corridor. This prevents the
   decorative 2D street planes from being drawn over the 3D racing surface. */
static void add_world_quad_avoiding_track(
    float x0, float z0, float x1, float z1,
    float y, float red, float green, float blue)
{
    const float span_x = fabsf(x1 - x0);
    const float span_z = fabsf(z1 - z0);
    const float span = span_x > span_z ? span_x : span_z;
    const unsigned segments = (unsigned)ceilf(span / 16.0f);
    if (segments == 0u)
        return;

    for (unsigned i = 0; i < segments; i++)
    {
        float ax = x0, az = z0, bx = x1, bz = z1;
        const float t0 = (float)i / (float)segments;
        const float t1 = (float)(i + 1u) / (float)segments;
        if (span_x >= span_z)
        {
            ax = x0 + (x1 - x0) * t0;
            bx = x0 + (x1 - x0) * t1;
        }
        else
        {
            az = z0 + (z1 - z0) * t0;
            bz = z0 + (z1 - z0) * t1;
        }

        if (terrain_cell_near_track(ax, az, bx, bz))
            continue;
        add_world_quad(ax, az, bx, bz, y, red, green, blue);
    }
}

static void add_world_box(float x0, float y0, float z0,
                           float x1, float y1, float z1,
                           float red, float green, float blue);

static void build_long_beach_ground(void)
{
    /* A continuous city parcel surface now fills the entire circuit footprint.
       The subtle parcel variation keeps the ground readable without a costly
       terrain height field or a high-frequency texture. */
    const float min_x = -1650.0f;
    const float max_x = 1050.0f;
    const float min_z = -350.0f;
    const float max_z = 1050.0f;
    const unsigned columns = 31u;
    const unsigned rows = 25u;

    for (unsigned row = 0; row + 1u < rows; row++)
    {
        for (unsigned column = 0; column + 1u < columns; column++)
        {
            const float x0 = min_x + (max_x - min_x) *
                (float)column / (float)(columns - 1u);
            const float x1 = min_x + (max_x - min_x) *
                (float)(column + 1u) / (float)(columns - 1u);
            const float z0 = min_z + (max_z - min_z) *
                (float)row / (float)(rows - 1u);
            const float z1 = min_z + (max_z - min_z) *
                (float)(row + 1u) / (float)(rows - 1u);
            const float variation = (float)((row * 7u + column * 3u) % 5u);
            const float tint = 0.96f + variation * 0.012f;
            add_adaptive_flat_ground_cell(
                x0, z0, x1, z1, -0.035f,
                0.48f * tint, 0.47f * tint, 0.43f * tint);
        }
    }

    /* Downtown street grid: broad dark asphalt lanes with concrete sidewalks.
       This gives the circuit a city context instead of a floating road island. */
    for (unsigned road = 0; road < 9u; road++)
    {
        const float x = -1500.0f + (float)road * 300.0f;
        add_world_quad_avoiding_track(x - 9.0f, min_z, x + 9.0f, max_z,
                       -0.005f, 0.24f, 0.25f, 0.25f);
        add_world_quad_avoiding_track(x - 13.0f, min_z, x - 9.0f, max_z,
                       0.002f, 0.63f, 0.61f, 0.56f);
        add_world_quad_avoiding_track(x + 9.0f, min_z, x + 13.0f, max_z,
                       0.002f, 0.63f, 0.61f, 0.56f);
    }

    for (unsigned road = 0; road < 6u; road++)
    {
        const float z = -250.0f + (float)road * 250.0f;
        add_world_quad_avoiding_track(min_x, z - 8.0f, max_x, z + 8.0f,
                       -0.004f, 0.25f, 0.26f, 0.26f);
        add_world_quad_avoiding_track(min_x, z - 12.0f, max_x, z - 8.0f,
                       0.003f, 0.65f, 0.63f, 0.58f);
        add_world_quad_avoiding_track(min_x, z + 8.0f, max_x, z + 12.0f,
                       0.003f, 0.65f, 0.63f, 0.58f);
    }

    /* Open concrete apron near the waterfront and a continuous seawall. */
    add_world_quad(-1650.0f, -370.0f, 1050.0f, -350.0f,
                   0.012f, 0.58f, 0.56f, 0.50f);
    add_world_quad(-1650.0f, -350.0f, 1050.0f, -345.0f,
                   0.12f, 0.43f, 0.45f, 0.45f);
    add_world_box(-1650.0f, 0.0f, -351.0f,
                  1050.0f, 1.15f, -345.0f,
                  0.40f, 0.43f, 0.44f);
}

static void add_city_asset_world(const LongBeachAssetVertex* vertices,
                                  size_t vertex_count,
                                  float center_x, float center_z,
                                  float scale, float yaw)
{
    if (vertices == NULL || vertex_count < 3u ||
        (vertex_count % 3u) != 0u)
        return;

    const float cosine = cosf(yaw);
    const float sine = sinf(yaw);
    float min_x = vertices[0].x, max_x = vertices[0].x;
    float min_y = vertices[0].y, max_y = vertices[0].y;
    float min_z = vertices[0].z, max_z = vertices[0].z;

    for (size_t i = 0; i < vertex_count; i++)
    {
        min_x = fminf(min_x, vertices[i].x);
        max_x = fmaxf(max_x, vertices[i].x);
        min_y = fminf(min_y, vertices[i].y);
        max_y = fmaxf(max_y, vertices[i].y);
        min_z = fminf(min_z, vertices[i].z);
        max_z = fmaxf(max_z, vertices[i].z);
    }

    const float object_height = (max_y - min_y) * scale;
    const float object_radius = 0.5f * sqrtf(
        (max_x - min_x) * (max_x - min_x) +
        (max_z - min_z) * (max_z - min_z)) * scale;
    if (object_height >= 4.0f && object_radius >= 2.0f)
    {
        const float local_center_x = (min_x + max_x) * 0.5f;
        const float local_center_z = (min_z + max_z) * 0.5f;
        const float caster_x = center_x +
            (local_center_x * cosine + local_center_z * sine) * scale;
        const float caster_z = center_z +
            (-local_center_x * sine + local_center_z * cosine) * scale;
        register_shadow_caster(caster_x,
            track_ground_height(caster_x, caster_z) +
                min_y * scale + 0.035f,
            caster_z, object_height, object_radius, 0.16f);
    }

    for (size_t i = 0; i + 2u < vertex_count; i += 3u)
    {
        float world[3][3];
        float red = 0.0f, green = 0.0f, blue = 0.0f;
        for (unsigned corner = 0; corner < 3u; corner++)
        {
            const LongBeachAssetVertex* source = &vertices[i + corner];
            world[corner][0] = center_x +
                (source->x * cosine + source->z * sine) * scale;
            world[corner][2] = center_z +
                (-source->x * sine + source->z * cosine) * scale;
            world[corner][1] = track_ground_height(
                world[corner][0], world[corner][2]) +
                source->y * scale + 0.035f;
            red += source->r;
            green += source->g;
            blue += source->b;
        }
        add_triangle(world[0], world[1], world[2],
                     red / 3.0f, green / 3.0f, blue / 3.0f);
    }
}

static void add_long_beach_palm(float x, float z, float height, float lean)
{
    const float scale = height / 1.5146f;
    add_city_asset_world(lb_asset_palm_tree,
                         LB_ASSET_PALM_TREE_VERTEX_COUNT,
                         x, z, scale, lean * 0.08f);
}

static void build_long_beach_waterfront(void)
{
    /* Water lies beyond the south-side seawall; the flat plane is deliberately
       simple and can later be replaced with a low-cost animated harbor shader. */
    add_world_quad(-1800.0f, -1500.0f, 1200.0f, -350.0f,
                   -0.24f, 0.08f, 0.31f, 0.43f);
    add_world_quad(-1800.0f, -720.0f, 1200.0f, -714.0f,
                   -0.22f, 0.10f, 0.34f, 0.46f);

    /* Four simple finger piers and crosswalks into the marina basin. */
    for (unsigned pier = 0; pier < 4u; pier++)
    {
        const float x = -1200.0f + (float)pier * 800.0f;
        add_world_quad(x - 8.0f, -350.0f, x + 8.0f, -610.0f,
                       0.025f, 0.43f, 0.34f, 0.23f);
        add_world_quad(x - 10.0f, -350.0f, x + 10.0f, -365.0f,
                       0.045f, 0.55f, 0.46f, 0.32f);
    }

    /* Palm-lined public waterfront promenade. */
    for (unsigned palm = 0; palm < 16u; palm++)
    {
        const float x = -1500.0f + (float)palm * 165.0f;
        add_long_beach_palm(x, -315.0f, 10.0f + (float)(palm % 3u),
                            (palm & 1u) ? 0.65f : -0.45f);
    }

    /* CC0 speedboat meshes are placed in the harbor after the shared
       asset transform helper is defined. */

}

static void add_city_asset_mesh(const LongBeachAssetVertex* vertices,
                                size_t vertex_count,
                                const TrackPose* pose,
                                float lateral, float scale)
{
    if (vertices == NULL || pose == NULL || vertex_count < 3u ||
        (vertex_count % 3u) != 0u)
        return;

    float min_x = vertices[0].x, max_x = vertices[0].x;
    float min_y = vertices[0].y, max_y = vertices[0].y;
    float min_z = vertices[0].z, max_z = vertices[0].z;
    for (size_t i = 1u; i < vertex_count; i++)
    {
        min_x = fminf(min_x, vertices[i].x);
        max_x = fmaxf(max_x, vertices[i].x);
        min_y = fminf(min_y, vertices[i].y);
        max_y = fmaxf(max_y, vertices[i].y);
        min_z = fminf(min_z, vertices[i].z);
        max_z = fmaxf(max_z, vertices[i].z);
    }

    const float object_height = (max_y - min_y) * scale;
    const float object_radius = 0.5f * sqrtf(
        (max_x - min_x) * (max_x - min_x) +
        (max_z - min_z) * (max_z - min_z)) * scale;
    if (object_height >= 4.0f && object_radius >= 2.0f)
    {
        const float center_lateral =
            lateral + (min_x + max_x) * 0.5f * scale;
        const float center_forward = (min_z + max_z) * 0.5f * scale;
        const float caster_x = pose->position[0] +
            pose->right[0] * center_lateral +
            pose->forward[0] * center_forward;
        const float caster_z = pose->position[2] +
            pose->right[2] * center_lateral +
            pose->forward[2] * center_forward;
        register_shadow_caster(caster_x,
            track_ground_height(caster_x, caster_z) +
                min_y * scale + 0.035f,
            caster_z, object_height, object_radius, 0.16f);
    }

    for (size_t i = 0; i + 2u < vertex_count; i += 3u)
    {
        float world[3][3];
        float red = 0.0f, green = 0.0f, blue = 0.0f;

        for (unsigned corner = 0; corner < 3u; corner++)
        {
            const LongBeachAssetVertex* source = &vertices[i + corner];
            const float local_lateral = lateral + source->x * scale;
            const float local_forward = source->z * scale;
            world[corner][0] = pose->position[0] +
                pose->right[0] * local_lateral +
                pose->forward[0] * local_forward;
            world[corner][2] = pose->position[2] +
                pose->right[2] * local_lateral +
                pose->forward[2] * local_forward;
            world[corner][1] = track_ground_height(
                world[corner][0], world[corner][2]) +
                source->y * scale + 0.035f;
            red += source->r;
            green += source->g;
            blue += source->b;
        }

        add_triangle(world[0], world[1], world[2],
                     red / 3.0f, green / 3.0f, blue / 3.0f);
    }
}

static void add_city_asset_at_distance(const LongBeachAssetVertex* vertices,
                                       size_t vertex_count,
                                       float distance, float lateral,
                                       float scale)
{
    TrackPose pose;
    if (track_sample(distance, 0.0f, &pose))
    {
        const float north_side = pose.right[2] >= 0.0f ? 1.0f : -1.0f;
        add_city_asset_mesh(vertices, vertex_count, &pose,
                            north_side * lateral, scale);
    }
}

static void add_city_asset_at_distance_side(
    const LongBeachAssetVertex* vertices, size_t vertex_count,
    float distance, float lateral, float scale, float side)
{
    TrackPose pose;
    if (track_sample(distance, 0.0f, &pose))
        add_city_asset_mesh(vertices, vertex_count, &pose,
                            side * lateral, scale);
}

static void build_long_beach_asset_buildings(void)
{
    /* The skyline hero remains full detail; distant tower masses use the
       matching low-detail meshes to keep the city within the environment
       vertex budget without removing its architectural silhouette. */
    add_city_asset_at_distance(
        lb_asset_low_building_a, LB_ASSET_LOW_BUILDING_A_VERTEX_COUNT,
        1510.0f, 105.0f, 24.0f);
    add_city_asset_at_distance(
        lb_asset_low_building_f, LB_ASSET_LOW_BUILDING_F_VERTEX_COUNT,
        1760.0f, 112.0f, 26.0f);
    add_city_asset_at_distance(
        lb_asset_skyscraper_a, LB_ASSET_SKYSCRAPER_A_VERTEX_COUNT,
        2200.0f, 145.0f, 20.0f);

    for (unsigned i = 0; i < 2u; i++)
    {
        const float distance = 180.0f + (float)i * 292.0f;
        const float scale = 17.0f + (float)(i % 3u);
        add_city_asset_at_distance(
            lb_asset_low_building_wide_a,
            LB_ASSET_LOW_BUILDING_WIDE_A_VERTEX_COUNT,
            distance, 95.0f + (float)(i % 2u) * 28.0f,
            scale);
    }

    add_city_asset_at_distance(
        lb_asset_low_building_a, LB_ASSET_LOW_BUILDING_A_VERTEX_COUNT,
        1240.0f, 82.0f, 9.0f);
    add_city_asset_at_distance(
        lb_asset_low_building_f, LB_ASSET_LOW_BUILDING_F_VERTEX_COUNT,
        2650.0f, 88.0f, 9.0f);

    /* Fill both sides of the downtown street grid with additional CC0
       low-detail architecture. These are distant block masses, not trackside
       hero buildings, so the low-triangle variants are used deliberately. */
    for (unsigned i = 0; i < 2u; i++)
    {
        const float distance = 420.0f + (float)i * 365.0f;
        const float lateral = 112.0f + (float)(i % 3u) * 18.0f;
        add_city_asset_at_distance_side(
            lb_asset_low_building_wide_a,
            LB_ASSET_LOW_BUILDING_WIDE_A_VERTEX_COUNT,
            distance, lateral, 15.0f + (float)(i % 2u), -1.0f);
    }

    /* Period street furniture is reused at a modest density along the course. */
    for (unsigned i = 0; i < 3u; i++)
    {
        const float distance = 320.0f + (float)i * 510.0f;
        add_city_asset_at_distance(
            lb_asset_street_light, LB_ASSET_STREET_LIGHT_VERTEX_COUNT,
            distance, 11.0f, 7.0f);
        add_city_asset_at_distance(
            lb_asset_street_light, LB_ASSET_STREET_LIGHT_VERTEX_COUNT,
            distance, -11.0f, 7.0f);
    }

    add_city_asset_at_distance(
        lb_asset_traffic_light, LB_ASSET_TRAFFIC_LIGHT_VERTEX_COUNT,
        1420.0f, 17.0f, 7.0f);
    add_city_asset_at_distance(
        lb_asset_traffic_light, LB_ASSET_TRAFFIC_LIGHT_VERTEX_COUNT,
        1780.0f, -17.0f, 7.0f);
    add_city_asset_at_distance(
        lb_asset_traffic_light, LB_ASSET_TRAFFIC_LIGHT_VERTEX_COUNT,
        2200.0f, 17.0f, 7.0f);

    /* Four source-model speedboats sit at varied moorings beyond the seawall. */
    add_city_asset_world(lb_asset_speed_boat, LB_ASSET_SPEED_BOAT_VERTEX_COUNT,
                         -930.0f, -285.0f, 10.0f, 0.35f);
    add_city_asset_world(lb_asset_speed_boat, LB_ASSET_SPEED_BOAT_VERTEX_COUNT,
                         -430.0f, -390.0f, 10.0f, -0.15f);
}

/* Long Beach building silhouettes use baked CC0 architectural meshes rather
   than repeated box-only placeholders. */
static void build_long_beach_underpass(float distance, float length,
                                          float half_width, float height,
                                          float concrete)
{
    const unsigned segments = 6u;
    for (unsigned i = 0; i < segments; i++)
    {
        const float da = distance + length * (float)i / (float)segments;
        const float db = distance + length * (float)(i + 1u) / (float)segments;
        TrackPose pa, pb;
        if (!track_sample(da, 0.0f, &pa) ||
            !track_sample(db, 0.0f, &pb))
            continue;

        float left_a[3], left_b[3], left_top_a[3], left_top_b[3];
        float right_a[3], right_b[3], right_top_a[3], right_top_b[3];
        point_on_ground_pose(&pa, -half_width, 0.0f, 0.0f, left_a);
        point_on_ground_pose(&pb, -half_width, 0.0f, 0.0f, left_b);
        point_on_ground_pose(&pa, -half_width, height, 0.0f, left_top_a);
        point_on_ground_pose(&pb, -half_width, height, 0.0f, left_top_b);
        point_on_ground_pose(&pa, half_width, 0.0f, 0.0f, right_a);
        point_on_ground_pose(&pb, half_width, 0.0f, 0.0f, right_b);
        point_on_ground_pose(&pa, half_width, height, 0.0f, right_top_a);
        point_on_ground_pose(&pb, half_width, height, 0.0f, right_top_b);

        add_quad(left_a, left_b, left_top_b, left_top_a,
                 concrete, concrete * 1.02f, concrete * 1.04f);
        add_quad(right_b, right_a, right_top_a, right_top_b,
                 concrete, concrete * 1.02f, concrete * 1.04f);

        float roof_a[3], roof_b[3], roof_c[3], roof_d[3];
        point_on_ground_pose(&pa, -half_width, height, 0.0f, roof_a);
        point_on_ground_pose(&pb, -half_width, height, 0.0f, roof_b);
        point_on_ground_pose(&pb, half_width, height, 0.0f, roof_c);
        point_on_ground_pose(&pa, half_width, height, 0.0f, roof_d);
        add_quad(roof_a, roof_b, roof_c, roof_d,
                 concrete * 0.90f, concrete * 0.92f, concrete * 0.94f);

        /* Continuous dark window bands make the garage/underpass read as
           occupied architecture rather than two blank retaining walls. */
        float glass_la[3], glass_lb[3], glass_lc[3], glass_ld[3];
        float glass_ra[3], glass_rb[3], glass_rc[3], glass_rd[3];
        point_on_ground_pose(&pa, -half_width - 0.015f, 2.8f, 0.0f, glass_la);
        point_on_ground_pose(&pb, -half_width - 0.015f, 2.8f, 0.0f, glass_lb);
        point_on_ground_pose(&pb, -half_width - 0.015f, 6.4f, 0.0f, glass_lc);
        point_on_ground_pose(&pa, -half_width - 0.015f, 6.4f, 0.0f, glass_ld);
        point_on_ground_pose(&pa, half_width + 0.015f, 2.8f, 0.0f, glass_ra);
        point_on_ground_pose(&pb, half_width + 0.015f, 2.8f, 0.0f, glass_rb);
        point_on_ground_pose(&pb, half_width + 0.015f, 6.4f, 0.0f, glass_rc);
        point_on_ground_pose(&pa, half_width + 0.015f, 6.4f, 0.0f, glass_rd);
        add_quad(glass_la, glass_lb, glass_lc, glass_ld,
                 0.12f, 0.20f, 0.24f);
        add_quad(glass_rb, glass_ra, glass_rd, glass_rc,
                 0.12f, 0.20f, 0.24f);

        /* Small ceiling light panels help the player read the covered section. */
        float light_a[3], light_b[3], light_c[3], light_d[3];
        point_on_ground_pose(&pa, -1.0f, height - 0.08f, 0.0f, light_a);
        point_on_ground_pose(&pb, -1.0f, height - 0.08f, 0.0f, light_b);
        point_on_ground_pose(&pb, 1.0f, height - 0.08f, 0.0f, light_c);
        point_on_ground_pose(&pa, 1.0f, height - 0.08f, 0.0f, light_d);
        add_quad(light_a, light_b, light_c, light_d,
                 0.78f, 0.76f, 0.64f);
    }

    /* Portal fascia at each end. */
    for (unsigned end = 0; end < 2u; end++)
    {
        TrackPose pose;
        if (!track_sample(distance + (end ? length : 0.0f), 0.0f, &pose))
            continue;
        float a[3], b[3], c[3], d[3];
        point_on_ground_pose(&pose, -half_width, height - 0.8f, 0.0f, a);
        point_on_ground_pose(&pose, half_width, height - 0.8f, 0.0f, b);
        point_on_ground_pose(&pose, half_width, height, 0.0f, c);
        point_on_ground_pose(&pose, -half_width, height, 0.0f, d);
        add_quad(a, b, c, d, 0.78f, 0.69f, 0.50f);
    }
}

static void build_long_beach_bridge(float distance, float span,
                                    float height, float fascia_red,
                                    float fascia_green, float fascia_blue)
{
    TrackPose pa, pb;
    if (!track_sample(distance - span * 0.5f, 0.0f, &pa) ||
        !track_sample(distance + span * 0.5f, 0.0f, &pb))
        return;

    const float half_width = 14.0f;
    float deck_a[3], deck_b[3], deck_c[3], deck_d[3];
    point_on_ground_pose(&pa, -half_width, height, 0.0f, deck_a);
    point_on_ground_pose(&pb, -half_width, height, 0.0f, deck_b);
    point_on_ground_pose(&pb, half_width, height, 0.0f, deck_c);
    point_on_ground_pose(&pa, half_width, height, 0.0f, deck_d);
    add_quad(deck_a, deck_b, deck_c, deck_d,
             0.56f, 0.57f, 0.55f);

    /* Side parapets and a coloured event fascia across the bridge front. */
    for (int side = -1; side <= 1; side += 2)
    {
        float a[3], b[3], c[3], d[3];
        point_on_ground_pose(&pa, (float)side * half_width, height, 0.0f, a);
        point_on_ground_pose(&pb, (float)side * half_width, height, 0.0f, b);
        point_on_ground_pose(&pb, (float)side * half_width, height + 1.2f, 0.0f, c);
        point_on_ground_pose(&pa, (float)side * half_width, height + 1.2f, 0.0f, d);
        add_quad(a, b, c, d, 0.38f, 0.42f, 0.43f);
    }

    float fascia_a[3], fascia_b[3], fascia_c[3], fascia_d[3];
    point_on_ground_pose(&pa, -half_width, height + 0.2f, 0.0f, fascia_a);
    point_on_ground_pose(&pa, half_width, height + 0.2f, 0.0f, fascia_b);
    point_on_ground_pose(&pa, half_width, height + 1.4f, 0.0f, fascia_c);
    point_on_ground_pose(&pa, -half_width, height + 1.4f, 0.0f, fascia_d);
    add_quad(fascia_a, fascia_b, fascia_c, fascia_d,
             fascia_red, fascia_green, fascia_blue);

    /* Concrete supports stand outside the racing surface. */
    for (int side = -1; side <= 1; side += 2)
    {
        const float lateral = (float)side * 13.0f;
        float base_a[3], base_b[3], top_a[3], top_b[3];
        point_on_ground_pose(&pa, lateral - 0.65f, 0.0f, 0.0f, base_a);
        point_on_ground_pose(&pb, lateral - 0.65f, 0.0f, 0.0f, base_b);
        point_on_ground_pose(&pb, lateral - 0.65f, height, 0.0f, top_b);
        point_on_ground_pose(&pa, lateral - 0.65f, height, 0.0f, top_a);
        add_quad(base_a, base_b, top_b, top_a,
                 0.52f, 0.53f, 0.52f);
        point_on_ground_pose(&pa, lateral + 0.65f, 0.0f, 0.0f, base_a);
        point_on_ground_pose(&pb, lateral + 0.65f, 0.0f, 0.0f, base_b);
        point_on_ground_pose(&pb, lateral + 0.65f, height, 0.0f, top_b);
        point_on_ground_pose(&pa, lateral + 0.65f, height, 0.0f, top_a);
        add_quad(base_b, base_a, top_a, top_b,
                 0.52f, 0.53f, 0.52f);
    }
}

static void add_world_box(float x0, float y0, float z0,
                           float x1, float y1, float z1,
                           float red, float green, float blue)
{
    const float box_height = fabsf(y1 - y0);
    const float box_radius = 0.5f * sqrtf(
        (x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    if (box_height >= 4.0f && box_radius >= 3.0f)
        register_shadow_caster((x0 + x1) * 0.5f,
            fminf(y0, y1), (z0 + z1) * 0.5f,
            box_height, box_radius, 0.16f);

    float p000[3] = { x0, y0, z0 };
    float p100[3] = { x1, y0, z0 };
    float p110[3] = { x1, y0, z1 };
    float p010[3] = { x0, y0, z1 };
    float p001[3] = { x0, y1, z0 };
    float p101[3] = { x1, y1, z0 };
    float p111[3] = { x1, y1, z1 };
    float p011[3] = { x0, y1, z1 };
    add_quad(p000, p100, p110, p010, red, green, blue);
    add_quad(p001, p011, p111, p101, red * 1.04f, green * 1.04f, blue * 1.04f);
    add_quad(p000, p010, p011, p001, red * 0.88f, green * 0.88f, blue * 0.88f);
    add_quad(p100, p101, p111, p110, red * 0.92f, green * 0.92f, blue * 0.92f);
    add_quad(p000, p001, p101, p100, red * 0.95f, green * 0.95f, blue * 0.95f);
    add_quad(p010, p110, p111, p011, red * 0.90f, green * 0.90f, blue * 0.90f);
}

static void add_vertical_window_x(float x, float y0, float y1,
                                  float z0, float z1,
                                  float red, float green, float blue)
{
    float a[3] = { x, y0, z0 };
    float b[3] = { x, y0, z1 };
    float c[3] = { x, y1, z1 };
    float d[3] = { x, y1, z0 };
    add_quad(a, b, c, d, red, green, blue);
}

static void add_vertical_window_z(float z, float y0, float y1,
                                  float x0, float x1,
                                  float red, float green, float blue)
{
    float a[3] = { x0, y0, z };
    float b[3] = { x1, y0, z };
    float c[3] = { x1, y1, z };
    float d[3] = { x0, y1, z };
    add_quad(a, b, c, d, red, green, blue);
}

static void build_long_beach_hyatt_regency(void)
{
    /* Approximate 1983 hotel tower and podium, positioned west of the Arena
       and north-west of the lagoon as shown on the 1981 site plan. */
    add_world_box(-680.0f, 0.0f, 255.0f,
                  -520.0f, 11.0f, 385.0f,
                  0.62f, 0.60f, 0.55f);
    add_world_box(-645.0f, 11.0f, 282.0f,
                  -555.0f, 64.0f, 358.0f,
                  0.69f, 0.68f, 0.63f);

    for (unsigned floor = 0; floor < 17u; floor++)
    {
        const float y0 = 13.0f + (float)floor * 2.85f;
        const float y1 = y0 + 1.75f;
        for (unsigned bay = 0; bay < 10u; bay++)
        {
            const float x0 = -641.0f + (float)bay * 8.2f;
            const float x1 = x0 + 5.4f;
            add_vertical_window_z(281.96f, y0, y1, x0, x1,
                                  0.15f, 0.25f, 0.31f);
            add_vertical_window_z(358.04f, y0, y1, x0, x1,
                                  0.15f, 0.25f, 0.31f);
        }
        for (unsigned bay = 0; bay < 8u; bay++)
        {
            const float z0 = 286.0f + (float)bay * 8.8f;
            const float z1 = z0 + 5.7f;
            add_vertical_window_x(-645.04f, y0, y1, z0, z1,
                                  0.14f, 0.23f, 0.29f);
            add_vertical_window_x(-554.96f, y0, y1, z0, z1,
                                  0.14f, 0.23f, 0.29f);
        }
    }

    /* Rooftop plant, podium entrance and a projecting porte-cochere. */
    add_world_box(-625.0f, 64.0f, 300.0f,
                  -575.0f, 68.0f, 340.0f,
                  0.43f, 0.44f, 0.42f);
    add_world_box(-615.0f, 11.0f, 245.0f,
                  -585.0f, 14.0f, 282.0f,
                  0.72f, 0.69f, 0.59f);
}

static void build_long_beach_convention_center(void)
{
    /* Low-span exhibition hall and separate auditorium volume. */
    add_world_box(-485.0f, 0.0f, 185.0f,
                  -270.0f, 14.0f, 275.0f,
                  0.60f, 0.59f, 0.54f);
    add_world_box(-475.0f, 0.0f, 315.0f,
                  -345.0f, 16.0f, 395.0f,
                  0.57f, 0.57f, 0.53f);

    for (unsigned bay = 0; bay < 22u; bay++)
    {
        const float x0 = -480.0f + (float)bay * 9.0f;
        const float x1 = x0 + 6.0f;
        add_vertical_window_z(184.96f, 3.0f, 9.5f, x0, x1,
                              0.14f, 0.23f, 0.27f);
        add_vertical_window_z(275.04f, 3.0f, 9.5f, x0, x1,
                              0.14f, 0.23f, 0.27f);
    }
    for (unsigned bay = 0; bay < 13u; bay++)
    {
        const float x0 = -472.0f + (float)bay * 9.0f;
        const float x1 = x0 + 5.5f;
        add_vertical_window_z(314.96f, 3.5f, 11.0f, x0, x1,
                              0.15f, 0.23f, 0.27f);
        add_vertical_window_z(395.04f, 3.5f, 11.0f, x0, x1,
                              0.15f, 0.23f, 0.27f);
    }

    /* Roof parapets and mechanical plant boxes. */
    add_world_box(-495.0f, 14.0f, 175.0f,
                  -260.0f, 16.0f, 285.0f,
                  0.48f, 0.49f, 0.47f);
    add_world_box(-460.0f, 16.0f, 340.0f,
                  -425.0f, 20.0f, 370.0f,
                  0.43f, 0.44f, 0.42f);
    add_world_box(-390.0f, 16.0f, 330.0f,
                  -360.0f, 19.0f, 365.0f,
                  0.43f, 0.44f, 0.42f);
}

static void build_long_beach_arena(void)
{
    /* The 1981 plan depicts the Arena as a circular building with a segmented
       projecting perimeter. A 32-sided ellipse keeps the shape inexpensive. */
    const float center_x = -205.0f;
    const float center_z = 245.0f;
    const float radius_x = 62.0f;
    const float radius_z = 47.0f;
    const unsigned segments = 32u;

    for (unsigned i = 0; i < segments; i++)
    {
        const float a0 = (float)i * 6.28318530718f / (float)segments;
        const float a1 = (float)(i + 1u) * 6.28318530718f / (float)segments;
        float p0[3] = { center_x + cosf(a0) * radius_x, 0.0f,
                        center_z + sinf(a0) * radius_z };
        float p1[3] = { center_x + cosf(a1) * radius_x, 0.0f,
                        center_z + sinf(a1) * radius_z };
        float p2[3] = { center_x + cosf(a1) * radius_x, 5.0f,
                        center_z + sinf(a1) * radius_z };
        float p3[3] = { center_x + cosf(a0) * radius_x, 5.0f,
                        center_z + sinf(a0) * radius_z };
        float p4[3] = { p2[0], 14.5f, p2[2] };
        float p5[3] = { p3[0], 14.5f, p3[2] };
        float p6[3] = { p4[0], 17.0f, p4[2] };
        float p7[3] = { p5[0], 17.0f, p5[2] };
        add_quad(p0, p1, p2, p3, 0.55f, 0.55f, 0.51f);
        add_quad(p3, p2, p4, p5, 0.15f, 0.23f, 0.27f);
        add_quad(p5, p4, p6, p7, 0.60f, 0.59f, 0.54f);
        float roof_center[3] = { center_x, 17.0f, center_z };
        add_triangle(roof_center, p6, p7, 0.48f, 0.49f, 0.47f);
    }

    /* Repeated projecting stair/equipment bays around the perimeter. */
    for (unsigned tower = 0; tower < 12u; tower++)
    {
        const float angle = (float)tower * 6.28318530718f / 12.0f;
        const float x = center_x + cosf(angle) * 62.0f;
        const float z = center_z + sinf(angle) * 47.0f;
        add_world_box(x - 4.0f, 0.0f, z - 5.0f,
                      x + 4.0f, 18.0f, z + 5.0f,
                      0.63f, 0.62f, 0.57f);
        add_world_box(x - 4.3f, 6.0f, z - 5.3f,
                      x + 4.3f, 12.5f, z + 5.3f,
                      0.14f, 0.22f, 0.26f);
    }
}

static void build_long_beach_lagoon_and_boardwalk(void)
{
    const float center_x = -205.0f;
    const float center_z = 112.0f;
    const float radius_x = 92.0f;
    const float radius_z = 36.0f;
    const unsigned segments = 32u;
    float center[3] = { center_x, 0.025f, center_z };

    for (unsigned i = 0; i < segments; i++)
    {
        const float a0 = (float)i * 6.28318530718f / (float)segments;
        const float a1 = (float)(i + 1u) * 6.28318530718f / (float)segments;
        float a[3] = { center_x + cosf(a0) * radius_x, 0.025f,
                       center_z + sinf(a0) * radius_z };
        float b[3] = { center_x + cosf(a1) * radius_x, 0.025f,
                       center_z + sinf(a1) * radius_z };
        add_triangle(center, a, b, 0.10f, 0.34f, 0.43f);
    }

    /* Small planted island and boardwalk bridge across the lagoon. */
    add_world_quad(-226.0f, 104.0f, -184.0f, 120.0f,
                   0.06f, 0.22f, 0.38f, 0.20f);
    add_world_quad(-315.0f, 104.0f, -95.0f, 120.0f,
                   1.35f, 0.48f, 0.38f, 0.27f);
    add_world_quad(-315.0f, 102.0f, -95.0f, 104.0f,
                   2.0f, 0.54f, 0.46f, 0.34f);

    /* Pedestrian bridge from the hotel/boardwalk side toward the Arena. */
    add_world_quad(-212.0f, 148.0f, -198.0f, 213.0f,
                   2.1f, 0.55f, 0.47f, 0.35f);
    add_world_quad(-214.0f, 148.0f, -212.0f, 213.0f,
                   3.2f, 0.38f, 0.42f, 0.42f);
    add_world_quad(-198.0f, 148.0f, -196.0f, 213.0f,
                   3.2f, 0.38f, 0.42f, 0.42f);

    /* Five low stepped terraces and the service/chiller building. */
    for (unsigned step = 0; step < 5u; step++)
    {
        const float z = 58.0f + (float)step * 5.0f;
        add_world_quad(-285.0f, z, -125.0f, z + 5.0f,
                       0.12f + (float)step * 0.12f,
                       0.55f, 0.53f, 0.48f);
    }
    add_world_box(-500.0f, 0.0f, 390.0f,
                  -470.0f, 8.0f, 410.0f,
                  0.46f, 0.47f, 0.44f);
}

static void build_long_beach_parking_lot(void)
{
    /* Service parking and access drive shown on the 1981 hotel/boardwalk plan. */
    add_world_quad(-565.0f, 62.0f, -410.0f, 150.0f,
                   0.015f, 0.22f, 0.23f, 0.23f);
    add_world_quad(-580.0f, 50.0f, -395.0f, 62.0f,
                   0.018f, 0.27f, 0.28f, 0.28f);

    for (unsigned stall = 0; stall < 11u; stall++)
    {
        const float x = -555.0f + (float)stall * 13.0f;
        add_world_quad(x, 72.0f, x + 0.18f, 140.0f,
                       0.035f, 0.84f, 0.82f, 0.74f);
    }
    add_world_quad(-555.0f, 72.0f, -415.0f, 72.18f,
                   0.035f, 0.84f, 0.82f, 0.74f);
    add_world_quad(-555.0f, 139.8f, -415.0f, 140.0f,
                   0.035f, 0.84f, 0.82f, 0.74f);
}

static void build_long_beach_civic_complex(void)
{
    build_long_beach_hyatt_regency();
    build_long_beach_convention_center();
    build_long_beach_arena();
    build_long_beach_lagoon_and_boardwalk();
    build_long_beach_parking_lot();
}

static void build_long_beach_track_landmarks(void)
{
    /* Period bridges named in the 1983 circuit descriptions. */
    build_long_beach_bridge(300.0f, 9.0f, 7.0f, 0.72f, 0.66f, 0.48f);
    build_long_beach_bridge(1320.0f, 9.0f, 7.0f, 0.72f, 0.66f, 0.48f);
    build_long_beach_bridge(2550.0f, 9.0f, 7.0f, 0.72f, 0.66f, 0.48f);
    build_long_beach_bridge(3150.0f, 9.0f, 7.0f, 0.72f, 0.66f, 0.48f);

    /* The 1983 route passes through the Hyatt garage and Convention Center
       underpass before emerging onto Seaside Way. */
    build_long_beach_underpass(1480.0f, 58.0f, 11.5f, 8.0f, 0.48f);
    build_long_beach_underpass(1605.0f, 48.0f, 12.0f, 7.5f, 0.55f);
}

static void build_long_beach_street_markings(void)
{
    /* Fine lane lines make the downtown grid read as paved streets rather
       than a collection of unmarked dark rectangles. */
    for (unsigned road = 0; road < 4u; road++)
    {
        const float x = -1500.0f + (float)road * 500.0f;
        for (unsigned dash = 0; dash < 18u; dash++)
        {
            const float z0 = -330.0f + (float)dash * 78.0f;
            add_world_quad(x - 0.10f, z0, x + 0.10f, z0 + 18.0f,
                           0.006f, 0.78f, 0.75f, 0.66f);
        }
    }

    for (unsigned road = 0; road < 4u; road++)
    {
        const float z = -250.0f + (float)road * 400.0f;
        for (unsigned dash = 0; dash < 28u; dash++)
        {
            const float x0 = -1630.0f + (float)dash * 95.0f;
            add_world_quad(x0, z - 0.10f, x0 + 24.0f, z + 0.10f,
                           0.006f, 0.78f, 0.75f, 0.66f);
        }
    }

    /* Three prominent downtown intersections receive zebra crossings. */
    for (unsigned crossing = 0; crossing < 3u; crossing++)
    {
        const float x = -900.0f + (float)crossing * 900.0f;
        const float z = 0.0f;
        for (unsigned stripe = 0; stripe < 5u; stripe++)
        {
            const float x0 = x - 12.0f + (float)stripe * 5.0f;
            add_world_quad(x0, z - 8.0f, x0 + 1.8f, z + 8.0f,
                           0.009f, 0.82f, 0.81f, 0.74f);
        }
    }
}

static void build_long_beach_catch_fence_section(float start, float end,
                                                  float side)
{
    const float lateral = side *
        (track_get_road_width() * 0.5f + 10.0f);
    const unsigned segments = (unsigned)((end - start) / 36.0f);

    for (unsigned i = 0; i < segments; i++)
    {
        const float da = start + (end - start) *
            (float)i / (float)segments;
        const float db = start + (end - start) *
            (float)(i + 1u) / (float)segments;
        TrackPose pa, pb;
        if (!track_sample(da, 0.0f, &pa) ||
            !track_sample(db, 0.0f, &pb))
            continue;

        /* Low concrete wall beneath the temporary steel catch fence. */
        float wall_a[3], wall_b[3], wall_c[3], wall_d[3];
        point_on_ground_pose(&pa, lateral - 0.18f, 0.08f, 0.0f, wall_a);
        point_on_ground_pose(&pa, lateral + 0.18f, 0.08f, 0.0f, wall_b);
        point_on_ground_pose(&pb, lateral + 0.18f, 0.08f, 0.0f, wall_c);
        point_on_ground_pose(&pb, lateral - 0.18f, 0.08f, 0.0f, wall_d);
        add_quad(wall_a, wall_b, wall_c, wall_d,
                 0.54f, 0.55f, 0.54f);
        point_on_ground_pose(&pa, lateral - 0.18f, 0.82f, 0.0f, wall_a);
        point_on_ground_pose(&pa, lateral + 0.18f, 0.82f, 0.0f, wall_b);
        point_on_ground_pose(&pb, lateral + 0.18f, 0.82f, 0.0f, wall_c);
        point_on_ground_pose(&pb, lateral - 0.18f, 0.82f, 0.0f, wall_d);
        add_quad(wall_a, wall_b, wall_c, wall_d,
                 0.54f, 0.55f, 0.54f);

        /* Three continuous mesh rails and regularly spaced steel uprights. */
        for (unsigned rail = 0; rail < 2u; rail++)
        {
            const float y = 1.05f + (float)rail * 1.10f;
            float a[3], b[3], c[3], d[3];
            point_on_ground_pose(&pa, lateral, y, 0.0f, a);
            point_on_ground_pose(&pa, lateral, y + 0.055f, 0.0f, b);
            point_on_ground_pose(&pb, lateral, y + 0.055f, 0.0f, c);
            point_on_ground_pose(&pb, lateral, y, 0.0f, d);
            add_quad(a, b, c, d, 0.28f, 0.34f, 0.36f);
        }

        if ((i % 2u) == 0u)
            add_box(&pa, lateral, 0.0f, 0.075f, 0.075f, 3.0f,
                    0.31f, 0.36f, 0.38f);
    }
}

static void build_long_beach_catch_fencing(void)
{
    /* Temporary race fencing is concentrated around Shoreline Drive and
       the long Seaside Way straight, where spectators and run-off are close. */
    const float zones[2][2] =
    {
        { 80.0f, 420.0f },
        { 1740.0f, 2460.0f }
    };

    for (unsigned zone = 0; zone < 2u; zone++)
    {
        build_long_beach_catch_fence_section(
            zones[zone][0], zones[zone][1], -1.0f);
        build_long_beach_catch_fence_section(
            zones[zone][0], zones[zone][1], 1.0f);
    }
}

static void build_long_beach_cityscape(void)
{
    build_long_beach_asset_buildings();
    ENVIRONMENT_TEST_TRACE("city asset buildings");
    build_long_beach_civic_complex();
    ENVIRONMENT_TEST_TRACE("civic complex");
    build_long_beach_track_landmarks();
    ENVIRONMENT_TEST_TRACE("track landmarks");
    build_long_beach_street_markings();
    ENVIRONMENT_TEST_TRACE("street markings");
    build_long_beach_catch_fencing();
    ENVIRONMENT_TEST_TRACE("catch fencing");
}


/* Laguna Seca's natural bowl is represented by a low-resolution terrain
   surface whose height follows the sampled historic route. The near-road
   band stays aligned with the asphalt; terrain rises into the surrounding
   hills beyond the runoff. */
static bool terrain_cell_near_track(float x0, float z0,
                                           float x1, float z1)
{
    const float minimum_x = fminf(x0, x1);
    const float maximum_x = fmaxf(x0, x1);
    const float minimum_z = fminf(z0, z1);
    const float maximum_z = fmaxf(z0, z1);
    const float clearance_squared = 23.5f * 23.5f;

    if (!terrain_route_cache_ready)
    {
        const float track_length = track_get_length();
        if (track_length <= 0.0f)
            return false;

        size_t samples = (size_t)ceilf(track_length / 6.0f);
        if (samples > TERRAIN_ROUTE_CACHE_MAX)
            samples = TERRAIN_ROUTE_CACHE_MAX;
        for (size_t i = 0; i < samples; i++)
        {
            TrackPose pose;
            const float distance = track_length *
                (float)i / (float)samples;
            if (!track_sample(distance, 0.0f, &pose))
                continue;
            terrain_route_x[terrain_route_count] = pose.position[0];
            terrain_route_z[terrain_route_count] = pose.position[2];
            terrain_route_count++;
        }
        terrain_route_cache_ready = terrain_route_count > 0u;
    }

    for (size_t i = 0; i < terrain_route_count; i++)
    {
        const float closest_x = fmaxf(minimum_x,
            fminf(terrain_route_x[i], maximum_x));
        const float closest_z = fmaxf(minimum_z,
            fminf(terrain_route_z[i], maximum_z));
        const float dx = terrain_route_x[i] - closest_x;
        const float dz = terrain_route_z[i] - closest_z;
        if (dx * dx + dz * dz <= clearance_squared)
            return true;
    }
    return false;
}

/* Refine only terrain cells touching the circuit exclusion corridor.
   Coarse cells can otherwise remove an entire large parcel, leaving trees
   and scenery with no visible ground beneath them. At the final 9 m scale,
   the grass verge meets the terrain boundary without allowing a large
   triangle to bridge across the road. */
static void add_adaptive_laguna_terrain_cell(float x0, float z0,
                                             float x1, float z1,
                                             unsigned tint_seed)
{
    if (terrain_cell_near_track(x0, z0, x1, z1))
    {
        const float width = fmaxf(fabsf(x1 - x0), fabsf(z1 - z0));
        if (width <= 12.0f)
            return;

        const float mx = (x0 + x1) * 0.5f;
        const float mz = (z0 + z1) * 0.5f;
        add_adaptive_laguna_terrain_cell(x0, z0, mx, mz, tint_seed);
        add_adaptive_laguna_terrain_cell(mx, z0, x1, mz, tint_seed + 1u);
        add_adaptive_laguna_terrain_cell(mx, mz, x1, z1, tint_seed + 2u);
        add_adaptive_laguna_terrain_cell(x0, mz, mx, z1, tint_seed + 3u);
        return;
    }

    float a[3] = { x0, track_ground_height(x0, z0) - 0.08f, z0 };
    float b[3] = { x1, track_ground_height(x1, z0) - 0.08f, z0 };
    float c[3] = { x1, track_ground_height(x1, z1) - 0.08f, z1 };
    float d[3] = { x0, track_ground_height(x0, z1) - 0.08f, z1 };
    const float patch = (float)((tint_seed * 7u) % 7u);
    const float tint = 0.94f + patch * 0.012f;
    add_quad(a, b, c, d,
             0.56f * tint, 0.43f * tint, 0.25f * tint);
}

static void build_laguna_terrain(void)
{
    const unsigned columns = 37u;
    const unsigned rows = 35u;
    const float min_x = -650.0f;
    const float max_x = 650.0f;
    const float min_z = -570.0f;
    const float max_z = 570.0f;

    for (unsigned row = 0; row + 1u < rows; row++)
    {
        for (unsigned column = 0; column + 1u < columns; column++)
        {
            const float x0 = min_x + (max_x - min_x) *
                (float)column / (float)(columns - 1u);
            const float x1 = min_x + (max_x - min_x) *
                (float)(column + 1u) / (float)(columns - 1u);
            const float z0 = min_z + (max_z - min_z) *
                (float)row / (float)(rows - 1u);
            const float z1 = min_z + (max_z - min_z) *
                (float)(row + 1u) / (float)(rows - 1u);

            add_adaptive_laguna_terrain_cell(
                x0, z0, x1, z1, row * 37u + column);
        }
    }

    /* Layered ridgelines beyond the bowl give the course a strong horizon. */
    for (unsigned ridge = 0; ridge < 3u; ridge++)
    {
        const float z = -525.0f + (float)ridge * 525.0f;
        const float direction = ridge == 1u ? -1.0f : 1.0f;
        for (unsigned segment = 0; segment < 20u; segment++)
        {
            const float x0 = -620.0f + (float)segment * 62.0f;
            const float x1 = x0 + 62.0f;
            const float peak_x = (x0 + x1) * 0.5f;
            const float peak_z = z + direction *
                (28.0f + (float)((segment + ridge) % 4u) * 12.0f);
            float a[3] = { x0, track_ground_height(x0, z), z };
            float b[3] = { x1, track_ground_height(x1, z), z };
            float peak[3] = { peak_x,
                fmaxf(track_ground_height(peak_x, peak_z) + 5.0f, 8.0f),
                peak_z };
            add_triangle(a, peak, b,
                         0.48f + ridge * 0.025f,
                         0.39f + ridge * 0.018f,
                         0.24f + ridge * 0.014f);
        }
    }
}

static void add_laguna_oak_billboard(const TrackPose* pose,
                                       float height, float width)
{
    /* Crossed, irregular silhouettes keep distant oaks readable without
       spending near-tree geometry on the far bowl. */
    static const float outline_lateral[7] =
        { -0.42f, -0.58f, -0.38f, -0.12f, 0.25f, 0.54f, 0.39f };
    static const float outline_height[7] =
        { 0.18f, 0.42f, 0.66f, 1.00f, 0.80f, 0.49f, 0.20f };

    for (unsigned plane = 0; plane < 2u; plane++)
    {
        float base[4][3];
        float outline[7][3];
        float center[3];
        const float yaw = (float)plane * 1.57079632679f;
        const float side_x = cosf(yaw);
        const float side_z = sinf(yaw);

        point_on_ground_pose(pose, -width * 0.035f, 0.04f, 0.0f, base[0]);
        point_on_ground_pose(pose, width * 0.035f, 0.04f, 0.0f, base[1]);
        point_on_ground_pose(pose, width * 0.035f, height * 0.30f,
                             0.0f, base[2]);
        point_on_ground_pose(pose, -width * 0.035f, height * 0.30f,
                             0.0f, base[3]);
        add_quad(base[0], base[1], base[2], base[3],
                 0.25f, 0.18f, 0.11f);

        point_on_ground_pose(pose, 0.0f, height * 0.54f, 0.0f, center);
        for (unsigned i = 0; i < 7u; i++)
        {
            point_on_ground_pose(
                pose,
                side_x * outline_lateral[i] * width,
                height * outline_height[i],
                side_z * outline_lateral[i] * width,
                outline[i]);
        }

        const float shade = plane == 0u ? 1.0f : 0.86f;
        for (unsigned i = 0; i < 7u; i++)
        {
            const unsigned next = (i + 1u) % 7u;
            const float facet = (i & 1u) ? 0.94f : 1.0f;
            add_triangle(center, outline[i], outline[next],
                         0.22f * shade * facet,
                         0.30f * shade * facet,
                         0.15f * shade * facet);
        }
    }
}
static void add_laguna_oak_tree(const TrackPose* pose,
                                 float height, float width)
{
    float ground[3];
    point_on_ground_pose(pose, 0.0f, 0.03f, 0.0f, ground);
    register_shadow_caster(ground[0], ground[1] - 0.03f, ground[2],
                           height, width * 0.52f, 0.20f);

    add_box(pose, 0.0f, 0.0f, width * 0.075f, width * 0.075f,
            height * 0.40f, 0.30f, 0.20f, 0.11f);

    for (unsigned tier = 0; tier < 3u; tier++)
    {
        const float base_height = height * (0.34f + (float)tier * 0.17f);
        const float radius = width * (0.52f - (float)tier * 0.075f);
        float ring[8][3];
        float apex[3];
        point_on_ground_pose(pose, 0.0f,
                             base_height + height * 0.27f, 0.0f, apex);
        for (unsigned slice = 0; slice < 8u; slice++)
        {
            const float angle = (float)slice * 0.78539816339f;
            point_on_ground_pose(pose, cosf(angle) * radius,
                                 base_height, sinf(angle) * radius,
                                 ring[slice]);
        }

        const float shade = 0.92f + (float)tier * 0.045f;
        for (unsigned slice = 0; slice < 8u; slice++)
        {
            const unsigned next = (slice + 1u) & 7u;
            add_triangle(ring[slice], ring[next], apex,
                         0.20f * shade, 0.29f * shade,
                         0.13f * shade);
        }
    }
}

static void build_laguna_woodland(void)
{
    const unsigned count = (unsigned)(track_get_length() / 24.0f);
    const float road_half = track_get_road_width() * 0.5f;

    for (unsigned i = 0; i < count; i++)
    {
        const float distance = track_get_length() *
            (float)i / (float)count;
        TrackPose center;
        if (!track_sample(distance, 0.0f, &center))
            continue;

        for (int side_index = -1; side_index <= 1; side_index += 2)
        {
            const float side = (float)side_index;
            const float near_offset = road_half + 25.0f +
                                      (float)(i % 4u) * 3.0f;
            const float far_offset = road_half + 54.0f +
                                     (float)(i % 5u) * 4.0f;
            TrackPose near_tree, far_tree;
            if (track_sample(distance, side * near_offset, &near_tree))
            {
                if ((i % 5u) == 0u)
                    add_laguna_oak_tree(&near_tree,
                        9.0f + (float)(i % 4u), 8.0f);
                else
                    add_laguna_oak_billboard(&near_tree,
                        8.0f + (float)(i % 3u), 7.0f);
            }
            if (track_sample(distance, side * far_offset, &far_tree))
                add_laguna_oak_billboard(&far_tree,
                    11.0f + (float)(i % 4u), 10.0f);
        }
    }
}

static void build_laguna_scrub_and_rocks(void)
{
    const unsigned count = (unsigned)(track_get_length() / 19.0f);
    const float road_half = track_get_road_width() * 0.5f;

    for (unsigned i = 0; i < count; i++)
    {
        TrackPose pose;
        const float distance = track_get_length() *
            (float)i / (float)count;
        if (!track_sample(distance, 0.0f, &pose))
            continue;

        for (int side_index = -1; side_index <= 1; side_index += 2)
        {
            const float side = (float)side_index;
            TrackPose scrub;
            if (!track_sample(distance, side * (road_half + 14.0f),
                              &scrub))
                continue;
            const float size = 0.7f + (float)(i % 4u) * 0.24f;
            float a[3], b[3], c[3], d[3];
            point_on_ground_pose(&scrub, -size, 0.08f, -size, a);
            point_on_ground_pose(&scrub, size, 0.08f, -size, b);
            point_on_ground_pose(&scrub, size * 0.7f, size * 0.72f,
                                 size, c);
            point_on_ground_pose(&scrub, -size * 0.7f, size * 0.72f,
                                 size, d);
            add_quad(a, b, c, d,
                     0.42f, 0.35f, 0.22f);
        }
    }
}

static void add_silverpine_rock_outcrop(
    const TrackPose* pose, float half_lateral, float half_forward,
    float height, float shade)
{
    static const float ring_cosine[6] =
        { 1.0f, 0.5f, -0.5f, -1.0f, -0.5f, 0.5f };
    static const float ring_sine[6] =
        { 0.0f, 0.8660254f, 0.8660254f, 0.0f,
          -0.8660254f, -0.8660254f };
    static const float radius_variation[6] =
        { 1.00f, 0.86f, 1.10f, 0.91f, 1.08f, 0.89f };
    static const float height_variation[6] =
        { 0.91f, 1.05f, 0.86f, 1.10f, 0.94f, 1.02f };
    float base[6][3];
    float upper[6][3];
    float peak[3];

    for (unsigned slice = 0u; slice < 6u; slice++)
    {
        const float cosine = ring_cosine[slice];
        const float sine = ring_sine[slice];
        const float radius = radius_variation[slice];
        point_on_ground_pose(
            pose, cosine * half_lateral * radius, 0.05f,
            sine * half_forward * radius, base[slice]);
        point_on_ground_pose(
            pose, cosine * half_lateral * 0.58f * radius,
            height * 0.54f * height_variation[slice],
            sine * half_forward * 0.58f * radius, upper[slice]);
    }
    point_on_ground_pose(pose, 0.0f, height, 0.0f, peak);

    const float dark_red = 0.29f + shade;
    const float dark_green = 0.32f + shade;
    const float dark_blue = 0.36f + shade;
    const float light_red = 0.39f + shade;
    const float light_green = 0.42f + shade;
    const float light_blue = 0.45f + shade;

    for (unsigned slice = 0u; slice < 6u; slice++)
    {
        const unsigned next = (slice + 1u) % 6u;
        add_triangle(base[slice], base[next], upper[next],
                     dark_red, dark_green, dark_blue);
        add_triangle(base[slice], upper[next], upper[slice],
                     light_red * 0.88f, light_green * 0.88f,
                     light_blue * 0.88f);
        add_triangle(upper[slice], upper[next], peak,
                     light_red, light_green, light_blue);
    }

    if (height >= 3.0f)
    {
        register_shadow_caster(
            pose->position[0],
            track_ground_height(pose->position[0], pose->position[2]) + 0.05f,
            pose->position[2], height, fmaxf(half_lateral, half_forward),
            0.15f);
    }
}

static void build_silverpine_rock_faces(void)
{
    const unsigned count = (unsigned)(track_get_length() / 42.0f);
    const float road_half = track_get_road_width() * 0.5f;

    for (unsigned i = 0u; i < count; i++)
    {
        const float distance = track_get_length() *
            (float)i / (float)count;
        TrackPose pose;
        if (!track_sample(distance, 0.0f, &pose))
            continue;

        for (int side_index = -1; side_index <= 1; side_index += 2)
        {
            const float side = (float)side_index;
            TrackPose rock_pose;
            const float offset = road_half + 28.0f +
                (float)((i * 7u + (unsigned)(side_index + 1)) % 5u) * 3.0f;
            if (!track_sample(distance, side * offset, &rock_pose))
                continue;

            const float half_lateral = 1.9f + (float)(i % 3u) * 0.70f;
            const float half_forward = 2.5f + (float)((i + 1u) % 3u) * 0.75f;
            const float height = 3.0f + (float)((i * 3u) % 5u) * 1.10f;
            const float shade = (float)(i % 4u) * 0.022f;
            add_silverpine_rock_outcrop(
                &rock_pose, half_lateral, half_forward, height, shade);
        }
    }
}

static void build_silverpine_mountain_backdrop(void)
{
    static const float ridge_colors[4][3] =
    {
        { 0.23f, 0.30f, 0.34f },
        { 0.30f, 0.35f, 0.37f },
        { 0.22f, 0.29f, 0.27f },
        { 0.34f, 0.38f, 0.40f }
    };
    const unsigned segments = 14u;

    for (unsigned ridge = 0u; ridge < 4u; ridge++)
    {
        for (unsigned segment = 0u; segment < segments; segment++)
        {
            const float t0 = (float)segment / (float)segments;
            const float t1 = (float)(segment + 1u) / (float)segments;
            const float tm = (t0 + t1) * 0.5f;
            float a[3], b[3], peak[3];

            if (ridge < 2u)
            {
                const float x0 = -760.0f + 1520.0f * t0;
                const float x1 = -760.0f + 1520.0f * t1;
                const float xm = -760.0f + 1520.0f * tm;
                const float base_z = ridge == 0u ? 610.0f : -610.0f;
                const float peak_z = base_z +
                    (ridge == 0u ? 1.0f : -1.0f) *
                    (70.0f + (float)((segment + ridge) % 3u) * 18.0f);
                terrain_point(x0, base_z, 0.0f, a);
                terrain_point(x1, base_z, 0.0f, b);
                terrain_point(xm, peak_z,
                              42.0f + (float)((segment * 3u) % 5u) * 8.0f,
                              peak);
            }
            else
            {
                const float z0 = -560.0f + 1120.0f * t0;
                const float z1 = -560.0f + 1120.0f * t1;
                const float zm = -560.0f + 1120.0f * tm;
                const float base_x = ridge == 2u ? -690.0f : 690.0f;
                const float peak_x = base_x +
                    (ridge == 2u ? -1.0f : 1.0f) *
                    (70.0f + (float)((segment + ridge) % 3u) * 18.0f);
                terrain_point(base_x, z0, 0.0f, a);
                terrain_point(base_x, z1, 0.0f, b);
                terrain_point(peak_x, zm,
                              38.0f + (float)((segment * 5u) % 5u) * 8.0f,
                              peak);
            }

            add_triangle(a, peak, b,
                         ridge_colors[ridge][0],
                         ridge_colors[ridge][1],
                         ridge_colors[ridge][2]);
        }
    }
}

static void build_laguna_guardrail_section(float start, float end, float side)
{
    const float lateral = side *
        (track_get_road_width() * 0.5f + 12.0f);
    const unsigned segments = (unsigned)((end - start) / 14.0f);

    for (unsigned i = 0; i < segments; i++)
    {
        TrackPose a_pose, b_pose;
        const float da = start + (end - start) *
            (float)i / (float)segments;
        const float db = start + (end - start) *
            (float)(i + 1u) / (float)segments;
        if (!track_sample(da, 0.0f, &a_pose) ||
            !track_sample(db, 0.0f, &b_pose))
            continue;

        float a[3], b[3], c[3], d[3];
        point_on_ground_pose(&a_pose, lateral, 0.58f, 0.0f, a);
        point_on_ground_pose(&a_pose, lateral, 0.83f, 0.0f, b);
        point_on_ground_pose(&b_pose, lateral, 0.83f, 0.0f, c);
        point_on_ground_pose(&b_pose, lateral, 0.58f, 0.0f, d);
        add_quad(a, b, c, d, 0.53f, 0.56f, 0.55f);

        if ((i % 3u) == 0u)
            add_box(&a_pose, lateral, 0.0f, 0.10f, 0.10f, 1.0f,
                    0.38f, 0.41f, 0.40f);
    }
}

static void build_laguna_guardrails(void)
{
    const float zones[][2] =
    {
        { 250.0f, 650.0f },
        { 850.0f, 1320.0f },
        { 1760.0f, 2240.0f },
        { 2500.0f, 2910.0f }
    };

    for (unsigned zone = 0; zone < sizeof(zones) / sizeof(zones[0]); zone++)
    {
        for (int side = -1; side <= 1; side += 2)
            build_laguna_guardrail_section(zones[zone][0],
                                           zones[zone][1], (float)side);
    }
}

static void build_laguna_spectators(void)
{
    static const float colors[4][3] =
    {
        { 0.80f, 0.22f, 0.13f },
        { 0.88f, 0.72f, 0.25f },
        { 0.20f, 0.36f, 0.55f },
        { 0.82f, 0.82f, 0.72f }
    };
    const float zones[][2] =
    {
        { 115.0f, -1.0f },
        { 760.0f, 1.0f },
        { 1510.0f, -1.0f },
        { 2320.0f, 1.0f }
    };

    for (unsigned zone = 0; zone < sizeof(zones) / sizeof(zones[0]); zone++)
    {
        TrackPose base;
        if (!track_sample(zones[zone][0], 0.0f, &base))
            continue;
        const float side = zones[zone][1];
        for (unsigned person = 0; person < 28u; person++)
        {
            const float along = ((float)person - 13.5f) * 1.75f;
            const float lateral = side *
                (track_get_road_width() * 0.5f + 34.0f +
                 (float)(person % 3u) * 2.2f);
            const float height = 0.85f + (float)(person % 4u) * 0.16f;
            const unsigned color = (person + zone) % 4u;
            add_box(&base, lateral, along, 0.15f, 0.20f, height,
                    colors[color][0], colors[color][1], colors[color][2]);
        }
    }
}

static void build_laguna_event_signage(void)
{
    for (unsigned i = 0; i < 10u; i++)
    {
        const float distance = 90.0f + (float)i * 292.0f;
        TrackPose pose;
        if (!track_sample(distance, 0.0f, &pose))
            continue;
        const float side = (i & 1u) ? 1.0f : -1.0f;
        const float lateral = side *
            (track_get_road_width() * 0.5f + 17.0f);
        add_box(&pose, lateral - 4.4f, 0.0f, 0.16f, 0.16f, 3.2f,
                0.34f, 0.35f, 0.34f);
        add_box(&pose, lateral + 4.4f, 0.0f, 0.16f, 0.16f, 3.2f,
                0.34f, 0.35f, 0.34f);
        float a[3], b[3], c[3], d[3];
        point_on_ground_pose(&pose, lateral - 4.6f, 2.2f, 0.0f, a);
        point_on_ground_pose(&pose, lateral + 4.6f, 2.2f, 0.0f, b);
        point_on_ground_pose(&pose, lateral + 4.6f, 3.2f, 0.0f, c);
        point_on_ground_pose(&pose, lateral - 4.6f, 3.2f, 0.0f, d);
        add_quad(a, b, c, d,
                 (i % 3u) == 0u ? 0.72f : 0.82f,
                 (i % 2u) == 0u ? 0.18f : 0.62f,
                 (i % 3u) == 1u ? 0.16f : 0.12f);
    }
}

static void add_adaptive_desert_terrain_cell(float x0, float z0,
                                              float x1, float z1,
                                              unsigned tint_seed)
{
    if (terrain_cell_near_track(x0, z0, x1, z1))
    {
        const float width = fmaxf(fabsf(x1 - x0), fabsf(z1 - z0));
        if (width <= 12.0f)
            return;
        const float mx = (x0 + x1) * 0.5f;
        const float mz = (z0 + z1) * 0.5f;
        add_adaptive_desert_terrain_cell(x0, z0, mx, mz, tint_seed);
        add_adaptive_desert_terrain_cell(mx, z0, x1, mz, tint_seed + 1u);
        add_adaptive_desert_terrain_cell(mx, mz, x1, z1, tint_seed + 2u);
        add_adaptive_desert_terrain_cell(x0, mz, mx, z1, tint_seed + 3u);
        return;
    }

    float a[3] = { x0, track_ground_height(x0, z0) - 0.10f, z0 };
    float b[3] = { x1, track_ground_height(x1, z0) - 0.10f, z0 };
    float c[3] = { x1, track_ground_height(x1, z1) - 0.10f, z1 };
    float d[3] = { x0, track_ground_height(x0, z1) - 0.10f, z1 };
    const float variation = (float)((tint_seed * 11u) % 9u) * 0.009f;
    const float sand = 0.94f + variation;
    add_quad(a, b, c, d, 0.66f * sand, 0.49f * sand, 0.30f * sand);
}

static void build_desert_terrain(void)
{
    const unsigned columns = 39u;
    const unsigned rows = 37u;
    const float min_x = -760.0f;
    const float max_x = 760.0f;
    const float min_z = -690.0f;
    const float max_z = 690.0f;

    for (unsigned row = 0u; row + 1u < rows; row++)
    {
        for (unsigned column = 0u; column + 1u < columns; column++)
        {
            const float x0 = min_x + (max_x - min_x) *
                (float)column / (float)(columns - 1u);
            const float x1 = min_x + (max_x - min_x) *
                (float)(column + 1u) / (float)(columns - 1u);
            const float z0 = min_z + (max_z - min_z) *
                (float)row / (float)(rows - 1u);
            const float z1 = min_z + (max_z - min_z) *
                (float)(row + 1u) / (float)(rows - 1u);
            add_adaptive_desert_terrain_cell(
                x0, z0, x1, z1, row * 39u + column);
        }
    }

    /* Distant layered mesas frame the circuit without intersecting the road. */
    for (unsigned ridge = 0u; ridge < 2u; ridge++)
    {
        const float z = ridge == 0u ? -660.0f : 660.0f;
        for (unsigned segment = 0u; segment < 20u; segment++)
        {
            const float x0 = -730.0f + (float)segment * 73.0f;
            const float x1 = x0 + 73.0f;
            const float peak_x = (x0 + x1) * 0.5f;
            const float peak_z = z + (ridge == 0u ? -1.0f : 1.0f) *
                (26.0f + (float)((segment + ridge) % 5u) * 10.0f);
            float a[3] = { x0, track_ground_height(x0, z), z };
            float b[3] = { x1, track_ground_height(x1, z), z };
            float c[3] = { peak_x, track_ground_height(peak_x, peak_z) + 32.0f,
                           peak_z };
            add_triangle(a, b, c, 0.56f, 0.37f, 0.23f);
        }
    }
}

static void build_desert_rock_formations(void)
{
    const float road_half = track_get_road_width() * 0.5f;
    const unsigned count = 22u;
    for (unsigned i = 0u; i < count; i++)
    {
        TrackPose pose;
        const float distance = track_get_length() *
            ((float)i + 0.35f) / (float)count;
        if (!track_sample(distance, 0.0f, &pose))
            continue;

        for (int side_index = -1; side_index <= 1; side_index += 2)
        {
            const float side = (float)side_index;
            const float lateral = side *
                (road_half + 62.0f + (float)(i % 4u) * 13.0f);
            const float half_width = 5.0f + (float)(i % 3u) * 2.2f;
            const float half_length = 7.0f + (float)((i + 1u) % 4u) * 2.5f;
            const float height = 8.0f + (float)((i + 2u) % 5u) * 4.0f;
            const unsigned palette = (i + (unsigned)(side_index + 1)) % 3u;
            const float red[3] = { 0.47f, 0.55f, 0.39f };
            const float green[3] = { 0.30f, 0.35f, 0.25f };
            const float blue[3] = { 0.19f, 0.22f, 0.17f };
            add_box(&pose, lateral, 0.0f, half_width, half_length,
                    height, red[palette], green[palette], blue[palette]);
            if ((i % 3u) == 0u)
                add_box(&pose, lateral + side * half_width * 1.2f,
                        half_length * 0.25f, half_width * 0.45f,
                        half_length * 0.55f, height * 0.48f,
                        red[palette] * 1.08f, green[palette] * 1.08f,
                        blue[palette] * 1.08f);
        }
    }
}

static void build_desert_scrub(void)
{
    const float road_half = track_get_road_width() * 0.5f;
    const unsigned count = (unsigned)(track_get_length() / 31.0f);
    for (unsigned i = 0u; i < count; i++)
    {
        TrackPose pose;
        const float distance = track_get_length() *
            (float)i / (float)count;
        if (!track_sample(distance, 0.0f, &pose))
            continue;
        for (int side_index = -1; side_index <= 1; side_index += 2)
        {
            const float side = (float)side_index;
            TrackPose scrub;
            if (!track_sample(distance,
                              side * (road_half + 13.0f + (float)(i % 4u) * 2.0f),
                              &scrub))
                continue;
            const float size = 0.35f + (float)(i % 3u) * 0.12f;
            add_box(&scrub, 0.0f, 0.0f, size, size * 1.3f,
                    0.42f, 0.31f, 0.39f, 0.19f);
            if ((i % 4u) == 0u)
                add_box(&scrub, side * 0.35f, 0.0f,
                        0.12f, 0.14f, 1.45f,
                        0.20f, 0.34f, 0.16f);
        }
    }
}

bool environment_init(void)
{
    environment_ready = false;
    environment_vertex_count = 0;
    environment_ground_vertex_count = 0;
    environment_vertex_overflow = false;
    environment_shadow_caster_count = 0u;

    const bool long_beach =
        strcmp(track_get_id(), "long_beach_1983") == 0;

    if (track_get_length() < 3000.0f)
        return false;

    const bool laguna_seca =
        strcmp(track_get_id(), "laguna_seca_1987") == 0;
    const bool mesa_run_desert =
        strcmp(track_get_id(), "mesa_run_desert") == 0;

    if (mesa_run_desert)
    {
        build_desert_terrain();
        build_gravel_runoff();
        environment_ground_vertex_count = environment_vertex_count;
        build_safety_barriers();
        build_desert_rock_formations();
        build_desert_scrub();
        build_pit_lane_and_paddock();
        build_start_finish();
        build_marshal_posts_and_signage();
    }
    else if (strcmp(track_get_id(), "silverpine_pass") == 0)
    {
        build_inland_terrain();
        build_grass_verges();
        build_gravel_runoff();
        environment_ground_vertex_count = environment_vertex_count;
        build_safety_barriers();
        build_silverpine_mountain_backdrop();
        build_woodland();
        build_silverpine_rock_faces();
        build_pit_lane_and_paddock();
        build_start_finish();
        build_marshal_posts_and_signage();
    }
    else if (laguna_seca)
    {
        build_laguna_terrain();
        build_grass_verges();
        build_gravel_runoff();
        environment_ground_vertex_count = environment_vertex_count;
        /* Laguna's own mapped guardrail zones replace the generic second
           barrier line used by the other permanent-circuit environments. */
        build_laguna_woodland();
        build_laguna_scrub_and_rocks();
        build_laguna_guardrails();
        build_pit_lane_and_paddock();
        build_start_finish();
        build_marshal_posts_and_signage();
        build_laguna_spectators();
        build_laguna_event_signage();
    }
    else if (long_beach)
    {
        build_long_beach_ground();
        ENVIRONMENT_TEST_TRACE("ground");
        environment_ground_vertex_count = environment_vertex_count;
        build_long_beach_waterfront();
        ENVIRONMENT_TEST_TRACE("waterfront");
        build_grass_verges();
        ENVIRONMENT_TEST_TRACE("grass verges");
        build_gravel_runoff();
        ENVIRONMENT_TEST_TRACE("gravel runoff");
        build_safety_barriers();
        ENVIRONMENT_TEST_TRACE("safety barriers");
        build_long_beach_cityscape();
        build_pit_lane_and_paddock();
        ENVIRONMENT_TEST_TRACE("pit and paddock");
        build_start_finish();
        ENVIRONMENT_TEST_TRACE("start finish");
        build_marshal_posts_and_signage();
        ENVIRONMENT_TEST_TRACE("marshal signage");
    }
    else
    {
        build_inland_terrain();
        build_grass_verges();
        build_gravel_runoff();
        environment_ground_vertex_count = environment_vertex_count;
        build_safety_barriers();
        build_woodland();
        build_pit_lane_and_paddock();
        build_start_finish();
        build_marshal_posts_and_signage();
    }

    TrackPose main_stand_pose;
    TrackPose corner_stand_pose;
    const float outside = -track_get_interior_side();
    if (track_sample(185.0f, 0.0f, &main_stand_pose))
        build_grandstand(&main_stand_pose,
                         outside * (track_get_road_width() * 0.5f + 38.0f));
    /* Long Beach already has a dense downtown landmark and catch-fence
       scene; one main stand preserves the spectator focal point without
       pushing its environment mesh beyond the fixed vertex allocation. */
    if (!long_beach &&
        track_sample(track_get_length() * 0.58f, 0.0f, &corner_stand_pose))
        build_grandstand(&corner_stand_pose,
                         outside * (track_get_road_width() * 0.5f + 36.0f));

    if (environment_vertex_count == 0u ||
        environment_vertex_count >= ENVIRONMENT_MAX_VERTICES ||
        environment_vertex_overflow)
        return false;

    environment_ready = true;
    return true;
}

void environment_exit(void)
{
    environment_ready = false;
    environment_vertex_count = 0u;
    environment_ground_vertex_count = 0u;
    terrain_route_count = 0u;
    terrain_route_cache_ready = false;
    environment_shadow_caster_count = 0u;
}

const EnvironmentVertex* environment_get_vertices(void)
{
    return environment_ready ? environment_vertices : NULL;
}

size_t environment_get_vertex_count(void)
{
    return environment_ready ? environment_vertex_count : 0u;
}

size_t environment_get_ground_vertex_count(void)
{
    return environment_ready ? environment_ground_vertex_count : 0u;
}

void environment_bake_ground_shadows(EnvironmentShadowSampler sampler)
{
    if (!environment_ready || sampler == NULL)
        return;

    for (size_t i = 0; i < environment_ground_vertex_count; i++)
    {
        const float shadow = fminf(fmaxf(
            sampler(environment_vertices[i].position), 0.0f), 0.35f);
        const float illumination = 1.0f - shadow;
        environment_vertices[i].color[0] *= illumination;
        environment_vertices[i].color[1] *= illumination;
        environment_vertices[i].color[2] *= illumination;
    }
}

const EnvironmentShadowCaster* environment_get_shadow_casters(
    size_t* out_count)
{
    if (out_count != NULL)
        *out_count = environment_ready ? environment_shadow_caster_count : 0u;
    return environment_ready ? environment_shadow_casters : NULL;
}

#ifdef ENVIRONMENT_TESTING
size_t environment_debug_vertex_count(void)
{
    return environment_vertex_count;
}

bool environment_debug_vertex_overflowed(void)
{
    return environment_vertex_overflow;
}
#endif
