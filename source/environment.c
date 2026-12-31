#include "environment.h"

#include <math.h>

#include "track.h"

#define ENVIRONMENT_MAX_VERTICES 32768
#define ENVIRONMENT_WATER_DIVISIONS 18

static EnvironmentVertex environment_vertices[ENVIRONMENT_MAX_VERTICES];
static size_t environment_vertex_count;
static bool environment_ready;

static void add_vertex(const float position[3],
                       float red, float green, float blue)
{
    if (environment_vertex_count >= ENVIRONMENT_MAX_VERTICES)
        return;

    EnvironmentVertex* vertex =
        &environment_vertices[environment_vertex_count++];
    vertex->position[0] = position[0];
    vertex->position[1] = position[1];
    vertex->position[2] = position[2];
    /* Static contact-occlusion bake: lower surfaces and ground contacts
       receive less ambient fill; elevated foliage keeps the warm key light. */
    const float ao_height = fminf(1.0f, fmaxf(0.0f,
        (position[1] + 0.15f) * 0.22f));
    const float ambient_occlusion = 0.82f + ao_height * 0.18f;
    vertex->color[0] = red * ambient_occlusion;
    vertex->color[1] = green * ambient_occlusion;
    vertex->color[2] = blue * ambient_occlusion;
    vertex->color[3] = 1.0f;
}

static void add_triangle(const float a[3], const float b[3],
                         const float c[3],
                         float red, float green, float blue)
{
    if (environment_vertex_count + 3 > ENVIRONMENT_MAX_VERTICES)
        return;

    /* One stylized sun direction, baked into faces at load time. */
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
    const float intensity = 0.62f + 0.38f * diffuse;
    red = fminf(1.0f, red * intensity * 1.035f);
    green = fminf(1.0f, green * intensity);
    blue = fminf(1.0f, blue * intensity * 0.94f);

    add_vertex(a, red, green, blue);
    add_vertex(b, red, green, blue);
    add_vertex(c, red, green, blue);
}

static void add_quad(const float a[3], const float b[3],
                     const float c[3], const float d[3],
                     float red, float green, float blue)
{
    add_triangle(a, b, c, red, green, blue);
    add_triangle(a, c, d, red, green, blue);
}

static void point_on_pose(const TrackPose* pose, float lateral,
                          float height, float forward,
                          float output[3])
{
    output[0] = pose->position[0] +
        pose->right[0] * lateral + pose->forward[0] * forward;
    output[1] = pose->position[1] + height;
    output[2] = pose->position[2] +
        pose->right[2] * lateral + pose->forward[2] * forward;
}

static bool get_inward_side(const TrackPose* pose, float* side)
{
    (void)pose;
    *side = track_get_interior_side();
    return fabsf(*side) > 0.5f;
}

static void build_sky_dome(void)
{
    /* A large inward-facing dome gives the scene a retro color-graded sky
       instead of a single flat clear color. It remains static around the loop. */
    const unsigned segments = 32;
    const unsigned rings = 8;
    const float radius = 120.0f;
    const float horizon_y = 4.0f;
    const float dome_height = 86.0f;
    static const float band_colors[8][3] =
    {
        { 0.62f, 0.78f, 0.86f },
        { 0.55f, 0.74f, 0.86f },
        { 0.46f, 0.68f, 0.85f },
        { 0.36f, 0.61f, 0.83f },
        { 0.28f, 0.53f, 0.79f },
        { 0.21f, 0.44f, 0.73f },
        { 0.16f, 0.36f, 0.67f },
        { 0.12f, 0.29f, 0.60f }
    };

    for (unsigned ring = 0; ring < rings; ring++)
    {
        const float phi_a = (float)ring * 1.57079632679f / (float)rings;
        const float phi_b = (float)(ring + 1u) *
                            1.57079632679f / (float)rings;
        const float red = band_colors[ring][0];
        const float green = band_colors[ring][1];
        const float blue = band_colors[ring][2];

        const float radius_a = radius * cosf(phi_a);
        const float radius_b = radius * cosf(phi_b);
        const float y_a = horizon_y + dome_height * sinf(phi_a);
        const float y_b = horizon_y + dome_height * sinf(phi_b);

        for (unsigned segment = 0; segment < segments; segment++)
        {
            const float angle_a = (float)segment * 6.28318530718f /
                                  (float)segments;
            const float angle_b = (float)(segment + 1u) *
                                  6.28318530718f / (float)segments;
            const float a[3] =
                { cosf(angle_a) * radius_a, y_a, sinf(angle_a) * radius_a };
            const float b[3] =
                { cosf(angle_b) * radius_a, y_a, sinf(angle_b) * radius_a };
            const float c[3] =
                { cosf(angle_b) * radius_b, y_b, sinf(angle_b) * radius_b };
            const float d[3] =
                { cosf(angle_a) * radius_b, y_b, sinf(angle_a) * radius_b };
            add_quad(a, b, c, d, red, green, blue);
        }
    }
}

static void build_ocean(void)
{
    /* Water follows the outside of the island instead of sitting underneath
       its terrain. The inner edge begins beyond the foam strip; the outer
       edge reaches the far coastal horizon. */
    const float track_length = track_get_length();
    const float road_half = track_get_road_width() * 0.5f;
    const unsigned segments = 112;
    const float inner_offset = road_half + 7.75f;
    const float outer_offset = 112.0f;

    for (unsigned i = 0; i < segments; i++)
    {
        const float distance_a = track_length * (float)i / (float)segments;
        const float distance_b = track_length * (float)(i + 1u) /
                                 (float)segments;
        TrackPose pose_a, pose_b;
        if (!track_sample(distance_a, 0.0f, &pose_a) ||
            !track_sample(distance_b, 0.0f, &pose_b))
            continue;

        const float outward = -track_get_interior_side();
        float a[3], b[3], c[3], d[3];
        point_on_pose(&pose_a, outward * inner_offset, -0.205f, 0.0f, a);
        point_on_pose(&pose_a, outward * outer_offset, -0.205f, 0.0f, b);
        point_on_pose(&pose_b, outward * outer_offset, -0.205f, 0.0f, c);
        point_on_pose(&pose_b, outward * inner_offset, -0.205f, 0.0f, d);

        const float wave_a = sinf(distance_a * 0.21f) * 0.025f;
        const float wave_b = cosf(distance_a * 0.13f) * 0.020f;
        const float wave_c = sinf(distance_b * 0.21f) * 0.025f;
        const float wave_d = cosf(distance_b * 0.13f) * 0.020f;
        a[1] += wave_a;
        b[1] += wave_b;
        c[1] += wave_c;
        d[1] += wave_d;

        const bool alternate = (i & 1u) != 0u;
        add_quad(a, b, c, d,
                 alternate ? 0.035f : 0.025f,
                 alternate ? 0.34f : 0.29f,
                 alternate ? 0.66f : 0.58f);

        /* Thin sunlight streaks sit just above the water plane. */
        if ((i % 5u) == 1u)
        {
            float glint_a[3], glint_b[3], glint_c[3], glint_d[3];
            point_on_pose(&pose_a, outward * (inner_offset + 2.0f),
                          -0.175f + wave_a, 0.0f, glint_a);
            point_on_pose(&pose_a, outward * (inner_offset + 5.0f),
                          -0.175f + wave_b, 0.0f, glint_b);
            point_on_pose(&pose_b, outward * (inner_offset + 5.0f),
                          -0.175f + wave_c, 0.0f, glint_c);
            point_on_pose(&pose_b, outward * (inner_offset + 2.0f),
                          -0.175f + wave_d, 0.0f, glint_d);
            add_quad(glint_a, glint_b, glint_c, glint_d,
                     0.18f, 0.52f, 0.68f);
        }
    }
}

static void build_sun(void)
{
    /* Warm coastal sun disc with a stepped orange halo. Static geometry keeps
       the warm key light visually grounded without a costly particle effect. */
    const float center[3] = { 0.0f, 18.0f, -78.0f };
    const unsigned segments = 16;
    const float radii[3] = { 3.4f, 4.4f, 5.8f };
    const float colors[3][3] =
    {
        { 1.00f, 0.83f, 0.54f },
        { 0.96f, 0.55f, 0.25f },
        { 0.74f, 0.31f, 0.20f }
    };
    for (unsigned ring = 0; ring < 3; ring++)
    {
        const float inner = ring == 0 ? 0.0f : radii[ring - 1u];
        const float outer = radii[ring];
        for (unsigned i = 0; i < segments; i++)
        {
            const float a0 = (float)i * 6.28318530718f / (float)segments;
            const float a1 = (float)(i + 1u) * 6.28318530718f /
                             (float)segments;
            const float a[3] = { center[0] + cosf(a0) * inner,
                                 center[1] + sinf(a0) * inner, center[2] };
            const float b[3] = { center[0] + cosf(a1) * inner,
                                 center[1] + sinf(a1) * inner, center[2] };
            const float c[3] = { center[0] + cosf(a1) * outer,
                                 center[1] + sinf(a1) * outer, center[2] };
            const float d[3] = { center[0] + cosf(a0) * outer,
                                 center[1] + sinf(a0) * outer, center[2] };
            add_quad(a, b, c, d, colors[ring][0],
                     colors[ring][1], colors[ring][2]);
        }
    }
}

static void build_distant_mountains(void)
{
    const unsigned segments = 28;
    const float inner_radius = 43.0f;
    const float outer_radius = 61.0f;

    for (unsigned i = 0; i < segments; i++)
    {
        const float angle_a = (float)i * 6.28318530718f / (float)segments;
        const float angle_b = (float)(i + 1u) * 6.28318530718f /
                              (float)segments;
        const float angle_mid = (angle_a + angle_b) * 0.5f;
        const float peak_radius = 49.0f + (float)(i % 4u) * 2.1f;
        const float peak_height = 3.4f + (float)((i * 7u) % 5u) * 0.82f;

        const float inner_a[3] =
        {
            cosf(angle_a) * inner_radius, -1.30f,
            sinf(angle_a) * inner_radius
        };
        const float inner_b[3] =
        {
            cosf(angle_b) * inner_radius, -1.30f,
            sinf(angle_b) * inner_radius
        };
        const float outer_a[3] =
        {
            cosf(angle_a) * outer_radius, -1.36f,
            sinf(angle_a) * outer_radius
        };
        const float outer_b[3] =
        {
            cosf(angle_b) * outer_radius, -1.36f,
            sinf(angle_b) * outer_radius
        };
        const float peak[3] =
        {
            cosf(angle_mid) * peak_radius, peak_height,
            sinf(angle_mid) * peak_radius
        };

        const bool sunlit = (i % 3u) == 0u;
        add_triangle(inner_a, peak, inner_b,
                     sunlit ? 0.32f : 0.24f,
                     sunlit ? 0.43f : 0.34f,
                     sunlit ? 0.48f : 0.40f);
        add_triangle(inner_a, outer_a, peak,
                     0.20f, 0.30f, 0.39f);
        add_triangle(inner_b, peak, outer_b,
                     0.37f, 0.45f, 0.51f);
        add_triangle(outer_a, outer_b, peak,
                     0.27f, 0.36f, 0.43f);
    }
}

static void build_island_interior(void)
{
    const float track_length = track_get_length();
    const float road_half = track_get_road_width() * 0.5f;
    const unsigned segments = 80;
    const float center[3] = { 0.0f, -1.24f, 0.0f };

    for (unsigned i = 0; i < segments; i++)
    {
        const float distance_a = track_length * (float)i /
                                 (float)segments;
        const float distance_b = track_length * (float)(i + 1) /
                                 (float)segments;
        TrackPose pose_a;
        TrackPose pose_b;
        float side = 1.0f;

        if (!track_sample(distance_a, 0.0f, &pose_a) ||
            !track_sample(distance_b, 0.0f, &pose_b) ||
            !get_inward_side(&pose_a, &side))
            continue;

        const float inset = road_half + 0.42f;
        const float edge_a[3] =
        {
            pose_a.position[0] + pose_a.right[0] * side * inset,
            pose_a.position[1] - 0.18f,
            pose_a.position[2] + pose_a.right[2] * side * inset
        };
        const float edge_b[3] =
        {
            pose_b.position[0] + pose_b.right[0] * side * inset,
            pose_b.position[1] - 0.18f,
            pose_b.position[2] + pose_b.right[2] * side * inset
        };

        const bool alternate = (i % 3u) == 0u;
        add_triangle(center, edge_a, edge_b,
                     alternate ? 0.24f : 0.20f,
                     alternate ? 0.49f : 0.43f,
                     alternate ? 0.25f : 0.21f);
    }
}

static void build_beaches(void)
{
    const float track_length = track_get_length();
    const float road_half = track_get_road_width() * 0.5f;
    const unsigned segments = 96;

    for (unsigned i = 0; i < segments; i++)
    {
        const float distance_a = track_length * (float)i /
                                 (float)segments;
        const float distance_b = track_length * (float)(i + 1) /
                                 (float)segments;
        TrackPose pose_a;
        TrackPose pose_b;
        float inward_side = 1.0f;

        if (!track_sample(distance_a, 0.0f, &pose_a) ||
            !track_sample(distance_b, 0.0f, &pose_b) ||
            !get_inward_side(&pose_a, &inward_side))
            continue;

        const float outer_side = -inward_side;
        const float inner_edge = road_half + 0.90f;
        const float beach_edge = road_half + 7.20f;
        const float foam_edge = road_half + 7.55f;
        float a[3], b[3], c[3], d[3];

        point_on_pose(&pose_a, outer_side * inner_edge, -0.17f, 0.0f, a);
        point_on_pose(&pose_a, outer_side * beach_edge, -0.17f, 0.0f, b);
        point_on_pose(&pose_b, outer_side * beach_edge, -0.17f, 0.0f, c);
        point_on_pose(&pose_b, outer_side * inner_edge, -0.17f, 0.0f, d);
        add_quad(a, b, c, d,
                 (i % 4u) == 0u ? 0.82f : 0.76f,
                 (i % 4u) == 0u ? 0.70f : 0.63f,
                 (i % 4u) == 0u ? 0.48f : 0.40f);

        point_on_pose(&pose_a, outer_side * beach_edge, -0.15f, 0.0f, a);
        point_on_pose(&pose_a, outer_side * foam_edge, -0.15f, 0.0f, b);
        point_on_pose(&pose_b, outer_side * foam_edge, -0.15f, 0.0f, c);
        point_on_pose(&pose_b, outer_side * beach_edge, -0.15f, 0.0f, d);
        add_quad(a, b, c, d, 0.55f, 0.78f, 0.78f);
    }
}

static void add_pine_tree(const TrackPose* pose, float height, float width)
{
    /* Rounded, overlapping evergreen crown clusters. Eight-sided horizontal
       rings avoid the old four-face pyramid silhouette. */
    const float trunk_radius = width * 0.075f;
    float trunk_base[8][3];
    float trunk_top[8][3];
    for (unsigned i = 0; i < 8; i++)
    {
        const float angle = (float)i * 0.78539816339f;
        const float dx = cosf(angle);
        const float dz = sinf(angle);
        point_on_pose(pose, dx * trunk_radius, -0.15f,
                      dz * trunk_radius, trunk_base[i]);
        point_on_pose(pose, dx * trunk_radius * 0.55f, height * 0.43f,
                      dz * trunk_radius * 0.55f, trunk_top[i]);
    }
    for (unsigned i = 0; i < 8; i++)
        add_quad(trunk_base[i], trunk_base[(i + 1u) & 7u],
                 trunk_top[(i + 1u) & 7u], trunk_top[i],
                 0.31f, 0.18f, 0.095f);

    for (unsigned cluster = 0; cluster < 3; cluster++)
    {
        const float center_height = height * (0.56f + cluster * 0.15f);
        const float radius = width * (0.46f - cluster * 0.075f);
        const float vertical_radius = height * (0.27f - cluster * 0.025f);
        float rings[5][8][3];
        for (unsigned ring = 0; ring < 5; ring++)
        {
            const float latitude = -1.15f + (float)ring * 0.575f;
            const float ring_radius = radius * cosf(latitude);
            const float y = center_height + vertical_radius * sinf(latitude);
            for (unsigned slice = 0; slice < 8; slice++)
            {
                const float angle = (float)slice * 0.78539816339f;
                point_on_pose(pose, cosf(angle) * ring_radius, y,
                              sinf(angle) * ring_radius, rings[ring][slice]);
            }
        }

        const float shade = 0.24f + cluster * 0.035f;
        for (unsigned ring = 0; ring < 4; ring++)
        {
            for (unsigned slice = 0; slice < 8; slice++)
            {
                const unsigned next = (slice + 1u) & 7u;
                const float tint = ((slice + ring) & 1u) ? 0.90f : 1.0f;
                add_quad(rings[ring][slice], rings[ring][next],
                         rings[ring + 1u][next], rings[ring + 1u][slice],
                         0.035f * tint, shade * tint,
                         0.12f * tint);
            }
        }
    }
}

static void add_tree_billboard(const TrackPose* pose,
                                float height, float width)
{
    /* Crossed camera-facing-style foliage cards for distant tree LOD. */
    const float half = width * 0.5f;
    float left[3], right[3], top[3], base[3];
    point_on_pose(pose, 0.0f, -0.15f, 0.0f, base);
    point_on_pose(pose, 0.0f, height, 0.0f, top);
    point_on_pose(pose, -half, height * 0.22f, 0.0f, left);
    point_on_pose(pose, half, height * 0.22f, 0.0f, right);
    add_quad(base, left, top, right, 0.025f, 0.18f, 0.095f);
    point_on_pose(pose, 0.0f, -0.15f, 0.0f, base);
    point_on_pose(pose, 0.0f, height, 0.0f, top);
    point_on_pose(pose, 0.0f, height * 0.22f, -half, left);
    point_on_pose(pose, 0.0f, height * 0.22f, half, right);
    add_quad(base, left, top, right, 0.035f, 0.23f, 0.12f);
    /* Small trunk silhouette. */
    point_on_pose(pose, -width * 0.055f, -0.15f, 0.0f, left);
    point_on_pose(pose, width * 0.055f, -0.15f, 0.0f, right);
    float trunk_top_left[3], trunk_top_right[3];
    point_on_pose(pose, -width * 0.035f, height * 0.42f, 0.0f,
                  trunk_top_left);
    point_on_pose(pose, width * 0.035f, height * 0.42f, 0.0f,
                  trunk_top_right);
    add_quad(left, right, trunk_top_right, trunk_top_left,
             0.30f, 0.17f, 0.085f);
}

static void add_crowd_group(const TrackPose* pose, float lateral)
{
    /* Small crossed silhouette sprites provide distant spectators without
       adding animated skeletal meshes or expensive transparent materials. */
    for (unsigned person = 0; person < 5; person++)
    {
        const float offset = ((float)person - 2.0f) * 0.42f;
        const float x = lateral + offset;
        float a[3], b[3], c[3], d[3];
        point_on_pose(pose, x - 0.11f, -0.12f, 0.0f, a);
        point_on_pose(pose, x + 0.11f, -0.12f, 0.0f, b);
        point_on_pose(pose, x + 0.10f, 0.64f, 0.0f, c);
        point_on_pose(pose, x - 0.10f, 0.64f, 0.0f, d);
        const float tint = 0.28f + (float)(person % 3u) * 0.10f;
        add_quad(a, b, c, d, tint, tint * 0.78f, tint * 0.62f);
        /* Head. */
        float head[3], head_left[3], head_right[3], head_top[3];
        point_on_pose(pose, x, 0.83f, 0.0f, head);
        point_on_pose(pose, x - 0.11f, 0.83f, 0.0f, head_left);
        point_on_pose(pose, x + 0.11f, 0.83f, 0.0f, head_right);
        point_on_pose(pose, x, 1.05f, 0.0f, head_top);
        add_triangle(head_left, head_right, head_top,
                     0.72f, 0.55f, 0.39f);
    }
}

static void add_palm_tree(const TrackPose* pose, float height, float width)
{
    /* Four-sided curved trunk base and a radial crown of fronds. */
    float base[4][3];
    float top[4][3];
    const float trunk_radius = width * 0.075f;
    for (unsigned i = 0; i < 4; i++)
    {
        const float angle = (float)i * 1.57079632679f;
        const float lateral = cosf(angle) * trunk_radius;
        const float forward = sinf(angle) * trunk_radius;
        point_on_pose(pose, lateral, -0.15f, forward, base[i]);
        point_on_pose(pose, lateral * 0.45f + width * 0.05f,
                      height * 0.78f, forward * 0.45f, top[i]);
    }
    for (unsigned i = 0; i < 4; i++)
        add_quad(base[i], base[(i + 1u) & 3u],
                 top[(i + 1u) & 3u], top[i],
                 0.47f, 0.30f, 0.15f);

    float crown[3];
    point_on_pose(pose, width * 0.05f, height * 0.78f, 0.0f, crown);
    for (unsigned frond = 0; frond < 8; frond++)
    {
        const float angle = (float)frond * 0.78539816339f;
        const float dx = cosf(angle);
        const float dz = sinf(angle);
        const float spread = width * (0.58f + (float)(frond & 1u) * 0.08f);
        const float tip_height = height * (0.62f +
            (float)(frond % 3u) * 0.025f);
        float tip[3], leaf_left[3], leaf_right[3];
        point_on_pose(pose, width * 0.05f + dx * spread,
                      tip_height, dz * spread, tip);
        point_on_pose(pose, width * 0.05f - dz * width * 0.13f,
                      height * 0.80f, dx * width * 0.13f, leaf_left);
        point_on_pose(pose, width * 0.05f + dz * width * 0.13f,
                      height * 0.80f, -dx * width * 0.13f, leaf_right);
        const float shade = 0.42f + (float)(frond % 3u) * 0.035f;
        add_triangle(crown, leaf_left, tip,
                     0.055f, shade, 0.20f);
        add_triangle(crown, tip, leaf_right,
                     0.09f, shade + 0.08f, 0.23f);
    }
}

static void add_rock(const TrackPose* pose, float width, float height)
{
    /* Weathered, rounded shoreline boulder built as an eight-sided ellipsoid
       with a flattened contact patch, not a four-sided pyramid. */
    float rings[5][8][3];
    for (unsigned ring = 0; ring < 5; ring++)
    {
        const float latitude = -1.25f + (float)ring * 0.625f;
        const float radius = width * cosf(latitude);
        const float y = -0.15f + height * 0.5f +
                        height * 0.5f * sinf(latitude);
        for (unsigned slice = 0; slice < 8; slice++)
        {
            const float angle = (float)slice * 0.78539816339f;
            const float irregular = 1.0f + 0.07f * sinf(angle * 3.0f + ring);
            point_on_pose(pose, cosf(angle) * radius * irregular, y,
                          sinf(angle) * radius * irregular, rings[ring][slice]);
        }
    }
    for (unsigned ring = 0; ring < 4; ring++)
    {
        for (unsigned slice = 0; slice < 8; slice++)
        {
            const unsigned next = (slice + 1u) & 7u;
            const float shade = 0.90f + 0.10f * ((slice + ring) & 1u);
            add_quad(rings[ring][slice], rings[ring][next],
                     rings[ring + 1u][next], rings[ring + 1u][slice],
                     0.40f * shade, 0.41f * shade, 0.39f * shade);
        }
    }
}

static void add_lighthouse(const TrackPose* pose)
{
    const float half = 0.72f;
    const float base_y = -0.15f;
    const float top_y = pose->position[1] + 4.35f;
    float corners[4][3];
    const float lateral[4] = { -half, half, half, -half };
    const float forward[4] = { -half, -half, half, half };

    for (unsigned i = 0; i < 4; i++)
        point_on_pose(pose, lateral[i], base_y, forward[i], corners[i]);

    for (unsigned side = 0; side < 4; side++)
    {
        const unsigned next = (side + 1u) & 3u;
        float top_a[3] = { corners[side][0], top_y, corners[side][2] };
        float top_b[3] = { corners[next][0], top_y, corners[next][2] };
        const bool red_band = (side & 1u) != 0u;
        add_quad(corners[side], corners[next], top_b, top_a,
                 red_band ? 0.78f : 0.88f,
                 red_band ? 0.19f : 0.84f,
                 red_band ? 0.16f : 0.73f);

        float band_a[3] = { corners[side][0], pose->position[1] + 3.55f, corners[side][2] };
        float band_b[3] = { corners[next][0], pose->position[1] + 3.55f, corners[next][2] };
        float band_top_a[3] = { corners[side][0], pose->position[1] + 3.82f, corners[side][2] };
        float band_top_b[3] = { corners[next][0], pose->position[1] + 3.82f, corners[next][2] };
        add_quad(band_a, band_b, band_top_b, band_top_a,
                 0.92f, 0.24f, 0.17f);

        /* Dark glazed lantern windows make the lighthouse read at distance. */
        float glass_a[3] = { corners[side][0], pose->position[1] + 3.91f,
                             corners[side][2] };
        float glass_b[3] = { corners[next][0], pose->position[1] + 3.91f,
                             corners[next][2] };
        float glass_top_a[3] = { corners[side][0], pose->position[1] + 4.24f,
                                 corners[side][2] };
        float glass_top_b[3] = { corners[next][0], pose->position[1] + 4.24f,
                                 corners[next][2] };
        add_quad(glass_a, glass_b, glass_top_b, glass_top_a,
                 0.055f, 0.13f, 0.18f);
        float lamp_a[3] = { corners[side][0], pose->position[1] + 4.08f,
                            corners[side][2] };
        float lamp_b[3] = { corners[next][0], pose->position[1] + 4.08f,
                            corners[next][2] };
        add_quad(lamp_a, lamp_b, glass_top_b, glass_top_a,
                 0.88f, 0.69f, 0.35f);
    }

    float roof_peak[3];
    point_on_pose(pose, 0.0f, 5.05f, 0.0f, roof_peak);
    float roof_ring[4][3];
    for (unsigned i = 0; i < 4; i++)
        point_on_pose(pose, lateral[i] * 1.18f, 4.38f,
                      forward[i] * 1.18f, roof_ring[i]);

    for (unsigned i = 0; i < 4; i++)
        add_triangle(roof_ring[i], roof_ring[(i + 1u) & 3u],
                     roof_peak, 0.77f, 0.16f, 0.12f);
}

static void add_coastal_hut(const TrackPose* pose)
{
    const float half_width = 0.95f;
    const float half_depth = 0.70f;
    float corners[4][3];
    const float lateral[4] =
        { -half_width, half_width, half_width, -half_width };
    const float forward[4] =
        { -half_depth, -half_depth, half_depth, half_depth };

    for (unsigned i = 0; i < 4; i++)
        point_on_pose(pose, lateral[i], -0.15f, forward[i], corners[i]);

    float upper[4][3];
    for (unsigned i = 0; i < 4; i++)
    {
        upper[i][0] = corners[i][0];
        upper[i][1] = pose->position[1] + 1.05f;
        upper[i][2] = corners[i][2];
    }

    add_quad(corners[0], corners[1], upper[1], upper[0],
             0.88f, 0.76f, 0.57f);
    add_quad(corners[1], corners[2], upper[2], upper[1],
             0.82f, 0.66f, 0.48f);
    add_quad(corners[2], corners[3], upper[3], upper[2],
             0.91f, 0.79f, 0.60f);
    add_quad(corners[3], corners[0], upper[0], upper[3],
             0.77f, 0.61f, 0.45f);

    float roof_peak_a[3], roof_peak_b[3];
    point_on_pose(pose, 0.0f, 2.0f, -half_depth, roof_peak_a);
    point_on_pose(pose, 0.0f, 2.0f, half_depth, roof_peak_b);
    add_triangle(upper[0], upper[1], roof_peak_a,
                 0.58f, 0.20f, 0.15f);
    add_triangle(upper[2], upper[3], roof_peak_b,
                 0.62f, 0.22f, 0.16f);
    add_quad(upper[1], upper[2], roof_peak_b, roof_peak_a,
             0.70f, 0.25f, 0.17f);
    add_quad(upper[3], upper[0], roof_peak_a, roof_peak_b,
             0.52f, 0.17f, 0.14f);

    /* A visible front door and paired windows break up the hut facade. */
    float door_a[3], door_b[3], door_c[3], door_d[3];
    point_on_pose(pose, -0.24f, -0.12f, half_depth + 0.018f, door_a);
    point_on_pose(pose,  0.24f, -0.12f, half_depth + 0.018f, door_b);
    point_on_pose(pose,  0.24f,  0.92f, half_depth + 0.018f, door_c);
    point_on_pose(pose, -0.24f,  0.92f, half_depth + 0.018f, door_d);
    add_quad(door_a, door_b, door_c, door_d,
             0.25f, 0.16f, 0.10f);

    float window_a[3], window_b[3], window_c[3], window_d[3];
    point_on_pose(pose, -0.78f, 0.28f, half_depth + 0.022f, window_a);
    point_on_pose(pose, -0.38f, 0.28f, half_depth + 0.022f, window_b);
    point_on_pose(pose, -0.38f, 0.78f, half_depth + 0.022f, window_c);
    point_on_pose(pose, -0.78f, 0.78f, half_depth + 0.022f, window_d);
    add_quad(window_a, window_b, window_c, window_d,
             0.08f, 0.20f, 0.25f);
    point_on_pose(pose, 0.38f, 0.28f, half_depth + 0.022f, window_a);
    point_on_pose(pose, 0.78f, 0.28f, half_depth + 0.022f, window_b);
    point_on_pose(pose, 0.78f, 0.78f, half_depth + 0.022f, window_c);
    point_on_pose(pose, 0.38f, 0.78f, half_depth + 0.022f, window_d);
    add_quad(window_a, window_b, window_c, window_d,
             0.08f, 0.20f, 0.25f);
}


static void add_barrier_post(const TrackPose* pose, float lateral)
{
    const float half = 0.075f;
    float base[4][3];
    float top[4][3];
    const float offsets[4] = { -half, half, half, -half };
    const float forwards[4] = { -half, -half, half, half };

    for (unsigned i = 0; i < 4; i++)
    {
        point_on_pose(pose, lateral + offsets[i], 0.05f,
                      forwards[i], base[i]);
        point_on_pose(pose, lateral + offsets[i], 0.86f,
                      forwards[i], top[i]);
    }

    for (unsigned i = 0; i < 4; i++)
    {
        const unsigned next = (i + 1u) & 3u;
        add_quad(base[i], base[next], top[next], top[i],
                 (i & 1u) ? 0.64f : 0.73f,
                 (i & 1u) ? 0.68f : 0.76f,
                 (i & 1u) ? 0.70f : 0.78f);
    }

    float cap_a[3], cap_b[3], cap_c[3], cap_d[3];
    point_on_pose(pose, lateral - half, 0.86f, -half, cap_a);
    point_on_pose(pose, lateral + half, 0.86f, -half, cap_b);
    point_on_pose(pose, lateral + half, 0.86f, half, cap_c);
    point_on_pose(pose, lateral - half, 0.86f, half, cap_d);
    add_quad(cap_a, cap_b, cap_c, cap_d, 0.88f, 0.58f, 0.16f);
}

static void build_safety_barriers(void)
{
    const float track_length = track_get_length();
    const float barrier_offset = track_get_road_width() * 0.5f + 1.18f;

    /* Two selected outer sections add scale and a clear racing boundary
       without enclosing the whole circuit or hiding the coastal scenery. */
    const float runs[2][2] = { { 0.055f, 0.285f }, { 0.57f, 0.735f } };
    const unsigned run_segments[2] = { 22u, 16u };

    for (unsigned run = 0; run < 2; run++)
    {
        const unsigned segments = run_segments[run];
        const float start = runs[run][0] * track_length;
        const float finish = runs[run][1] * track_length;

        for (unsigned i = 0; i < segments; i++)
        {
            const float distance_a = start +
                (finish - start) * (float)i / (float)segments;
            const float distance_b = start +
                (finish - start) * (float)(i + 1u) / (float)segments;
            TrackPose pose_a;
            TrackPose pose_b;
            if (!track_sample(distance_a, 0.0f, &pose_a) ||
                !track_sample(distance_b, 0.0f, &pose_b))
                continue;

            const float outer_side = -track_get_interior_side();
            const float lateral_a = outer_side * barrier_offset;
            const float lateral_b = outer_side * barrier_offset;
            float a0[3], a1[3], b0[3], b1[3];

            /* Upper galvanized rail. */
            point_on_pose(&pose_a, lateral_a, 0.55f, 0.0f, a0);
            point_on_pose(&pose_a, lateral_a, 0.74f, 0.0f, a1);
            point_on_pose(&pose_b, lateral_b, 0.74f, 0.0f, b1);
            point_on_pose(&pose_b, lateral_b, 0.55f, 0.0f, b0);
            add_quad(a0, a1, b1, b0, 0.62f, 0.67f, 0.70f);

            /* Lower rail catches light below the top beam. */
            point_on_pose(&pose_a, lateral_a, 0.31f, 0.0f, a0);
            point_on_pose(&pose_a, lateral_a, 0.44f, 0.0f, a1);
            point_on_pose(&pose_b, lateral_b, 0.44f, 0.0f, b1);
            point_on_pose(&pose_b, lateral_b, 0.31f, 0.0f, b0);
            add_quad(a0, a1, b1, b0, 0.43f, 0.48f, 0.52f);

            if ((i % 3u) == 0u)
                add_barrier_post(&pose_a, lateral_a);
        }

        TrackPose final_pose;
        if (track_sample(finish, 0.0f, &final_pose))
            add_barrier_post(&final_pose,
                -track_get_interior_side() * barrier_offset);
    }
}

static void build_landmarks_and_vegetation(void)
{
    const float track_length = track_get_length();
    const float road_half = track_get_road_width() * 0.5f;

    for (unsigned i = 0; i < 24; i++)
    {
        const float distance = track_length * (float)i / 24.0f;
        TrackPose pose;
        float inward_side = 1.0f;

        if (!track_sample(distance, 0.0f, &pose) ||
            !get_inward_side(&pose, &inward_side))
            continue;

        TrackPose outer_pose;
        TrackPose inner_pose;
        const float side_offset = road_half + 5.1f + (float)(i % 3u);
        if (track_sample(distance, -inward_side * side_offset, &outer_pose))
        {
            if ((i % 3u) == 0u)
                add_palm_tree(&outer_pose, 3.0f + (float)(i % 2u) * 0.35f, 1.35f);
            else
                add_pine_tree(&outer_pose, 2.8f + (float)(i % 3u) * 0.22f, 1.35f);
        }

        if ((i % 2u) == 0u &&
            track_sample(distance + track_length / 48.0f,
                         inward_side * (road_half + 6.4f), &inner_pose))
        {
            if ((i % 4u) == 0u)
                add_tree_billboard(&inner_pose, 2.7f, 1.25f);
            else
                add_pine_tree(&inner_pose, 2.6f, 1.20f);
        }

        if ((i % 6u) == 2u)
            add_crowd_group(&pose,
                -inward_side * (road_half + 2.0f));

        if ((i % 2u) == 1u &&
            track_sample(distance + track_length / 72.0f,
                         -inward_side * (road_half + 3.0f), &outer_pose))
            add_rock(&outer_pose, 0.65f, 0.95f);
    }

    TrackPose landmark_pose;
    TrackPose hut_pose;
    TrackPose hut_pose_two;
    TrackPose center_pose;
    float inward_side = 1.0f;

    if (track_sample(track_length * 0.28f, 0.0f, &center_pose) &&
        get_inward_side(&center_pose, &inward_side) &&
        track_sample(track_length * 0.28f,
                     inward_side * (road_half + 12.0f), &landmark_pose))
        add_lighthouse(&landmark_pose);

    if (track_sample(track_length * 0.66f, 0.0f, &center_pose) &&
        get_inward_side(&center_pose, &inward_side) &&
        track_sample(track_length * 0.66f,
                     -inward_side * (road_half + 6.5f), &hut_pose))
        add_coastal_hut(&hut_pose);

    if (track_sample(track_length * 0.82f, 0.0f, &center_pose) &&
        get_inward_side(&center_pose, &inward_side) &&
        track_sample(track_length * 0.82f,
                     -inward_side * (road_half + 7.0f), &hut_pose_two))
        add_coastal_hut(&hut_pose_two);
}

bool environment_init(void)
{
    environment_ready = false;
    environment_vertex_count = 0;

    if (track_get_length() <= 0.0f)
        return false;

    build_sky_dome();
    build_sun();
    build_ocean();
    build_distant_mountains();
    build_island_interior();
    build_beaches();
    build_safety_barriers();
    build_landmarks_and_vegetation();

    if (environment_vertex_count == 0 ||
        environment_vertex_count >= ENVIRONMENT_MAX_VERTICES)
        return false;

    environment_ready = true;
    return true;
}

void environment_exit(void)
{
    environment_ready = false;
    environment_vertex_count = 0;
}

const EnvironmentVertex* environment_get_vertices(void)
{
    return environment_ready ? environment_vertices : NULL;
}

size_t environment_get_vertex_count(void)
{
    return environment_ready ? environment_vertex_count : 0;
}
