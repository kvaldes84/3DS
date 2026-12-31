#include <3ds.h>
#include <citro3d.h>
#include <math.h>
#include <string.h>

#include "render.h"
#include "camera.h"
#include "track.h"
#include "vehicle.h"
#include "environment.h"
#include "vshader_shbin.h"

#define CLEAR_COLOR 0x68B0D8FF
#define MAX_SCENE_VERTICES 49152
#define MAX_EFFECT_VERTICES 128

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

typedef struct
{
    float position[3];
    float color[4];
    float texcoord[2];
} RenderVertex;

static RenderVertex scene_vertices[MAX_SCENE_VERTICES];
static size_t scene_vertex_count = 0;
static size_t player_car_vertex_start = 0;
static size_t player_car_vertex_count = 0;
static size_t player_car_paint_vertex_start = 0;
static size_t player_car_paint_vertex_count = 0;
static size_t player_car_glass_vertex_start = 0;
static size_t player_car_glass_vertex_count = 0;
static size_t player_shadow_vertex_start = 0;
static size_t player_shadow_vertex_count = 0;
static bool use_matcap_uv = false;
static float current_face_normal[3] = { 0.0f, 1.0f, 0.0f };
static RenderVertex* track_vertex_buffer = NULL;
static size_t track_vertex_count = 0;
static C3D_Tex asphalt_texture;
static bool asphalt_texture_ready = false;
static C3D_Tex paint_texture;
static bool paint_texture_ready = false;

static DVLB_s* vertex_shader = NULL;
static shaderProgram_s shader_program;
static C3D_RenderTarget* target_left = NULL;
static C3D_RenderTarget* target_right = NULL;
static RenderVertex* vertex_buffer = NULL;
static RenderVertex* effect_buffer = NULL;
static size_t effect_vertex_count = 0;
static float effect_phase = 0.0f;
static C3D_AttrInfo render_attributes;
static C3D_BufInfo render_buffers;
static int view_projection_location = -1;
static bool citro3d_ready = false;
static bool shader_ready = false;

static void add_vertex(float x, float y, float z,
                       float red, float green, float blue)
{
    if (scene_vertex_count >= MAX_SCENE_VERTICES)
        return;

    RenderVertex* vertex = &scene_vertices[scene_vertex_count++];
    vertex->position[0] = x;
    vertex->position[1] = y;
    vertex->position[2] = z;
    vertex->color[0] = red;
    vertex->color[1] = green;
    vertex->color[2] = blue;
    vertex->color[3] = 1.0f;
    if (use_matcap_uv)
    {
        const float denominator = 2.0f * sqrtf(
            current_face_normal[0] * current_face_normal[0] +
            current_face_normal[1] * current_face_normal[1] +
            (current_face_normal[2] + 1.0f) *
            (current_face_normal[2] + 1.0f));
        const float inverse = denominator > 0.0001f ? 1.0f / denominator : 0.5f;
        vertex->texcoord[0] = current_face_normal[0] * inverse + 0.5f;
        vertex->texcoord[1] = current_face_normal[1] * inverse + 0.5f;
    }
    else
    {
        vertex->texcoord[0] = x * 0.75f + 0.5f;
        vertex->texcoord[1] = z * 0.35f;
    }
}

static void add_triangle(float ax, float ay, float az,
                         float bx, float by, float bz,
                         float cx, float cy, float cz,
                         float red, float green, float blue)
{
    if (scene_vertex_count + 3 > MAX_SCENE_VERTICES)
        return;

    /* Flat directional lighting gives the retro geometry readable form
       without requiring expensive per-pixel lighting on PICA200. */
    const float abx = bx - ax;
    const float aby = by - ay;
    const float abz = bz - az;
    const float acx = cx - ax;
    const float acy = cy - ay;
    const float acz = cz - az;
    const float nx = aby * acz - abz * acy;
    const float ny = abz * acx - abx * acz;
    const float nz = abx * acy - aby * acx;
    const float normal_length = sqrtf(nx * nx + ny * ny + nz * nz);
    const float light_length = 1.0f;
    float diffuse = 0.0f;
    if (normal_length > 0.0001f)
        diffuse = fabsf((nx * -0.36f + ny * 0.86f + nz * 0.36f) /
                        (normal_length * light_length));
    if (normal_length > 0.0001f)
    {
        current_face_normal[0] = nx / normal_length;
        current_face_normal[1] = ny / normal_length;
        current_face_normal[2] = nz / normal_length;
    }
    /* Warm key light, cool sky fill, and a restrained blue rim on
       grazing surfaces are baked once into the vertex colors. */
    const float intensity = 0.66f + 0.34f * diffuse;
    const float rim = powf(fmaxf(0.0f, 1.0f - fabsf(
        normal_length > 0.0001f ? ny / normal_length : 1.0f)), 3.0f);
    const float lit_red = fminf(1.0f, red * intensity * 1.055f);
    const float lit_green = fminf(1.0f, green * intensity * 1.015f);
    const float lit_blue = fminf(1.0f, blue * intensity * 1.025f +
                                 rim * 0.045f);

    add_vertex(ax, ay, az, lit_red, lit_green, lit_blue);
    add_vertex(bx, by, bz, lit_red, lit_green, lit_blue);
    add_vertex(cx, cy, cz, lit_red, lit_green, lit_blue);
}

static void add_quad(float ax, float ay, float az,
                     float bx, float by, float bz,
                     float cx, float cy, float cz,
                     float dx, float dy, float dz,
                     float red, float green, float blue)
{
    add_triangle(ax, ay, az, bx, by, bz, cx, cy, cz, red, green, blue);
    add_triangle(ax, ay, az, cx, cy, cz, dx, dy, dz, red, green, blue);
}


static void add_quad_points(const float a[3], const float b[3],
                              const float c[3], const float d[3],
                              float red, float green, float blue)
{
    add_quad(a[0], a[1], a[2],
             b[0], b[1], b[2],
             c[0], c[1], c[2],
             d[0], d[1], d[2],
             red, green, blue);
}

static void add_wheel(float center_x, float center_z,
                      float radius_y, float radius_z, float tire_width)
{
    const unsigned segments = 20;
    const float pi = 3.14159265359f;
    const float side = center_x < 0.0f ? -1.0f : 1.0f;
    const float outer_x = center_x + side * tire_width * 0.5f;
    const float inner_x = center_x - side * tire_width * 0.5f;
    const float center_y = radius_y;
    const float rim_radius_y = radius_y * 0.64f;
    const float rim_radius_z = radius_z * 0.64f;

    /* Rounded tire carcass with front/rear stagger matching the original
       205/50ZR15 and 225/50ZR16 fitment. */
    for (unsigned i = 0; i < segments; i++)
    {
        const float a0 = (float)i * 2.0f * pi / (float)segments;
        const float a1 = (float)(i + 1u) * 2.0f * pi / (float)segments;
        const float y0 = center_y + cosf(a0) * radius_y;
        const float y1 = center_y + cosf(a1) * radius_y;
        const float z0 = center_z + sinf(a0) * radius_z;
        const float z1 = center_z + sinf(a1) * radius_z;
        const float shade = (i & 1u) ? 0.035f : 0.052f;
        add_quad(inner_x, y0, z0, outer_x, y0, z0,
                 outer_x, y1, z1, inner_x, y1, z1,
                 shade, shade + 0.004f, shade + 0.008f);

        const float ry0 = center_y + cosf(a0) * rim_radius_y;
        const float ry1 = center_y + cosf(a1) * rim_radius_y;
        const float rz0 = center_z + sinf(a0) * rim_radius_z;
        const float rz1 = center_z + sinf(a1) * rim_radius_z;
        add_triangle(outer_x + side * 0.002f, center_y, center_z,
                     outer_x + side * 0.002f, ry0, rz0,
                     outer_x + side * 0.002f, ry1, rz1,
                     (i & 1u) ? 0.42f : 0.60f,
                     (i & 1u) ? 0.46f : 0.65f,
                     (i & 1u) ? 0.52f : 0.72f);
    }

    /* Five-spoke forged alloy face and central hub. */
    for (unsigned spoke = 0; spoke < 5; spoke++)
    {
        const float angle = (float)spoke * 1.25663706144f + 0.10f;
        const float angle_a = angle - 0.11f;
        const float angle_b = angle + 0.11f;
        const float outer_radius = radius_y * 0.54f;
        const float inner_radius = radius_y * 0.15f;
        const float y_a = center_y + cosf(angle_a) * outer_radius;
        const float z_a = center_z + sinf(angle_a) * outer_radius;
        const float y_b = center_y + cosf(angle_b) * outer_radius;
        const float z_b = center_z + sinf(angle_b) * outer_radius;
        const float y_c = center_y + cosf(angle) * inner_radius;
        const float z_c = center_z + sinf(angle) * inner_radius;
        add_triangle(outer_x + side * 0.008f, y_a, z_a,
                     outer_x + side * 0.008f, y_b, z_b,
                     outer_x + side * 0.008f, y_c, z_c,
                     0.67f, 0.72f, 0.79f);
    }
    add_triangle(outer_x + side * 0.010f, center_y, center_z,
                 outer_x + side * 0.010f, center_y + 0.055f, center_z,
                 outer_x + side * 0.010f, center_y, center_z + 0.055f,
                 0.78f, 0.82f, 0.88f);
}

typedef struct
{
    float z;
    float half_width;
    float shoulder_y;
    float shoulder_width;
    float deck_y;
    float deck_width;
} NsxProfile;

static float nsx_profile_value(float a, float b, float t)
{
    return a + (b - a) * t;
}

static float nsx_catmull(float p0, float p1, float p2, float p3, float t)
{
    const float t2 = t * t;
    const float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
        (-p0 + p2) * t +
        (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
        (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

static void nsx_add_wheel_arch(float side, float center_z, float tire_radius)
{
    const float center_y = tire_radius;
    const float outer_radius = tire_radius + 0.040f;
    const float inner_radius = tire_radius + 0.014f;
    const float x_outer = side * 0.910f;
    const float x_inner = side * 0.884f;

    /* The lip follows the upper half of the actual wheel opening. */
    for (unsigned segment = 0; segment < 24; segment++)
    {
        const float a0 = (float)segment * 3.14159265359f / 24.0f;
        const float a1 = (float)(segment + 1u) *
                         3.14159265359f / 24.0f;
        const float y0o = center_y + sinf(a0) * outer_radius;
        const float z0o = center_z + cosf(a0) * outer_radius;
        const float y1o = center_y + sinf(a1) * outer_radius;
        const float z1o = center_z + cosf(a1) * outer_radius;
        const float y0i = center_y + sinf(a0) * inner_radius;
        const float z0i = center_z + cosf(a0) * inner_radius;
        const float y1i = center_y + sinf(a1) * inner_radius;
        const float z1i = center_z + cosf(a1) * inner_radius;

        add_quad(side * x_outer, y0o, z0o,
                 side * x_outer, y1o, z1o,
                 side * x_inner, y1i, z1i,
                 side * x_inner, y0i, z0i,
                 0.012f, 0.075f, 0.30f);
    }
}

static void build_player_car(void)
{
    /* New clean-sheet NA1 body. Front is +Z, rear is -Z. The loft follows
       the 1991 NSX's low nose, forward greenhouse, broad fender shoulders,
       recessed side intake and long rear deck. Dimensions are in metres. */
    static const NsxProfile profile[] =
    {
        {  2.2025f, 0.49f, 0.30f, 0.43f, 0.315f, 0.35f },
        {  2.02f,   0.65f, 0.35f, 0.57f, 0.355f, 0.48f },
        {  1.72f,   0.82f, 0.43f, 0.73f, 0.425f, 0.62f },
        {  1.36f,   0.89f, 0.50f, 0.81f, 0.485f, 0.68f },
        {  0.98f,   0.88f, 0.48f, 0.80f, 0.515f, 0.69f },
        {  0.55f,   0.86f, 0.46f, 0.79f, 0.535f, 0.70f },
        {  0.10f,   0.86f, 0.46f, 0.80f, 0.545f, 0.71f },
        { -0.38f,   0.88f, 0.47f, 0.82f, 0.555f, 0.73f },
        { -0.82f,   0.90f, 0.49f, 0.84f, 0.565f, 0.75f },
        { -1.25f,   0.905f,0.51f, 0.85f, 0.565f, 0.75f },
        { -1.66f,   0.87f, 0.47f, 0.81f, 0.525f, 0.71f },
        { -1.98f,   0.76f, 0.39f, 0.70f, 0.455f, 0.60f },
        { -2.2025f, 0.58f, 0.32f, 0.53f, 0.385f, 0.45f }
    };
    enum { BODY_RING = 13, LONG_STEPS = 8 };
    const size_t profile_count = sizeof(profile) / sizeof(profile[0]);

    player_shadow_vertex_start = scene_vertex_count;
    for (unsigned ring = 0; ring < 3; ring++)
    {
        const float rx = 0.94f - (float)ring * 0.13f;
        const float rz = 1.98f - (float)ring * 0.23f;
        const float ix = rx - 0.14f;
        const float iz = rz - 0.18f;
        for (unsigned segment = 0; segment < 24; segment++)
        {
            const float a0 = (float)segment * 6.28318530718f / 24.0f;
            const float a1 = (float)(segment + 1u) * 6.28318530718f / 24.0f;
            add_quad(cosf(a0) * rx, 0.012f, sinf(a0) * rz,
                     cosf(a1) * rx, 0.012f, sinf(a1) * rz,
                     cosf(a1) * ix, 0.012f, sinf(a1) * iz,
                     cosf(a0) * ix, 0.012f, sinf(a0) * iz,
                     0.022f + ring * 0.006f,
                     0.030f + ring * 0.006f,
                     0.046f + ring * 0.008f);
        }
    }
    player_shadow_vertex_count = scene_vertex_count - player_shadow_vertex_start;

    player_car_vertex_start = scene_vertex_count;
    player_car_paint_vertex_start = scene_vertex_count;
    use_matcap_uv = true;

    /* Curved longitudinal loft. Unlike the rejected mesh, the underside is
       deliberately open: the side-panel lower edge rises around each tire,
       creating real wheel-arch openings rather than painting an arch over a
       solid slab. Catmull-Rom interpolation removes the straight station
       transitions that made the old body look boxy. */
    float previous[BODY_RING][3];
    bool have_previous = false;
    for (size_t section = 0; section + 1u < profile_count; section++)
    {
        const NsxProfile* p0 = &profile[section == 0 ? 0 : section - 1u];
        const NsxProfile* p1 = &profile[section];
        const NsxProfile* p2 = &profile[section + 1u];
        const NsxProfile* p3 = &profile[
            section + 2u < profile_count ? section + 2u : profile_count - 1u];

        for (unsigned step = 0; step <= LONG_STEPS; step++)
        {
            if (section > 0 && step == 0)
                continue;

            const float t = (float)step / (float)LONG_STEPS;
            const float z = nsx_catmull(p0->z, p1->z, p2->z, p3->z, t);
            float width = nsx_catmull(p0->half_width, p1->half_width,
                                      p2->half_width, p3->half_width, t);
            float shoulder_y = nsx_catmull(p0->shoulder_y, p1->shoulder_y,
                                           p2->shoulder_y, p3->shoulder_y, t);
            float shoulder_width = nsx_catmull(
                p0->shoulder_width, p1->shoulder_width,
                p2->shoulder_width, p3->shoulder_width, t);
            float deck_y = nsx_catmull(p0->deck_y, p1->deck_y,
                                       p2->deck_y, p3->deck_y, t);
            float deck_width = nsx_catmull(p0->deck_width, p1->deck_width,
                                           p2->deck_width, p3->deck_width, t);

            width = fminf(0.905f, fmaxf(0.46f, width));
            shoulder_width = fminf(width - 0.025f,
                                   fmaxf(0.38f, shoulder_width));
            deck_width = fminf(shoulder_width - 0.025f,
                               fmaxf(0.32f, deck_width));
            deck_y = fminf(0.62f, fmaxf(0.28f, deck_y));

            /* Front and rear arch cuts match the actual tire radii and axle
               positions. The arch fades into the side sill beyond the tire. */
            float lower_y = 0.17f;
            const float wheel_z[2] = { 1.265f, -1.265f };
            const float wheel_radius[2] = { 0.294f, 0.317f };
            for (unsigned wheel = 0; wheel < 2; wheel++)
            {
                const float d = fabsf(z - wheel_z[wheel]);
                const float arch_radius = wheel_radius[wheel] + 0.040f;
                float candidate = 0.17f;
                if (d <= arch_radius)
                {
                    candidate = wheel_radius[wheel] +
                        sqrtf(fmaxf(0.0f, arch_radius * arch_radius - d * d)) +
                        0.012f;
                }
                else if (d < arch_radius + 0.18f)
                {
                    const float fade_t = (d - arch_radius) / 0.18f;
                    const float smooth = fade_t * fade_t *
                                         (3.0f - 2.0f * fade_t);
                    const float fade = 1.0f - smooth;
                    candidate = 0.17f +
                        (wheel_radius[wheel] + 0.012f - 0.17f) * fade;
                }
                lower_y = fmaxf(lower_y, candidate);
            }
            shoulder_y = fmaxf(shoulder_y, lower_y + 0.085f);

            float ring[BODY_RING][3] =
            {
                { -width, lower_y, z },
                { -width, lower_y + (shoulder_y - lower_y) * 0.42f, z },
                { -width * 0.985f, shoulder_y, z },
                { -shoulder_width, shoulder_y + 0.020f, z },
                { -deck_width, deck_y, z },
                { -deck_width * 0.46f, deck_y + 0.018f, z },
                { 0.0f, deck_y + 0.026f, z },
                { deck_width * 0.46f, deck_y + 0.018f, z },
                { deck_width, deck_y, z },
                { shoulder_width, shoulder_y + 0.020f, z },
                { width * 0.985f, shoulder_y, z },
                { width, lower_y + (shoulder_y - lower_y) * 0.42f, z },
                { width, lower_y, z }
            };

            if (have_previous)
            {
                for (unsigned edge = 0; edge + 1u < BODY_RING; edge++)
                {
                    float tone = 1.0f;
                    if (edge == 0u || edge == 11u)
                        tone = 0.78f;
                    else if (edge == 2u || edge == 9u)
                        tone = 1.13f;
                    else if (edge == 3u || edge == 8u)
                        tone = 1.08f;
                    add_quad_points(previous[edge], ring[edge],
                                    ring[edge + 1u], previous[edge + 1u],
                                    0.018f * tone, 0.155f * tone,
                                    0.66f * tone);
                }
            }
            memcpy(previous, ring, sizeof(previous));
            have_previous = true;
        }
    }

    /* The NSX greenhouse is set forward on the long-tail body. The roof is
       a narrow crowned panel; the windshield and rear hatch are separate
       reflective glass surfaces rather than a box-shaped cabin. */
    add_quad(-0.635f, 0.565f, 0.94f,
              0.635f, 0.565f, 0.94f,
              0.515f, 1.105f, 0.22f,
             -0.515f, 1.105f, 0.22f,
             0.018f, 0.16f, 0.68f);

    /* Roof crown and subtle curvature, split along the centre ridge. */
    add_quad(-0.515f, 1.105f, 0.22f,
              0.0f, 1.165f, 0.22f,
              0.0f, 1.165f, -0.42f,
             -0.515f, 1.105f, -0.42f,
             0.022f, 0.18f, 0.72f);
    add_quad(0.0f, 1.165f, 0.22f,
              0.515f, 1.105f, 0.22f,
              0.515f, 1.105f, -0.42f,
              0.0f, 1.165f, -0.42f,
             0.022f, 0.18f, 0.72f);

    /* Painted A-pillars and rear buttresses frame the glasshouse. */
    add_quad(-0.635f, 0.565f, 0.94f,
             -0.515f, 1.105f, 0.22f,
             -0.475f, 1.095f, 0.22f,
             -0.565f, 0.585f, 0.91f,
             0.018f, 0.15f, 0.62f);
    add_quad(0.635f, 0.565f, 0.94f,
             0.565f, 0.585f, 0.91f,
             0.475f, 1.095f, 0.22f,
             0.515f, 1.105f, 0.22f,
             0.018f, 0.15f, 0.62f);
    add_quad(-0.515f, 1.105f, -0.42f,
             -0.475f, 1.095f, -0.42f,
             -0.655f, 0.60f, -1.08f,
             -0.70f, 0.575f, -1.12f,
             0.018f, 0.15f, 0.62f);
    add_quad(0.515f, 1.105f, -0.42f,
             0.70f, 0.575f, -1.12f,
             0.655f, 0.60f, -1.08f,
             0.475f, 1.095f, -0.42f,
             0.018f, 0.15f, 0.62f);

    player_car_paint_vertex_count =
        scene_vertex_count - player_car_paint_vertex_start;

    /* Reflective glazing: steep front screen, long rear hatch and the
       distinctive forward-cabin side windows. */
    player_car_glass_vertex_start = scene_vertex_count;
    use_matcap_uv = true;
    add_quad(-0.60f, 0.60f, 0.91f,
              0.60f, 0.60f, 0.91f,
              0.49f, 1.105f, 0.245f,
             -0.49f, 1.105f, 0.245f,
             0.12f, 0.24f, 0.34f);
    add_quad(-0.49f, 1.105f, -0.42f,
              0.49f, 1.105f, -0.42f,
              0.655f, 0.605f, -1.10f,
             -0.655f, 0.605f, -1.10f,
             0.055f, 0.13f, 0.22f);

    add_quad(-0.625f, 0.615f, 0.86f,
             -0.515f, 1.095f, 0.27f,
             -0.515f, 1.095f, -0.37f,
             -0.665f, 0.625f, -0.73f,
             0.12f, 0.23f, 0.34f);
    add_quad(0.625f, 0.615f, 0.86f,
             0.665f, 0.625f, -0.73f,
             0.515f, 1.095f, -0.37f,
             0.515f, 1.095f, 0.27f,
             0.12f, 0.23f, 0.34f);

    /* Rear quarter glass narrows into the rear buttresses. */
    add_quad(-0.665f, 0.625f, -0.73f,
             -0.515f, 1.095f, -0.37f,
             -0.49f, 1.105f, -0.42f,
             -0.655f, 0.605f, -1.10f,
             0.08f, 0.17f, 0.26f);
    add_quad(0.665f, 0.625f, -0.73f,
             0.655f, 0.605f, -1.10f,
             0.49f, 1.105f, -0.42f,
             0.515f, 1.095f, -0.37f,
             0.08f, 0.17f, 0.26f);
    player_car_glass_vertex_count =
        scene_vertex_count - player_car_glass_vertex_start;
    use_matcap_uv = false;

    /* Matte trim, fascias and period-correct details. */
    /* Closed pop-up headlamp lids are flush with the sloping hood. */
    add_quad(-0.70f, 0.455f, 1.56f, -0.34f, 0.485f, 1.58f,
             -0.34f, 0.495f, 1.91f, -0.70f, 0.465f, 1.88f,
             0.018f, 0.12f, 0.48f);
    add_quad(0.34f, 0.485f, 1.58f, 0.70f, 0.455f, 1.56f,
              0.70f, 0.465f, 1.88f, 0.34f, 0.495f, 1.91f,
             0.018f, 0.12f, 0.48f);
    add_quad(-0.73f, 0.425f, 1.91f, -0.33f, 0.455f, 1.93f,
             -0.33f, 0.462f, 1.96f, -0.73f, 0.432f, 1.94f,
             0.012f, 0.018f, 0.035f);
    add_quad(0.33f, 0.455f, 1.93f, 0.73f, 0.425f, 1.91f,
              0.73f, 0.432f, 1.94f, 0.33f, 0.462f, 1.96f,
             0.012f, 0.018f, 0.035f);

    /* Front bumper, central intake, brake ducts and corner markers. */
    add_quad(-0.78f, 0.19f, 2.08f, 0.78f, 0.19f, 2.08f,
              0.80f, 0.31f, 2.16f, -0.80f, 0.31f, 2.16f,
             0.025f, 0.030f, 0.040f);
    add_quad(-0.47f, 0.295f, 2.165f, 0.47f, 0.295f, 2.165f,
              0.39f, 0.405f, 2.165f, -0.39f, 0.405f, 2.165f,
             0.006f, 0.014f, 0.022f);
    add_quad(-0.80f, 0.37f, 2.13f, -0.73f, 0.37f, 2.13f,
             -0.73f, 0.43f, 2.13f, -0.80f, 0.43f, 2.13f,
             0.96f, 0.40f, 0.045f);
    add_quad(0.73f, 0.37f, 2.13f, 0.80f, 0.37f, 2.13f,
              0.80f, 0.43f, 2.13f, 0.73f, 0.43f, 2.13f,
             0.96f, 0.40f, 0.045f);

    /* Side intake recess behind each door, immediately ahead of the rear
       wheel. This is a defining first-generation NSX feature. */
    add_quad(-0.904f, 0.34f, -0.58f, -0.904f, 0.54f, -0.58f,
             -0.904f, 0.54f, -1.02f, -0.904f, 0.34f, -1.02f,
             0.008f, 0.014f, 0.026f);
    add_quad(0.904f, 0.34f, -1.02f, 0.904f, 0.54f, -1.02f,
              0.904f, 0.54f, -0.58f, 0.904f, 0.34f, -0.58f,
             0.008f, 0.014f, 0.026f);
    add_quad(-0.91f, 0.37f, -0.62f, -0.91f, 0.39f, -0.62f,
             -0.91f, 0.49f, -0.96f, -0.91f, 0.47f, -0.96f,
             0.10f, 0.12f, 0.17f);
    add_quad(0.91f, 0.37f, -0.62f, 0.91f, 0.47f, -0.96f,
              0.91f, 0.49f, -0.96f, 0.91f, 0.39f, -0.62f,
             0.10f, 0.12f, 0.17f);

    /* Door shut lines, handles and mirrors. */
    add_quad(-0.906f, 0.29f, 0.24f, -0.906f, 0.49f, 0.24f,
             -0.906f, 0.49f, -0.38f, -0.906f, 0.29f, -0.38f,
             0.006f, 0.025f, 0.12f);
    add_quad(0.906f, 0.29f, -0.38f, 0.906f, 0.49f, -0.38f,
              0.906f, 0.49f, 0.24f, 0.906f, 0.29f, 0.24f,
             0.006f, 0.025f, 0.12f);
    add_quad(-0.914f, 0.51f, -0.13f, -0.914f, 0.54f, -0.13f,
             -0.914f, 0.54f, -0.29f, -0.914f, 0.51f, -0.29f,
             0.32f, 0.38f, 0.52f);
    add_quad(0.914f, 0.51f, -0.29f, 0.914f, 0.54f, -0.29f,
              0.914f, 0.54f, -0.13f, 0.914f, 0.51f, -0.13f,
             0.32f, 0.38f, 0.52f);

    /* Compact side mirrors mounted at the front corners of the windows. */
    add_quad(-0.69f, 0.70f, 0.63f, -0.82f, 0.72f, 0.59f,
             -0.80f, 0.78f, 0.50f, -0.65f, 0.76f, 0.55f,
             0.018f, 0.025f, 0.040f);
    add_quad(0.69f, 0.70f, 0.63f, 0.65f, 0.76f, 0.55f,
              0.80f, 0.78f, 0.50f, 0.82f, 0.72f, 0.59f,
             0.018f, 0.025f, 0.040f);

    /* Rear deck cooling vents, wide tail lamps and integrated rear valance. */
    for (unsigned vent = 0; vent < 7; vent++)
    {
        const float x = -0.42f + (float)vent * 0.14f;
        add_quad(x, 0.555f, -1.56f,
                 x + 0.055f, 0.555f, -1.56f,
                 x + 0.055f, 0.555f, -1.83f,
                 x, 0.555f, -1.83f,
                 0.035f, 0.045f, 0.060f);
    }
    add_quad(-0.69f, 0.365f, -2.195f, 0.69f, 0.365f, -2.195f,
              0.69f, 0.505f, -2.195f, -0.69f, 0.505f, -2.195f,
             0.025f, 0.016f, 0.026f);
    add_quad(-0.67f, 0.39f, -2.208f, -0.28f, 0.39f, -2.208f,
             -0.28f, 0.49f, -2.208f, -0.67f, 0.49f, -2.208f,
             0.90f, 0.025f, 0.040f);
    add_quad(0.28f, 0.39f, -2.208f, 0.67f, 0.39f, -2.208f,
              0.67f, 0.49f, -2.208f, 0.28f, 0.49f, -2.208f,
             0.90f, 0.025f, 0.040f);
    add_quad(-0.15f, 0.235f, -2.21f, 0.15f, 0.235f, -2.21f,
              0.15f, 0.325f, -2.21f, -0.15f, 0.325f, -2.21f,
             0.74f, 0.78f, 0.72f);
    add_quad(-0.73f, 0.15f, -2.12f, 0.73f, 0.15f, -2.12f,
              0.73f, 0.27f, -2.17f, -0.73f, 0.27f, -2.17f,
             0.018f, 0.024f, 0.034f);

    /* Five-spoke alloys, factory staggered tires and true exposed wheel
       openings. Front: 205/50ZR15; rear: 225/50ZR16. */
    add_wheel(-0.755f, 1.265f, 0.294f, 0.294f, 0.205f);
    add_wheel( 0.755f, 1.265f, 0.294f, 0.294f, 0.205f);
    add_wheel(-0.765f, -1.265f, 0.317f, 0.317f, 0.225f);
    add_wheel( 0.765f, -1.265f, 0.317f, 0.317f, 0.225f);
    nsx_add_wheel_arch(-1.0f, 1.265f, 0.294f);
    nsx_add_wheel_arch( 1.0f, 1.265f, 0.294f);
    nsx_add_wheel_arch(-1.0f, -1.265f, 0.317f);
    nsx_add_wheel_arch( 1.0f, -1.265f, 0.317f);

    player_car_vertex_count = scene_vertex_count - player_car_vertex_start;
}
static void build_scene(void)
{
    scene_vertex_count = 0;

    /* The track has its own UV-enabled buffer and asphalt material. */

    /* Append the reusable coastal environment generated from track samples. */
    const EnvironmentVertex* environment_mesh = environment_get_vertices();
    const size_t environment_count = environment_get_vertex_count();
    if (environment_mesh != NULL && environment_count <=
        (MAX_SCENE_VERTICES - scene_vertex_count))
    {
        for (size_t i = 0; i < environment_count; i++)
        {
            add_vertex(
                environment_mesh[i].position[0],
                environment_mesh[i].position[1],
                environment_mesh[i].position[2],
                environment_mesh[i].color[0],
                environment_mesh[i].color[1],
                environment_mesh[i].color[2]
            );
        }
    }


    build_player_car();

    /* Car vertices above are authored directly in vehicle-local space.
       Do not reinterpret them as world coordinates relative to the track
       origin: the route start can be far from world origin. */
}

static void update_player_car_transform(void)
{
    if (vertex_buffer == NULL || player_car_vertex_count == 0)
        return;

    TrackPose pose;
    if (!vehicle_get_track_pose(&pose))
        return;

    for (size_t i = 0; i < player_shadow_vertex_count; i++)
    {
        const size_t index = player_shadow_vertex_start + i;
        const RenderVertex* local = &scene_vertices[index];
        RenderVertex* world = &vertex_buffer[index];
        world->position[0] = pose.position[0] +
            pose.right[0] * local->position[0] * 0.92f +
            pose.forward[0] * local->position[2];
        world->position[1] = pose.position[1] + local->position[1];
        world->position[2] = pose.position[2] +
            pose.right[2] * local->position[0] * 0.92f +
            pose.forward[2] * local->position[2];
    }

    for (size_t i = 0; i < player_car_vertex_count; i++)
    {
        const size_t index = player_car_vertex_start + i;
        const RenderVertex* local = &scene_vertices[index];
        RenderVertex* world = &vertex_buffer[index];

        /* The body is authored around the vehicle origin in world-scale
           units; no post-hoc stretch or camera-relative offset is required. */
        const float body_longitudinal = local->position[2];
        world->position[0] = pose.position[0] +
            pose.right[0] * local->position[0] +
            pose.forward[0] * body_longitudinal;
        world->position[1] = pose.position[1] + local->position[1];
        world->position[2] = pose.position[2] +
            pose.right[2] * local->position[0] +
            pose.forward[2] * body_longitudinal;
    }
}

static void effect_add_vertex(const float position[3],
                               float red, float green, float blue, float alpha)
{
    if (effect_vertex_count >= MAX_EFFECT_VERTICES || effect_buffer == NULL)
        return;
    RenderVertex* vertex = &effect_buffer[effect_vertex_count++];
    vertex->position[0] = position[0];
    vertex->position[1] = position[1];
    vertex->position[2] = position[2];
    vertex->color[0] = red;
    vertex->color[1] = green;
    vertex->color[2] = blue;
    vertex->color[3] = alpha;
    vertex->texcoord[0] = 0.0f;
    vertex->texcoord[1] = 0.0f;
}

static void effect_add_quad(const float a[3], const float b[3],
                            const float c[3], const float d[3],
                            float red, float green, float blue, float alpha)
{
    effect_add_vertex(a, red, green, blue, alpha);
    effect_add_vertex(b, red, green, blue, alpha);
    effect_add_vertex(c, red, green, blue, alpha);
    effect_add_vertex(a, red, green, blue, alpha);
    effect_add_vertex(c, red, green, blue, alpha);
    effect_add_vertex(d, red, green, blue, alpha);
}

static void effect_point(const float origin[3], const float right[3],
                         const float forward[3], float x, float y,
                         float forward_offset, float output[3])
{
    output[0] = origin[0] + right[0] * x + forward[0] * forward_offset;
    output[1] = origin[1] + y;
    output[2] = origin[2] + right[2] * x + forward[2] * forward_offset;
}

static void update_speed_effects(const TrackPose* pose,
                                 const VehicleState* vehicle)
{
    effect_vertex_count = 0;
    if (pose == NULL || vehicle == NULL || effect_buffer == NULL)
        return;

    const float speed_ratio = fminf(1.0f, fmaxf(0.0f, vehicle->speed / 45.0f));
    effect_phase += 0.08f + speed_ratio * 0.38f;

    const bool drifting = fabsf(vehicle->steering) > 0.52f &&
                          vehicle->speed > 13.0f;
    const bool offroad = fabsf(vehicle->lateral_offset) >
                         track_get_road_width() * 0.5f - 0.22f;
    const bool scraping = fabsf(vehicle->lateral_offset) >
                          track_get_road_width() * 0.5f - 0.055f;

    /* Short, isolated peripheral streak sprites sit in the world beside the
       road. There is deliberately no camera-plane border or full-screen quad. */
    if (speed_ratio > 0.58f)
    {
        for (unsigned i = 0; i < 4; i++)
        {
            const float side = (i & 1u) ? 1.0f : -1.0f;
            const float longitudinal = 1.0f + (float)(i / 2u) * 1.35f;
            const float center[3] =
            {
                pose->position[0] + pose->right[0] *
                    (vehicle->lateral_offset + side * 2.45f) +
                    pose->forward[0] * longitudinal,
                pose->position[1] + 0.62f + (float)(i & 1u) * 0.24f,
                pose->position[2] + pose->right[2] *
                    (vehicle->lateral_offset + side * 2.45f) +
                    pose->forward[2] * longitudinal
            };
            const float length = 0.26f + speed_ratio * 0.34f;
            const float width = 0.010f + speed_ratio * 0.008f;
            float p0[3], p1[3], p2[3], p3[3];
            effect_point(center, pose->right, pose->forward,
                         -length, -width, 0.0f, p0);
            effect_point(center, pose->right, pose->forward,
                         length, -width, 0.0f, p1);
            effect_point(center, pose->right, pose->forward,
                         length * 0.75f, width, 0.0f, p2);
            effect_point(center, pose->right, pose->forward,
                         -length * 0.75f, width, 0.0f, p3);
            effect_add_quad(p0, p1, p2, p3,
                            0.58f, 0.79f, 1.0f,
                            0.18f + speed_ratio * 0.12f);
        }
    }

    /* Tire smoke and coastal dust are small animated world-space sprites,
       attached to the rear tire contact patches rather than the camera. */
    if (drifting || offroad)
    {
        for (unsigned wheel = 0; wheel < 2; wheel++)
        {
            const float side = wheel == 0 ? -0.77f : 0.77f;
            for (unsigned puff = 0; puff < 3; puff++)
            {
                const float phase = effect_phase + (float)wheel * 1.9f +
                                    (float)puff * 2.1f;
                const float spread = 0.10f + (float)puff * 0.12f;
                const float size = (offroad ? 0.20f : 0.15f) +
                                   (float)puff * 0.075f;
                const float center[3] =
                {
                    pose->position[0] + pose->right[0] *
                        (vehicle->lateral_offset + side + sinf(phase) * spread) -
                        pose->forward[0] * (1.55f + (float)puff * 0.23f),
                    pose->position[1] + 0.22f + (float)puff * 0.15f,
                    pose->position[2] + pose->right[2] *
                        (vehicle->lateral_offset + side + sinf(phase) * spread) -
                        pose->forward[2] * (1.55f + (float)puff * 0.23f)
                };
                float p0[3], p1[3], p2[3], p3[3];
                effect_point(center, pose->right, pose->forward,
                             -size, -size * 0.62f, 0.0f, p0);
                effect_point(center, pose->right, pose->forward,
                             size, -size * 0.62f, 0.0f, p1);
                effect_point(center, pose->right, pose->forward,
                             size * 0.82f, size * 0.62f, 0.0f, p2);
                effect_point(center, pose->right, pose->forward,
                             -size * 0.82f, size * 0.62f, 0.0f, p3);
                if (offroad)
                    effect_add_quad(p0, p1, p2, p3,
                                    0.70f, 0.56f, 0.38f,
                                    0.36f - (float)puff * 0.075f);
                else
                    effect_add_quad(p0, p1, p2, p3,
                                    0.68f, 0.73f, 0.79f,
                                    0.28f - (float)puff * 0.055f);
            }
        }
    }

    if (scraping)
    {
        for (unsigned spark = 0; spark < 3; spark++)
        {
            const float side = (spark & 1u) ? 0.82f : -0.82f;
            const float center[3] =
            {
                pose->position[0] + pose->right[0] *
                    (vehicle->lateral_offset + side),
                pose->position[1] + 0.28f + (float)spark * 0.06f,
                pose->position[2] + pose->right[2] *
                    (vehicle->lateral_offset + side) -
                    pose->forward[2] * (0.9f + (float)spark * 0.16f)
            };
            const float size = 0.055f + (float)spark * 0.018f;
            float p0[3], p1[3], p2[3], p3[3];
            effect_point(center, pose->right, pose->forward,
                         -size, -size, 0.04f, p0);
            effect_point(center, pose->right, pose->forward,
                         size, -size, 0.04f, p1);
            effect_point(center, pose->right, pose->forward,
                         size * 0.5f, size, 0.04f, p2);
            effect_point(center, pose->right, pose->forward,
                         -size * 0.5f, size, 0.04f, p3);
            effect_add_quad(p0, p1, p2, p3,
                            1.0f, 0.64f, 0.19f, 0.94f);
        }
    }

    if (effect_vertex_count > 0)
        GSPGPU_FlushDataCache(effect_buffer,
                              (u32)(effect_vertex_count * sizeof(RenderVertex)));
}

static void render_draw_eye(C3D_RenderTarget* target, float eye_offset)
{
    C3D_Mtx view_projection;

    /* Citro2D changes active GPU state. Restore the 3D pipeline for each eye. */
    C3D_BindProgram(&shader_program);
    C3D_SetAttrInfo(&render_attributes);
    C3D_SetBufInfo(&render_buffers);
    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);

    TrackPose player_pose;
    if (!vehicle_get_track_pose(&player_pose))
        return;

    camera_build_follow_view_projection(
        &view_projection,
        eye_offset,
        C3D_AspectRatioTop,
        player_pose.position,
        player_pose.forward
    );

    C3D_RenderTargetClear(target, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
    C3D_FrameDrawOn(target);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, view_projection_location, &view_projection);
    C3D_TexEnv* environment = C3D_GetTexEnv(0);

    /* Textured road and shoulders are drawn first. Depth testing keeps the
       surrounding scene correctly layered over the road where geometry meets. */
    C3D_TexBind(0, &asphalt_texture);
    C3D_TexEnvSrc(environment, C3D_Both,
                  GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers, track_vertex_buffer,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    C3D_DrawArrays(GPU_TRIANGLES, 0, (int)track_vertex_count);

    /* Environment stays vertex-colored. */
    C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers, vertex_buffer,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    C3D_DrawArrays(GPU_TRIANGLES, 0, (int)player_shadow_vertex_start);

    /* Soft-edged nested ellipses are rendered immediately below the car. */
    C3D_DrawArrays(GPU_TRIANGLES, (int)player_shadow_vertex_start,
                   (int)player_shadow_vertex_count);

    /* Body panels receive a restrained metallic-paint sheen texture. */
    C3D_TexBind(0, &paint_texture);
    C3D_TexEnvSrc(environment, C3D_Both,
                  GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers,
                vertex_buffer + player_car_paint_vertex_start,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    C3D_DrawArrays(GPU_TRIANGLES, 0, (int)player_car_paint_vertex_count);

    /* Front and rear valances, mirrors, intake trim and other components
       authored between the body and glass remain matte. */
    C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers,
                vertex_buffer + player_car_paint_vertex_start +
                    player_car_paint_vertex_count,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    C3D_DrawArrays(GPU_TRIANGLES, 0,
        (int)(player_car_glass_vertex_start -
              player_car_paint_vertex_start -
              player_car_paint_vertex_count));

    /* Blue-tinted glass uses the same sphere-map reflection with a darker
       vertex tint; tires, lights and trim remain matte. */
    C3D_TexBind(0, &paint_texture);
    C3D_TexEnvSrc(environment, C3D_Both,
                  GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers,
                vertex_buffer + player_car_glass_vertex_start,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    C3D_DrawArrays(GPU_TRIANGLES, 0, (int)player_car_glass_vertex_count);

    /* Tires, lights, trim and aero details remain matte vertex colors. */
    C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers,
                vertex_buffer + player_car_glass_vertex_start +
                    player_car_glass_vertex_count,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    C3D_DrawArrays(GPU_TRIANGLES, 0,
        (int)(scene_vertex_count - player_car_glass_vertex_start -
              player_car_glass_vertex_count));

    if (effect_vertex_count > 0)
    {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD,
                       GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
                       GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_COLOR);
        C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
        C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
        BufInfo_Init(&render_buffers);
        BufInfo_Add(&render_buffers, effect_buffer,
                    sizeof(RenderVertex), 3, 0x210);
        C3D_SetBufInfo(&render_buffers);
        C3D_DrawArrays(GPU_TRIANGLES, 0, (int)effect_vertex_count);
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD,
                       GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
                       GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    }
}

bool render_init(void)
{
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))
        return false;

    citro3d_ready = true;
    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);

    target_left = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    target_right = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (target_left == NULL || target_right == NULL)
        return false;

    C3D_RenderTargetSetOutput(target_left, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
    C3D_RenderTargetSetOutput(target_right, GFX_TOP, GFX_RIGHT, DISPLAY_TRANSFER_FLAGS);

    vertex_shader = DVLB_ParseFile((u32*)vshader_shbin, vshader_shbin_size);
    if (vertex_shader == NULL)
        return false;

    shaderProgramInit(&shader_program);
    shader_ready = true;
    shaderProgramSetVsh(&shader_program, &vertex_shader->DVLE[0]);
    C3D_BindProgram(&shader_program);

    view_projection_location = shaderInstanceGetUniformLocation(
        shader_program.vertexShader,
        "viewProjection"
    );
    if (view_projection_location < 0)
        return false;

    AttrInfo_Init(&render_attributes);
    AttrInfo_AddLoader(&render_attributes, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(&render_attributes, 1, GPU_FLOAT, 4);
    AttrInfo_AddLoader(&render_attributes, 2, GPU_FLOAT, 2);

    camera_init();
    if (!track_init())
        return false;
    if (!environment_init())
        return false;

    const TrackVertex* track_mesh = track_get_vertices();
    track_vertex_count = track_get_vertex_count();
    if (track_mesh == NULL || track_vertex_count == 0)
        return false;

    track_vertex_buffer = (RenderVertex*)linearAlloc(
        track_vertex_count * sizeof(RenderVertex));
    if (track_vertex_buffer == NULL)
        return false;

    for (size_t i = 0; i < track_vertex_count; i++)
    {
        memcpy(&track_vertex_buffer[i], &track_mesh[i], sizeof(RenderVertex));
    }

    if (!C3D_TexInit(&asphalt_texture, 128, 128, GPU_RGB565))
        return false;
    asphalt_texture_ready = true;

    /* PICA200 stores texture texels in 8x8 Morton-ordered tiles. Generate
       a subtle, seamless asphalt grain directly in that hardware layout. */
    u16* texture_pixels = (u16*)asphalt_texture.data;
    for (unsigned y = 0; y < 128; y++)
    {
        for (unsigned x = 0; x < 128; x++)
        {
            const float angle_x = (float)x * 0.04908738521f;
            const float angle_y = (float)y * 0.04908738521f;
            const float broad =
                sinf(angle_x * 3.0f + sinf(angle_y * 2.0f)) *
                cosf(angle_y * 4.0f - angle_x * 1.5f);
            const float aggregate =
                0.52f * sinf(angle_x * 17.0f) * sinf(angle_y * 19.0f) +
                0.31f * sinf(angle_x * 29.0f + angle_y * 23.0f) +
                0.17f * cosf(angle_x * 37.0f - angle_y * 31.0f);
            int gray = 202 + (int)(broad * 10.0f + aggregate * 17.0f);
            if (gray < 0)
                gray = 0;
            if (gray > 255)
                gray = 255;
            const u16 rgb565 = (u16)(((unsigned)gray >> 3 << 11) |
                                     ((unsigned)gray >> 2 << 5) |
                                     ((unsigned)gray >> 3));
            const unsigned morton =
                (x & 1u) | ((y & 1u) << 1) |
                ((x & 2u) << 1) | ((y & 2u) << 2) |
                ((x & 4u) << 2) | ((y & 4u) << 3);
            const unsigned block = (y >> 3) * 16u + (x >> 3);
            texture_pixels[block * 64u + morton] = rgb565;
        }
    }
    C3D_TexFlush(&asphalt_texture);
    C3D_TexSetFilter(&asphalt_texture, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&asphalt_texture, GPU_REPEAT, GPU_REPEAT);

    if (!C3D_TexInit(&paint_texture, 64, 64, GPU_RGB565))
        return false;
    paint_texture_ready = true;
    u16* paint_pixels = (u16*)paint_texture.data;
    for (unsigned y = 0; y < 64; y++)
    {
        for (unsigned x = 0; x < 64; x++)
        {
            const float u = (float)x / 63.0f;
            const float v = (float)y / 63.0f;
            const float horizon = expf(-((v - 0.50f) * (v - 0.50f) * 190.0f));
            const float studio = expf(-((u - 0.31f) * (u - 0.31f) * 42.0f +
                                        (v - 0.82f) * (v - 0.82f) * 105.0f));
            const float broad = expf(-((u - 0.73f) * (u - 0.73f) * 8.0f +
                                       (v - 0.76f) * (v - 0.76f) * 15.0f));
            const float lower = fmaxf(0.0f, (0.42f - v) * 0.75f);
            float red = 0.055f + horizon * 0.18f + studio * 0.88f +
                        broad * 0.18f - lower * 0.025f;
            float green = 0.13f + horizon * 0.30f + studio * 0.88f +
                          broad * 0.24f - lower * 0.045f;
            float blue = 0.28f + horizon * 0.46f + studio * 0.82f +
                         broad * 0.31f - lower * 0.055f;
            const unsigned r = (unsigned)(fminf(1.0f, fmaxf(0.0f, red)) * 255.0f);
            const unsigned g = (unsigned)(fminf(1.0f, fmaxf(0.0f, green)) * 255.0f);
            const unsigned b = (unsigned)(fminf(1.0f, fmaxf(0.0f, blue)) * 255.0f);
            const u16 pixel = (u16)(((r >> 3) << 11) |
                                    ((g >> 2) << 5) | (b >> 3));
            const unsigned morton =
                (x & 1u) | ((y & 1u) << 1) |
                ((x & 2u) << 1) | ((y & 2u) << 2) |
                ((x & 4u) << 2) | ((y & 4u) << 3);
            const unsigned block = (y >> 3) * 8u + (x >> 3);
            paint_pixels[block * 64u + morton] = pixel;
        }
    }
    C3D_TexFlush(&paint_texture);
    C3D_TexSetFilter(&paint_texture, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&paint_texture, GPU_REPEAT, GPU_REPEAT);

    build_scene();
    if (scene_vertex_count == 0)
        return false;

    effect_buffer = (RenderVertex*)linearAlloc(
        MAX_EFFECT_VERTICES * sizeof(RenderVertex));
    if (effect_buffer == NULL)
        return false;

    vertex_buffer = (RenderVertex*)linearAlloc(scene_vertex_count * sizeof(RenderVertex));
    if (vertex_buffer == NULL)
        return false;

    memcpy(vertex_buffer, scene_vertices, scene_vertex_count * sizeof(RenderVertex));

    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers, vertex_buffer, sizeof(RenderVertex), 3, 0x210);

    C3D_SetAttrInfo(&render_attributes);
    C3D_SetBufInfo(&render_buffers);

    C3D_TexEnv* environment = C3D_GetTexEnv(0);
    C3D_TexEnvInit(environment);
    C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);

    return true;
}


void render_draw(float slider)
{
    const float iod = slider / 3.0f;
    update_player_car_transform();
    TrackPose pose;
    if (vehicle_get_track_pose(&pose))
        update_speed_effects(&pose, vehicle_get_state());

    render_draw_eye(target_left, -iod);

    /* At zero slider, the left-eye image is also the correct 2D image. */
    if (iod > 0.0f)
        render_draw_eye(target_right, iod);

    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, true);
    C3D_FogLutBind(NULL);
    C3D_DepthMap(true, -1.0f, 0.0f);
}

void render_exit(void)
{
    environment_exit();
    track_exit();

    if (track_vertex_buffer != NULL)
    {
        linearFree(track_vertex_buffer);
        track_vertex_buffer = NULL;
        track_vertex_count = 0;
    }

    if (asphalt_texture_ready)
    {
        C3D_TexDelete(&asphalt_texture);
        asphalt_texture_ready = false;
    }

    if (paint_texture_ready)
    {
        C3D_TexDelete(&paint_texture);
        paint_texture_ready = false;
    }

    if (effect_buffer != NULL)
    {
        linearFree(effect_buffer);
        effect_buffer = NULL;
        effect_vertex_count = 0;
    }

    if (vertex_buffer != NULL)
    {
        linearFree(vertex_buffer);
        vertex_buffer = NULL;
    }

    if (shader_ready)
    {
        shaderProgramFree(&shader_program);
        shader_ready = false;
    }

    if (vertex_shader != NULL)
    {
        DVLB_Free(vertex_shader);
        vertex_shader = NULL;
    }

    if (target_left != NULL)
    {
        C3D_RenderTargetDelete(target_left);
        target_left = NULL;
    }

    if (target_right != NULL)
    {
        C3D_RenderTargetDelete(target_right);
        target_right = NULL;
    }

    if (citro3d_ready)
    {
        C3D_Fini();
        citro3d_ready = false;
    }
}
