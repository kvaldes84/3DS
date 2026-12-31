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
static C3D_FogLut scene_fog_lut;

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
                      float radius_y, float radius_z)
{
    const unsigned segments = 16;
    const float pi = 3.14159265359f;
    const float inner_x = center_x * 0.77f;
    const float outer_x = center_x;
    const float center_y = radius_y;
    const float rim_radius_y = radius_y * 0.61f;
    const float rim_radius_z = radius_z * 0.61f;

    for (unsigned i = 0; i < segments; i++)
    {
        const float a0 = (float)i * 2.0f * pi / (float)segments;
        const float a1 = (float)(i + 1u) * 2.0f * pi / (float)segments;
        const float y0 = center_y + cosf(a0) * radius_y;
        const float y1 = center_y + cosf(a1) * radius_y;
        const float z0 = center_z + sinf(a0) * radius_z;
        const float z1 = center_z + sinf(a1) * radius_z;
        const float shade = (i & 1u) ? 0.055f : 0.085f;

        add_quad(inner_x, y0, z0, outer_x, y0, z0,
                 outer_x, y1, z1, inner_x, y1, z1,
                 shade, shade + 0.008f, shade + 0.012f);

        const float rim_y0 = center_y + cosf(a0) * rim_radius_y;
        const float rim_y1 = center_y + cosf(a1) * rim_radius_y;
        const float rim_z0 = center_z + sinf(a0) * rim_radius_z;
        const float rim_z1 = center_z + sinf(a1) * rim_radius_z;
        const float hub_x = outer_x + (center_x > 0.0f ? 0.012f : -0.012f);
        add_triangle(hub_x, center_y, center_z,
                     hub_x, rim_y0, rim_z0,
                     hub_x, rim_y1, rim_z1,
                     (i & 1u) ? 0.43f : 0.64f,
                     (i & 1u) ? 0.48f : 0.69f,
                     (i & 1u) ? 0.53f : 0.73f);
    }

    const float hub_x = outer_x + (center_x > 0.0f ? 0.018f : -0.018f);
    /* Five machined spokes and a recessed hub make the NSX period alloy
       wheel read as a wheel rather than a flat silver disc. */
    for (unsigned spoke = 0; spoke < 5; spoke++)
    {
        const float angle = (float)spoke * 1.25663706144f + 0.12f;
        const float angle_a = angle - 0.12f;
        const float angle_b = angle + 0.12f;
        const float outer_radius = 0.19f;
        const float inner_radius = 0.075f;
        const float spoke_center_y = center_y;
        const float y_a = spoke_center_y + cosf(angle_a) * outer_radius;
        const float z_a = center_z + sinf(angle_a) * outer_radius;
        const float y_b = spoke_center_y + cosf(angle_b) * outer_radius;
        const float z_b = center_z + sinf(angle_b) * outer_radius;
        const float y_inner = spoke_center_y + cosf(angle) * inner_radius;
        const float z_inner = center_z + sinf(angle) * inner_radius;
        add_triangle(hub_x, y_inner, z_inner,
                     hub_x, y_a, z_a, hub_x, y_b, z_b,
                     0.72f, 0.76f, 0.81f);
    }
    const float cap = 0.065f;
    for (unsigned i = 0; i < 6; i++)
    {
        const float a0 = (float)i * 2.0f * pi / 6.0f;
        const float a1 = (float)(i + 1u) * 2.0f * pi / 6.0f;
        add_triangle(hub_x, 0.39f, center_z,
                     hub_x, center_y + cosf(a0) * cap,
                     center_z + sinf(a0) * cap,
                     hub_x, center_y + cosf(a1) * cap,
                     center_z + sinf(a1) * cap,
                     0.78f, 0.80f, 0.79f);
    }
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

static void nsx_add_wheel_arch(float side, float center_z, float radius)
{
    const float center_y = radius;
    const float x_outer = side * 0.914f;
    const float x_inner = side * 0.888f;
    for (unsigned segment = 0; segment < 16; segment++)
    {
        const float a0 = (float)segment * 3.14159265359f / 16.0f;
        const float a1 = (float)(segment + 1u) *
                         3.14159265359f / 16.0f;
        const float y0o = center_y + sinf(a0) * (radius + 0.035f);
        const float z0o = center_z + cosf(a0) * (radius + 0.035f);
        const float y1o = center_y + sinf(a1) * (radius + 0.035f);
        const float z1o = center_z + cosf(a1) * (radius + 0.035f);
        const float y0i = center_y + sinf(a0) * (radius - 0.012f);
        const float z0i = center_z + cosf(a0) * (radius - 0.012f);
        const float y1i = center_y + sinf(a1) * (radius - 0.012f);
        const float z1i = center_z + cosf(a1) * (radius - 0.012f);
        add_quad(side * x_outer, y0o, z0o,
                 side * x_outer, y1o, z1o,
                 side * x_inner, y1i, z1i,
                 side * x_inner, y0i, z0i,
                 0.018f, 0.11f, 0.42f);
    }
}

static void build_player_car(void)
{
    /* Clean-sheet first-generation NSX body. The main shell is a lofted
       lower monocoque with an independently modeled canopy, front fascia,
       rear fascia, arches and wheels. Front is +Z; rear is -Z. Dimensions
       are 4.405 x 1.810 x 1.170 metres, wheelbase 2.530 metres. */
    static const NsxProfile profile[] =
    {
        {  2.2025f, 0.54f, 0.31f, 0.46f, 0.355f, 0.39f },
        {  2.02f,   0.68f, 0.36f, 0.61f, 0.415f, 0.51f },
        {  1.72f,   0.77f, 0.405f,0.71f, 0.485f, 0.61f },
        {  1.36f,   0.82f, 0.435f,0.76f, 0.535f, 0.67f },
        {  0.98f,   0.84f, 0.445f,0.78f, 0.565f, 0.69f },
        {  0.58f,   0.85f, 0.45f, 0.79f, 0.585f, 0.70f },
        {  0.12f,   0.87f, 0.455f,0.81f, 0.595f, 0.72f },
        { -0.38f,   0.895f,0.455f,0.84f, 0.595f, 0.74f },
        { -0.82f,   0.905f,0.45f, 0.85f, 0.585f, 0.75f },
        { -1.25f,   0.90f, 0.43f, 0.84f, 0.56f, 0.74f },
        { -1.66f,   0.87f, 0.405f,0.81f, 0.525f, 0.70f },
        { -1.98f,   0.77f, 0.37f, 0.71f, 0.475f, 0.61f },
        { -2.2025f, 0.61f, 0.32f, 0.55f, 0.415f, 0.47f }
    };
    enum { PROFILE_RING = 12 };
    const size_t profile_count = sizeof(profile) / sizeof(profile[0]);

    player_shadow_vertex_start = scene_vertex_count;
    for (unsigned ring = 0; ring < 3; ring++)
    {
        const float rx = 0.94f - (float)ring * 0.13f;
        const float rz = 1.98f - (float)ring * 0.23f;
        const float ix = rx - 0.14f;
        const float iz = rz - 0.18f;
        for (unsigned segment = 0; segment < 20; segment++)
        {
            const float a0 = (float)segment * 6.28318530718f / 20.0f;
            const float a1 = (float)(segment + 1u) * 6.28318530718f / 20.0f;
            add_quad(cosf(a0) * rx, 0.012f, sinf(a0) * rz,
                     cosf(a1) * rx, 0.012f, sinf(a1) * rz,
                     cosf(a1) * ix, 0.012f, sinf(a1) * iz,
                     cosf(a0) * ix, 0.012f, sinf(a0) * iz,
                     0.025f + ring * 0.006f,
                     0.035f + ring * 0.006f,
                     0.052f + ring * 0.008f);
        }
    }
    player_shadow_vertex_count = scene_vertex_count - player_shadow_vertex_start;

    player_car_vertex_start = scene_vertex_count;
    player_car_paint_vertex_start = scene_vertex_count;
    use_matcap_uv = true;

    /* Smooth body tub: twelve-point cross sections follow the actual low,
       wide wedge profile and broaden over the rear mid-engine haunches. */
    float previous[PROFILE_RING][3];
    bool have_previous = false;
    for (size_t section = 0; section + 1u < profile_count; section++)
    {
        for (unsigned step = 0; step <= 3; step++)
        {
            if (section > 0 && step == 0)
                continue;
            const float t = (float)step / 3.0f;
            const NsxProfile* p = &profile[section];
            const NsxProfile* q = &profile[section + 1u];
            const float z = nsx_profile_value(p->z, q->z, t);
            const float width = nsx_profile_value(p->half_width, q->half_width, t);
            const float shoulder_y = nsx_profile_value(p->shoulder_y, q->shoulder_y, t);
            const float shoulder_w = nsx_profile_value(p->shoulder_width, q->shoulder_width, t);
            const float deck_y = nsx_profile_value(p->deck_y, q->deck_y, t);
            const float deck_w = nsx_profile_value(p->deck_width, q->deck_width, t);
            const float lower = width * 0.91f;
            float ring[PROFILE_RING][3] =
            {
                { -lower, 0.145f, z },
                { -width, 0.215f, z },
                { -width, shoulder_y, z },
                { -shoulder_w, deck_y - 0.055f, z },
                { -deck_w, deck_y, z },
                { -deck_w * 0.42f, deck_y + 0.025f, z },
                { 0.0f, deck_y + 0.035f, z },
                { deck_w * 0.42f, deck_y + 0.025f, z },
                { deck_w, deck_y, z },
                { shoulder_w, deck_y - 0.055f, z },
                { width, shoulder_y, z },
                { width, 0.215f, z }
            };
            if (have_previous)
            {
                for (unsigned edge = 0; edge < PROFILE_RING - 1u; edge++)
                {
                    const float tone = (edge == 2u || edge == 9u) ? 0.82f :
                                       (edge == 4u || edge == 7u) ? 1.10f : 1.0f;
                    add_quad_points(previous[edge], ring[edge],
                                    ring[edge + 1u], previous[edge + 1u],
                                    0.018f * tone, 0.17f * tone,
                                    0.64f * tone);
                }
                add_quad_points(previous[PROFILE_RING - 1u],
                                ring[PROFILE_RING - 1u], ring[0], previous[0],
                                0.018f, 0.15f, 0.58f);
            }
            memcpy(previous, ring, sizeof(previous));
            have_previous = true;
        }
    }
    player_car_paint_vertex_count =
        scene_vertex_count - player_car_paint_vertex_start;
    use_matcap_uv = false;

    /* Front fascia: low chin, wide central intake, brake ducts and flush
       pop-up headlamp lids on the sloping hood. */
    add_quad(-0.77f, 0.19f, 2.08f, 0.77f, 0.19f, 2.08f,
              0.82f, 0.31f, 2.15f, -0.82f, 0.31f, 2.15f,
             0.025f, 0.032f, 0.045f);
    add_quad(-0.48f, 0.30f, 2.155f, 0.48f, 0.30f, 2.155f,
              0.39f, 0.405f, 2.155f, -0.39f, 0.405f, 2.155f,
             0.008f, 0.018f, 0.028f);
    add_quad(-0.70f, 0.475f, 1.55f, -0.29f, 0.49f, 1.58f,
             -0.29f, 0.505f, 1.91f, -0.70f, 0.49f, 1.88f,
             0.018f, 0.115f, 0.43f);
    add_quad(0.29f, 0.49f, 1.58f, 0.70f, 0.475f, 1.55f,
              0.70f, 0.49f, 1.88f, 0.29f, 0.505f, 1.91f,
             0.018f, 0.115f, 0.43f);
    add_quad(-0.74f, 0.46f, 1.70f, -0.70f, 0.46f, 1.70f,
             -0.70f, 0.50f, 1.91f, -0.74f, 0.50f, 1.91f,
             0.006f, 0.020f, 0.060f);
    add_quad(0.70f, 0.46f, 1.70f, 0.74f, 0.46f, 1.70f,
              0.74f, 0.50f, 1.91f, 0.70f, 0.50f, 1.91f,
             0.006f, 0.020f, 0.060f);
    /* Amber corner lamps and clear front marker lenses. */
    add_quad(-0.82f, 0.39f, 2.12f, -0.75f, 0.39f, 2.12f,
             -0.75f, 0.44f, 2.12f, -0.82f, 0.44f, 2.12f,
             0.95f, 0.36f, 0.055f);
    add_quad(0.75f, 0.39f, 2.12f, 0.82f, 0.39f, 2.12f,
              0.82f, 0.44f, 2.12f, 0.75f, 0.44f, 2.12f,
             0.95f, 0.36f, 0.055f);

    /* The NSX canopy is a separate, low fastback volume, not a box on top
       of the chassis. Its windscreen is swept back; rear glass is steep. */
    add_quad(-0.67f, 0.585f, 0.67f, 0.67f, 0.585f, 0.67f,
              0.545f, 1.105f, 0.075f, -0.545f, 1.105f, 0.075f,
             0.015f, 0.065f, 0.105f);
    add_quad(-0.545f, 1.105f, 0.075f, 0.545f, 1.105f, 0.075f,
              0.545f, 1.165f, -0.57f, -0.545f, 1.165f, -0.57f,
             0.015f, 0.075f, 0.17f);
    add_quad(-0.545f, 1.165f, -0.57f, 0.545f, 1.165f, -0.57f,
              0.68f, 0.59f, -1.20f, -0.68f, 0.59f, -1.20f,
             0.012f, 0.055f, 0.095f);

    /* Side glazing, B-pillars and quarter glass are separate surfaces. */
    player_car_glass_vertex_start = scene_vertex_count;
    use_matcap_uv = true;
    add_quad(-0.69f, 0.61f, 0.60f, -0.55f, 1.08f, 0.10f,
             -0.55f, 1.12f, -0.50f, -0.72f, 0.64f, -0.64f,
             0.025f, 0.12f, 0.19f);
    add_quad(0.69f, 0.61f, 0.60f, 0.72f, 0.64f, -0.64f,
              0.55f, 1.12f, -0.50f, 0.55f, 1.08f, 0.10f,
             0.025f, 0.12f, 0.19f);
    add_quad(-0.72f, 0.64f, -0.64f, -0.55f, 1.12f, -0.50f,
             -0.64f, 0.84f, -1.06f, -0.82f, 0.61f, -1.06f,
             0.018f, 0.085f, 0.14f);
    add_quad(0.72f, 0.64f, -0.64f, 0.82f, 0.61f, -1.06f,
              0.64f, 0.84f, -1.06f, 0.55f, 1.12f, -0.50f,
             0.018f, 0.085f, 0.14f);
    player_car_glass_vertex_count =
        scene_vertex_count - player_car_glass_vertex_start;
    use_matcap_uv = false;

    /* Remaining body-colored structure and distinctive NSX side details. */
    add_quad(-0.69f, 0.585f, 0.67f, -0.58f, 1.10f, 0.075f,
             -0.545f, 1.165f, -0.57f, -0.69f, 0.60f, -0.63f,
             0.018f, 0.14f, 0.53f);
    add_quad(0.69f, 0.585f, 0.67f, 0.69f, 0.60f, -0.63f,
              0.545f, 1.165f, -0.57f, 0.58f, 1.10f, 0.075f,
             0.018f, 0.14f, 0.53f);
    /* Distinctive side intake recesses behind the doors. */
    add_quad(-0.908f, 0.31f, -0.48f, -0.908f, 0.54f, -0.48f,
             -0.908f, 0.54f, -1.03f, -0.908f, 0.31f, -1.03f,
             0.012f, 0.020f, 0.032f);
    add_quad(0.908f, 0.31f, -1.03f, 0.908f, 0.54f, -1.03f,
              0.908f, 0.54f, -0.48f, 0.908f, 0.31f, -0.48f,
             0.012f, 0.020f, 0.032f);
    add_quad(-0.915f, 0.35f, -0.53f, -0.915f, 0.38f, -0.53f,
             -0.915f, 0.47f, -0.96f, -0.915f, 0.45f, -0.96f,
             0.075f, 0.095f, 0.13f);
    add_quad(0.915f, 0.35f, -0.53f, 0.915f, 0.45f, -0.96f,
              0.915f, 0.47f, -0.96f, 0.915f, 0.38f, -0.53f,
             0.075f, 0.095f, 0.13f);

    /* Door seam and flush handles. */
    add_quad(-0.907f, 0.29f, 0.25f, -0.907f, 0.51f, 0.25f,
             -0.907f, 0.50f, -0.36f, -0.907f, 0.29f, -0.36f,
             0.006f, 0.025f, 0.11f);
    add_quad(0.907f, 0.29f, -0.36f, 0.907f, 0.50f, -0.36f,
              0.907f, 0.51f, 0.25f, 0.907f, 0.29f, 0.25f,
             0.006f, 0.025f, 0.11f);
    add_quad(-0.914f, 0.53f, -0.12f, -0.914f, 0.56f, -0.12f,
             -0.914f, 0.56f, -0.30f, -0.914f, 0.53f, -0.30f,
             0.28f, 0.34f, 0.46f);
    add_quad(0.914f, 0.53f, -0.30f, 0.914f, 0.56f, -0.30f,
              0.914f, 0.56f, -0.12f, 0.914f, 0.53f, -0.12f,
             0.28f, 0.34f, 0.46f);

    /* Rear fascia: wide wraparound tail lamps, center plate, diffuser,
       exhaust outlets and the characteristic shallow deck lip. */
    add_quad(-0.65f, 0.36f, -2.195f, 0.65f, 0.36f, -2.195f,
              0.65f, 0.50f, -2.195f, -0.65f, 0.50f, -2.195f,
             0.035f, 0.018f, 0.026f);
    add_quad(-0.64f, 0.38f, -2.207f, -0.27f, 0.38f, -2.207f,
             -0.27f, 0.48f, -2.207f, -0.64f, 0.48f, -2.207f,
             0.86f, 0.025f, 0.035f);
    add_quad(0.27f, 0.38f, -2.207f, 0.64f, 0.38f, -2.207f,
              0.64f, 0.48f, -2.207f, 0.27f, 0.48f, -2.207f,
             0.86f, 0.025f, 0.035f);
    add_quad(-0.13f, 0.23f, -2.205f, 0.13f, 0.23f, -2.205f,
              0.13f, 0.32f, -2.205f, -0.13f, 0.32f, -2.205f,
             0.72f, 0.78f, 0.72f);
    add_quad(-0.72f, 0.16f, -2.12f, 0.72f, 0.16f, -2.12f,
              0.72f, 0.28f, -2.16f, -0.72f, 0.28f, -2.16f,
             0.025f, 0.030f, 0.040f);
    add_quad(-0.57f, 0.12f, -2.18f, -0.42f, 0.12f, -2.18f,
             -0.42f, 0.23f, -2.18f, -0.57f, 0.23f, -2.18f,
             0.17f, 0.18f, 0.20f);
    add_quad(0.42f, 0.12f, -2.18f, 0.57f, 0.12f, -2.18f,
              0.57f, 0.23f, -2.18f, 0.42f, 0.23f, -2.18f,
             0.17f, 0.18f, 0.20f);

    /* Five-spoke forged alloy wheels use the factory staggered 15/16-inch
       tire diameters and correct 2.530m axle spacing. */
    add_wheel(-0.755f, 1.265f, 0.294f, 0.294f);
    add_wheel( 0.755f, 1.265f, 0.294f, 0.294f);
    add_wheel(-0.765f, -1.265f, 0.317f, 0.317f);
    add_wheel( 0.765f, -1.265f, 0.317f, 0.317f);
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
            pose.right[0] * local->position[0] * 0.92f +
            pose.forward[0] * body_longitudinal;
        world->position[1] = pose.position[1] + local->position[1];
        world->position[2] = pose.position[2] +
            pose.right[2] * local->position[0] * 0.92f +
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
    effect_phase += 0.09f + speed_ratio * 0.34f;

    /* Camera-facing overlay plane: subtle vignette is always present and
       the speed streaks fade in progressively with velocity. */
    const float fov = C3D_AngleFromDegrees(54.0f + speed_ratio * 6.0f);
    const float distance = 1.35f;
    const float half_height = distance * tanf(fov * 0.5f);
    const float half_width = half_height * (400.0f / 240.0f);
    const float camera[3] =
    {
        pose->position[0] - pose->forward[0] * 8.4f,
        pose->position[1] + 2.8f,
        pose->position[2] - pose->forward[2] * 8.4f
    };

    /* Four dark translucent bands form a restrained lens vignette. */
    const float band_x = half_width * 0.13f;
    const float band_y = half_height * 0.13f;
    float a[3], b[3], c[3], d[3];
    effect_point(camera, pose->right, pose->forward,
                 -half_width, -half_height, distance, a);
    effect_point(camera, pose->right, pose->forward,
                 -half_width + band_x, -half_height, distance, b);
    effect_point(camera, pose->right, pose->forward,
                 -half_width + band_x, half_height, distance, c);
    effect_point(camera, pose->right, pose->forward,
                 -half_width, half_height, distance, d);
    effect_add_quad(a, b, c, d, 0.025f, 0.035f, 0.055f, 0.16f);
    effect_point(camera, pose->right, pose->forward,
                 half_width - band_x, -half_height, distance, a);
    effect_point(camera, pose->right, pose->forward,
                 half_width, -half_height, distance, b);
    effect_point(camera, pose->right, pose->forward,
                 half_width, half_height, distance, c);
    effect_point(camera, pose->right, pose->forward,
                 half_width - band_x, half_height, distance, d);
    effect_add_quad(a, b, c, d, 0.025f, 0.035f, 0.055f, 0.16f);
    effect_point(camera, pose->right, pose->forward,
                 -half_width, -half_height, distance, a);
    effect_point(camera, pose->right, pose->forward,
                 half_width, -half_height, distance, b);
    effect_point(camera, pose->right, pose->forward,
                 half_width, -half_height + band_y, distance, c);
    effect_point(camera, pose->right, pose->forward,
                 -half_width, -half_height + band_y, distance, d);
    effect_add_quad(a, b, c, d, 0.025f, 0.035f, 0.055f, 0.12f);
    effect_point(camera, pose->right, pose->forward,
                 -half_width, half_height - band_y, distance, a);
    effect_point(camera, pose->right, pose->forward,
                 half_width, half_height - band_y, distance, b);
    effect_point(camera, pose->right, pose->forward,
                 half_width, half_height, distance, c);
    effect_point(camera, pose->right, pose->forward,
                 -half_width, half_height, distance, d);
    effect_add_quad(a, b, c, d, 0.025f, 0.035f, 0.055f, 0.12f);

    /* Screen-edge streaks appear above 22% throttle speed. */
    if (speed_ratio > 0.22f)
    {
        for (unsigned i = 0; i < 4; i++)
        {
            const float y = -half_height * 0.72f +
                            (float)i * half_height * 0.48f;
            const float length = half_width * (0.10f + speed_ratio * 0.13f);
            const float width = 0.009f + speed_ratio * 0.006f;
            for (unsigned side = 0; side < 2; side++)
            {
                const float sign = side == 0 ? -1.0f : 1.0f;
                const float edge_x = sign * half_width * 0.94f;
                const float inner_x = edge_x - sign * length;
                effect_point(camera, pose->right, pose->forward,
                             edge_x, y, distance, a);
                effect_point(camera, pose->right, pose->forward,
                             inner_x, y + width, distance, b);
                effect_point(camera, pose->right, pose->forward,
                             inner_x, y + width * 2.0f, distance, c);
                effect_point(camera, pose->right, pose->forward,
                             edge_x, y + width, distance, d);
                effect_add_quad(a, b, c, d, 0.60f, 0.83f, 1.0f,
                                0.10f + speed_ratio * 0.18f);
            }
        }
    }

    /* Small tire smoke/dust sprites appear only under hard cornering or
       when the car reaches the track edge; they are not permanent exhaust. */
    const bool drifting = fabsf(vehicle->steering) > 0.62f &&
                          vehicle->speed > 17.0f;
    const bool offroad = fabsf(vehicle->lateral_offset) >
                         track_get_road_width() * 0.5f - 0.28f;
    const bool scraping = fabsf(vehicle->lateral_offset) >
                          track_get_road_width() * 0.5f - 0.06f;

    for (unsigned wheel = 0; wheel < 2; wheel++)
    {
        const float side = wheel == 0 ? -0.72f : 0.72f;
        const float wobble = sinf(effect_phase + (float)wheel * 1.7f);
        const float forward = -2.12f - speed_ratio * 0.20f;
        const float center[3] =
        {
            pose->position[0] + pose->right[0] * (vehicle->lateral_offset + side) +
                pose->forward[0] * forward,
            pose->position[1] + 0.30f + fabsf(wobble) * 0.12f,
            pose->position[2] + pose->right[2] * (vehicle->lateral_offset + side) +
                pose->forward[2] * forward
        };
        const float size = offroad ? 0.30f : 0.22f;
        float a[3], b[3], c[3], d[3];
        effect_point(center, pose->right, pose->forward, -size, -size * 0.55f, 0.0f, a);
        effect_point(center, pose->right, pose->forward, size, -size * 0.55f, 0.0f, b);
        effect_point(center, pose->right, pose->forward, size, size * 0.55f, 0.0f, c);
        effect_point(center, pose->right, pose->forward, -size, size * 0.55f, 0.0f, d);
        if (offroad)
            effect_add_quad(a, b, c, d, 0.74f, 0.61f, 0.39f, 0.38f);
        else if (drifting)
            effect_add_quad(a, b, c, d, 0.72f, 0.77f, 0.82f, 0.25f);

        if (scraping)
        {
            const float spark_size = 0.10f;
            effect_point(center, pose->right, pose->forward, -spark_size, -0.05f, 0.10f, a);
            effect_point(center, pose->right, pose->forward, spark_size, -0.05f, 0.10f, b);
            effect_point(center, pose->right, pose->forward, spark_size * 0.55f, 0.10f, 0.10f, c);
            effect_point(center, pose->right, pose->forward, -spark_size * 0.55f, 0.10f, 0.10f, d);
            effect_add_quad(a, b, c, d, 1.0f, 0.63f, 0.20f, 0.92f);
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
    C3D_DepthMap(false, -10.0f, 0.0f);
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    C3D_FogGasMode(GPU_FOG, GPU_PLAIN_DENSITY, true);
    C3D_FogColor(0x00D8B068);
    C3D_FogLutBind(&scene_fog_lut);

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
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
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
    FogLut_Exp(&scene_fog_lut, 0.0105f, 1.0f, 0.1f, 160.0f);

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
            const float u = ((float)x - 31.5f) / 31.5f;
            const float v = ((float)y - 31.5f) / 31.5f;
            const float radius = sqrtf(u * u + v * v);
            const float highlight = expf(-((u + 0.34f) * (u + 0.34f) * 17.0f +
                                           (v - 0.38f) * (v - 0.38f) * 27.0f));
            const float horizon = 1.0f - fminf(1.0f, fmaxf(0.0f, (v + 0.08f) * 1.8f));
            const float edge = 1.0f - fminf(0.52f, radius * 0.30f);
            float red = (0.16f + horizon * 0.34f + highlight * 0.62f) * edge;
            float green = (0.27f + horizon * 0.42f + highlight * 0.58f) * edge;
            float blue = (0.43f + horizon * 0.44f + highlight * 0.48f) * edge;
            if (radius > 1.0f)
            {
                red *= 0.62f;
                green *= 0.62f;
                blue *= 0.62f;
            }
            const unsigned r = (unsigned)(fminf(1.0f, red) * 255.0f);
            const unsigned g = (unsigned)(fminf(1.0f, green) * 255.0f);
            const unsigned b = (unsigned)(fminf(1.0f, blue) * 255.0f);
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
