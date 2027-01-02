#include <3ds.h>
#include <citro3d.h>
#include <math.h>
#include <string.h>

#include "render.h"
#include "render_visibility.h"
#include "diagnostics.h"
#include "camera.h"
#include "track.h"
#include "vehicle.h"
#include "vehicle_models.h"
#include "npc.h"
#include "environment.h"
#include "environment_state.h"
#include "vshader_shbin.h"
#include "road_shbin.h"
#include "shadow_shbin.h"
#include "input.h"
#include "../assets/source/vehicles/nsx/nsx_model.h"
#include "../assets/source/vehicles/nsx/nsx_lod.h"

#define CLEAR_COLOR 0x68B0D8FF
#define MAX_SCENE_VERTICES 81920
#define MAX_EFFECT_VERTICES 128
#define ROAD_LIGHTMAP_WIDTH 256u
#define ROAD_LIGHTMAP_HEIGHT 256u
#define SHADOW_MAP_SIZE 256u
#define SHADOW_MAP_HALF_WIDTH 34.0f
#define SHADOW_MAP_HALF_LENGTH 62.0f
#define SHADOW_MAP_NEAR 0.1f
#define SHADOW_MAP_FAR 150.0f
#define SHADOW_MAP_BIAS 0.0015f
#define SHADOW_CAR_RANGE 78.0f
#define STATIC_SHADOW_WIDTH 512u
#define STATIC_SHADOW_HEIGHT 512u
#define STATIC_SHADOW_BIAS 0.00025f
#define STATIC_SHADOW_LIGHT_DIR_X -0.36f
#define STATIC_SHADOW_LIGHT_DIR_Y 0.86f
#define STATIC_SHADOW_LIGHT_DIR_Z 0.36f
#define NPC_LOD_ENTER_DISTANCE 105.0f
#define NPC_LOD_EXIT_DISTANCE 85.0f
#define NPC_SHADOW_SEGMENTS 24u
#define NSX_CLEARCOAT_STRENGTH 0.08f
#define NSX_CLEARCOAT_POWER 6.0f
#define NSX_CLEARCOAT_HALF_Y 0.8f
#define NSX_CLEARCOAT_HALF_Z -0.6f

/* A small chase-camera-biased clearcoat highlight is baked into car vertex
   colours at initialization; it adds no per-frame shader or GPU pass. */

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

typedef struct
{
    float position[3];
    float color[4];
    float texcoord[2];
    float normal[3];
} RoadVertex;

static RenderStats render_stats;

#define RENDER_DRAW_ARRAYS(primitive, first, count) do { \
    const int render_count_ = (int)(count); \
    render_stats.draw_calls++; \
    render_stats.triangles += (uint32_t)(render_count_ / 3); \
    C3D_DrawArrays((primitive), (first), render_count_); \
} while (0)

#define RENDER_DRAW_ELEMENTS(primitive, count, format, indices) do { \
    const int render_count_ = (int)(count); \
    render_stats.draw_calls++; \
    render_stats.triangles += (uint32_t)(render_count_ / 3); \
    C3D_DrawElements((primitive), render_count_, (format), (indices)); \
} while (0)

static RenderVertex scene_vertices[MAX_SCENE_VERTICES];
static size_t scene_vertex_count = 0;
static size_t player_car_vertex_start = 0;
static size_t player_car_vertex_count = 0;
static uint8_t player_car_vertex_part[NSX_VERTEX_COUNT];
static uint8_t player_lod_vertex_part[NSX_LOD_VERTEX_COUNT];
static uint8_t npc_vertex_part[NSX_VERTEX_COUNT];
static RenderVertex player_local_vertices[NSX_VERTEX_COUNT];
static RenderVertex player_lod_local_vertices[NSX_LOD_VERTEX_COUNT];
static const VehicleModelMesh* player_car_mesh = NULL;
static uint16_t* player_car_index_buffer = NULL;
static uint16_t* player_car_lod_index_buffer = NULL;
static size_t player_car_index_count = 0u;
static size_t player_car_lod_index_count = 0u;
static size_t player_car_lod_vertex_count = 0u;
static uint16_t* nsx_index_buffer = NULL;
static RenderVertex npc_local_vertices[NPC_TRAFFIC_COLOR_COUNT][NSX_VERTEX_COUNT];
static RenderVertex npc_lod_local_vertices[NPC_TRAFFIC_COLOR_COUNT][NSX_LOD_VERTEX_COUNT];
static uint8_t npc_lod_vertex_part[NSX_LOD_VERTEX_COUNT];
static bool npc_lod_active[NPC_OPPONENT_COUNT];
static bool npc_render_buffers_initialized = false;
static bool player_vertex_attributes_dirty = true;
static float npc_shadow_ring_cos[NPC_SHADOW_SEGMENTS];
static float npc_shadow_ring_sin[NPC_SHADOW_SEGMENTS];
static float nsx_pod_down_cos = 1.0f;
static float nsx_pod_down_sin = 0.0f;
static float player_car_pod_down_cos = 1.0f;
static float player_car_pod_down_sin = 0.0f;
static bool cached_render_trig_ready = false;
static const VehicleModelMesh nsx_vehicle_mesh =
{
    nsx_vertices, NSX_VERTEX_COUNT,
    nsx_indices, NSX_INDEX_COUNT,
    nsx_parts, NSX_PART_COUNT,
    nsx_lod_vertices, NSX_LOD_VERTEX_COUNT,
    nsx_lod_indices, NSX_LOD_INDEX_COUNT,
    nsx_lod_parts, NSX_PART_COUNT,
    NSX_WHEEL_RADIUS, NSX_POD_DOWN_RAD
};

static const VehicleModelMesh* get_player_vehicle_mesh(void)
{
    const VehicleModelId model_id = vehicle_get_selected_model();
    if (model_id == VEHICLE_MODEL_NSX)
        return &nsx_vehicle_mesh;

    const VehicleModelMesh* mesh = vehicle_model_get_mesh(model_id);
    return mesh != NULL ? mesh : &nsx_vehicle_mesh;
}

/* One track pose per opponent is shared by the car and contact-shadow updates. */
static TrackPose npc_render_poses[NPC_OPPONENT_COUNT];
static bool npc_render_pose_valid[NPC_OPPONENT_COUNT];
static RenderVertex* npc_vertex_buffer = NULL;
static RenderVertex* npc_lod_vertex_buffer = NULL;
static RenderVertex* player_shadow_lod_buffer = NULL;
static uint16_t* nsx_lod_index_buffer = NULL;
static RenderVertex* npc_shadow_buffer = NULL;
static size_t npc_shadow_vertex_count = 0;
static bool headlights_on = false;
static NpcColor player_car_color = NPC_COLOR_RED;
static size_t player_shadow_vertex_start = 0;
static size_t player_shadow_vertex_count = 0;
static RoadVertex* track_vertex_buffer = NULL;
static size_t track_vertex_count = 0;
static RenderVertex* environment_vertex_buffer = NULL;
static size_t environment_vertex_count = 0;
static C3D_Tex asphalt_texture;
static bool asphalt_texture_ready = false;
static C3D_Tex asphalt_normal_texture;
static bool asphalt_normal_texture_ready = false;
static C3D_Tex shadow_texture;
static bool shadow_texture_ready = false;
static C3D_RenderTarget* shadow_target = NULL;
static C3D_Mtx shadow_view_projection;
static bool shadow_map_ready = false;
static C3D_Tex static_shadow_texture;
static bool static_shadow_texture_ready = false;

static DVLB_s* road_vertex_shader = NULL;
static shaderProgram_s road_shader_program;
static bool road_shader_ready = false;
static int road_projection_location = -1;
static int road_model_view_location = -1;
static int road_shadow_matrix_location = -1;
static C3D_AttrInfo road_attributes;
static C3D_LightEnv road_light_env;
static C3D_Light road_light;
static C3D_LightLut road_phong_lut;
static bool road_light_ready = false;

static DVLB_s* shadow_vertex_shader = NULL;
static shaderProgram_s shadow_shader_program;
static bool shadow_shader_ready = false;
static int shadow_projection_location = -1;

static DVLB_s* vertex_shader = NULL;
static shaderProgram_s shader_program;
static C3D_RenderTarget* target_left = NULL;
static C3D_RenderTarget* target_right = NULL;
static RenderVertex* vertex_buffer = NULL;
static RenderVertex* sky_buffer = NULL;
static float sky_day_colors[12][3];
static const uint8_t sky_band[12] = {
    0u, 1u, 1u, 0u, 1u, 0u,
    1u, 2u, 2u, 1u, 2u, 1u
};
static RenderVertex* effect_buffer = NULL;
static size_t effect_vertex_count = 0;
static float effect_phase = 0.0f;
static C3D_AttrInfo render_attributes;
static C3D_BufInfo render_buffers;
static int projection_location = -1;
static int model_view_location = -1;
static bool citro3d_ready = false;
static bool shader_ready = false;

typedef struct
{
    float right[3];
    float up[3];
    float forward[3];
    float scale_u;
    float bias_u;
    float scale_v;
    float bias_v;
    float scale_depth;
    float bias_depth;
    bool ready;
} StaticShadowProjection;

static StaticShadowProjection static_shadow_projection;

static void initialize_cached_render_trig(void)
{
    if (cached_render_trig_ready)
        return;

    const float full_turn = 6.28318530718f;
    for (unsigned segment = 0; segment < NPC_SHADOW_SEGMENTS; segment++)
    {
        const float angle = (float)segment * full_turn /
                            (float)NPC_SHADOW_SEGMENTS;
        npc_shadow_ring_cos[segment] = cosf(angle);
        npc_shadow_ring_sin[segment] = sinf(angle);
    }

    nsx_pod_down_cos = cosf(NSX_POD_DOWN_RAD);
    nsx_pod_down_sin = sinf(NSX_POD_DOWN_RAD);
    cached_render_trig_ready = true;
}

static float static_shadow_dot3(const float a[3], const float b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void static_shadow_normalize3(float vector[3])
{
    const float length = sqrtf(static_shadow_dot3(vector, vector));
    if (length > 0.0001f)
    {
        vector[0] /= length;
        vector[1] /= length;
        vector[2] /= length;
    }
}

static unsigned static_shadow_morton_index(unsigned x, unsigned y)
{
    const unsigned morton =
        (x & 1u) | ((y & 1u) << 1) |
        ((x & 2u) << 1) | ((y & 2u) << 2) |
        ((x & 4u) << 2) | ((y & 4u) << 3);
    const unsigned block =
        (y >> 3) * (STATIC_SHADOW_WIDTH / 8u) + (x >> 3);
    return block * 64u + morton;
}

/* PICA200 shadow textures store 24-bit depth in RGB and shadow strength in A. */
static u32 pack_static_shadow_pixel(float depth, float strength)
{
    depth = fminf(fmaxf(depth, 0.0f), 1.0f);
    strength = fminf(fmaxf(strength, 0.0f), 1.0f);
    const u32 depth24 = (u32)(depth * 16777215.0f + 0.5f);
    const u32 alpha = (u32)(strength * 255.0f + 0.5f);
    return (alpha << 24) |
           ((depth24 & 0xFFu) << 16) |
           (depth24 & 0xFF00u) |
           ((depth24 & 0xFF0000u) >> 16);
}

static void unpack_static_shadow_pixel(u32 packed, float* depth, float* strength)
{
    const u32 depth24 =
        ((packed & 0xFFu) << 16) |
        (packed & 0xFF00u) |
        ((packed >> 16) & 0xFFu);
    if (depth != NULL)
        *depth = (float)depth24 / 16777215.0f;
    if (strength != NULL)
        *strength = (float)((packed >> 24) & 0xFFu) / 255.0f;
}

static void project_static_shadow(const float position[3],
                           float* out_u, float* out_v, float* out_depth)
{
    const float raw_u = static_shadow_dot3(position, static_shadow_projection.right);
    const float raw_v = static_shadow_dot3(position, static_shadow_projection.up);
    const float raw_depth = static_shadow_dot3(position, static_shadow_projection.forward);
    if (out_u != NULL)
        *out_u = raw_u * static_shadow_projection.scale_u +
                 static_shadow_projection.bias_u;
    if (out_v != NULL)
        *out_v = raw_v * static_shadow_projection.scale_v +
                 static_shadow_projection.bias_v;
    if (out_depth != NULL)
        *out_depth = raw_depth * static_shadow_projection.scale_depth +
                     static_shadow_projection.bias_depth;
}

static float sample_static_shadow_strength(const float position[3])
{
    if (!static_shadow_projection.ready)
        return 0.0f;

    float u = 0.0f, v = 0.0f, depth = 0.0f;
    project_static_shadow(position, &u, &v, &depth);
    if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f)
        return 0.0f;

    const float fx = u * (float)(STATIC_SHADOW_WIDTH - 1u);
    const float fy = v * (float)(STATIC_SHADOW_HEIGHT - 1u);
    const unsigned x0 = (unsigned)fx;
    const unsigned y0 = (unsigned)fy;
    const unsigned x1 = x0 + 1u < STATIC_SHADOW_WIDTH ? x0 + 1u : x0;
    const unsigned y1 = y0 + 1u < STATIC_SHADOW_HEIGHT ? y0 + 1u : y0;
    const float tx = fx - (float)x0;
    const float ty = fy - (float)y0;
    const u32* pixels = (const u32*)static_shadow_texture.data;
    const unsigned xs[4] = { x0, x1, x0, x1 };
    const unsigned ys[4] = { y0, y0, y1, y1 };
    const float weights[4] =
    {
        (1.0f - tx) * (1.0f - ty),
        tx * (1.0f - ty),
        (1.0f - tx) * ty,
        tx * ty
    };

    float shadow = 0.0f;
    for (unsigned i = 0; i < 4u; i++)
    {
        float stored_depth = 1.0f;
        float strength = 0.0f;
        unpack_static_shadow_pixel(
            pixels[static_shadow_morton_index(xs[i], ys[i])],
            &stored_depth, &strength);
        if (depth > stored_depth + STATIC_SHADOW_BIAS)
            shadow += strength * weights[i];
    }
    return fminf(fmaxf(shadow, 0.0f), 0.35f);
}

static bool build_static_scene_shadow_map(const TrackVertex* track_mesh,
                                   size_t track_vertex_count,
                                   const EnvironmentVertex* environment_mesh,
                                   size_t environment_vertex_count)
{
    static_shadow_projection.ready = false;
    if (track_mesh == NULL || track_vertex_count == 0u ||
        environment_mesh == NULL || environment_vertex_count == 0u)
        return false;

    size_t caster_count = 0u;
    const EnvironmentShadowCaster* casters =
        environment_get_shadow_casters(&caster_count);

    const float light_to_scene[3] =
    {
        -STATIC_SHADOW_LIGHT_DIR_X, -STATIC_SHADOW_LIGHT_DIR_Y, -STATIC_SHADOW_LIGHT_DIR_Z
    };
    const float world_up[3] = { 0.0f, 1.0f, 0.0f };
    static_shadow_projection.forward[0] = light_to_scene[0];
    static_shadow_projection.forward[1] = light_to_scene[1];
    static_shadow_projection.forward[2] = light_to_scene[2];
    static_shadow_normalize3(static_shadow_projection.forward);

    static_shadow_projection.right[0] =
        world_up[1] * static_shadow_projection.forward[2] -
        world_up[2] * static_shadow_projection.forward[1];
    static_shadow_projection.right[1] =
        world_up[2] * static_shadow_projection.forward[0] -
        world_up[0] * static_shadow_projection.forward[2];
    static_shadow_projection.right[2] =
        world_up[0] * static_shadow_projection.forward[1] -
        world_up[1] * static_shadow_projection.forward[0];
    static_shadow_normalize3(static_shadow_projection.right);

    static_shadow_projection.up[0] =
        static_shadow_projection.forward[1] *
            static_shadow_projection.right[2] -
        static_shadow_projection.forward[2] *
            static_shadow_projection.right[1];
    static_shadow_projection.up[1] =
        static_shadow_projection.forward[2] *
            static_shadow_projection.right[0] -
        static_shadow_projection.forward[0] *
            static_shadow_projection.right[2];
    static_shadow_projection.up[2] =
        static_shadow_projection.forward[0] *
            static_shadow_projection.right[1] -
        static_shadow_projection.forward[1] *
            static_shadow_projection.right[0];
    static_shadow_normalize3(static_shadow_projection.up);

    const float* first_position = environment_mesh[0].position;
    float min_u = static_shadow_dot3(first_position, static_shadow_projection.right);
    float max_u = min_u;
    float min_v = static_shadow_dot3(first_position, static_shadow_projection.up);
    float max_v = min_v;
    float min_depth = static_shadow_dot3(first_position, static_shadow_projection.forward);
    float max_depth = min_depth;

#define EXPAND_SHADOW_BOUNDS(position_) do { \
    const float shadow_u_ = static_shadow_dot3((position_), static_shadow_projection.right); \
    const float shadow_v_ = static_shadow_dot3((position_), static_shadow_projection.up); \
    const float shadow_d_ = static_shadow_dot3((position_), static_shadow_projection.forward); \
    min_u = fminf(min_u, shadow_u_); max_u = fmaxf(max_u, shadow_u_); \
    min_v = fminf(min_v, shadow_v_); max_v = fmaxf(max_v, shadow_v_); \
    min_depth = fminf(min_depth, shadow_d_); \
    max_depth = fmaxf(max_depth, shadow_d_); \
} while (0)

    for (size_t i = 0; i < environment_vertex_count; i++)
        EXPAND_SHADOW_BOUNDS(environment_mesh[i].position);
    for (size_t i = 0; i < track_vertex_count; i++)
        EXPAND_SHADOW_BOUNDS(track_mesh[i].position);

    float maximum_caster_radius = 0.0f;
    for (size_t i = 0; casters != NULL && i < caster_count; i++)
    {
        float top[3] =
        {
            casters[i].position[0],
            casters[i].position[1] + casters[i].height,
            casters[i].position[2]
        };
        EXPAND_SHADOW_BOUNDS(top);
        maximum_caster_radius = fmaxf(maximum_caster_radius,
            casters[i].radius + casters[i].height * 0.05f);
    }
#undef EXPAND_SHADOW_BOUNDS

    const float uv_padding = maximum_caster_radius + 12.0f;
    min_u -= uv_padding;
    max_u += uv_padding;
    min_v -= uv_padding;
    max_v += uv_padding;
    const float depth_padding =
        fmaxf((max_depth - min_depth) * 0.02f, 2.0f);
    min_depth -= depth_padding;
    max_depth += depth_padding;

    const float range_u = fmaxf(max_u - min_u, 1.0f);
    const float range_v = fmaxf(max_v - min_v, 1.0f);
    const float range_depth = fmaxf(max_depth - min_depth, 1.0f);
    static_shadow_projection.scale_u = 1.0f / range_u;
    static_shadow_projection.bias_u = -min_u / range_u;
    static_shadow_projection.scale_v = 1.0f / range_v;
    static_shadow_projection.bias_v = -min_v / range_v;
    static_shadow_projection.scale_depth = 1.0f / range_depth;
    static_shadow_projection.bias_depth = -min_depth / range_depth;

    if (!C3D_TexInitWithParams(&static_shadow_texture, NULL,
            (C3D_TexInitParams){
                STATIC_SHADOW_WIDTH, STATIC_SHADOW_HEIGHT, 0,
                GPU_RGBA8, GPU_TEX_SHADOW_2D, false
            }))
        return false;
    static_shadow_texture_ready = true;
    if (static_shadow_texture.data == NULL)
        return false;
    C3D_TexSetFilter(&static_shadow_texture, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&static_shadow_texture,
                   GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);

    u32* pixels = (u32*)static_shadow_texture.data;
    const size_t pixel_count =
        (size_t)STATIC_SHADOW_WIDTH * (size_t)STATIC_SHADOW_HEIGHT;
    const u32 clear_pixel = pack_static_shadow_pixel(1.0f, 0.0f);
    for (size_t i = 0; i < pixel_count; i++)
        pixels[i] = clear_pixel;

    for (size_t i = 0; casters != NULL && i < caster_count; i++)
    {
        const EnvironmentShadowCaster* caster = &casters[i];
        float top[3] =
        {
            caster->position[0],
            caster->position[1] + caster->height,
            caster->position[2]
        };
        float u = 0.0f, v = 0.0f, depth = 0.0f;
        project_static_shadow(top, &u, &v, &depth);
        if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f)
            continue;

        const float radius = caster->radius + caster->height * 0.05f;
        int radius_x = (int)(radius * static_shadow_projection.scale_u *
                             (float)(STATIC_SHADOW_WIDTH - 1u) + 0.5f);
        int radius_y = (int)(radius * static_shadow_projection.scale_v *
                             (float)(STATIC_SHADOW_HEIGHT - 1u) + 0.5f);
        if (radius_x < 1) radius_x = 1;
        if (radius_y < 1) radius_y = 1;
        if (radius_x > (int)STATIC_SHADOW_WIDTH / 3)
            radius_x = (int)STATIC_SHADOW_WIDTH / 3;
        if (radius_y > (int)STATIC_SHADOW_HEIGHT / 3)
            radius_y = (int)STATIC_SHADOW_HEIGHT / 3;

        const int center_x =
            (int)(u * (float)(STATIC_SHADOW_WIDTH - 1u) + 0.5f);
        const int center_y =
            (int)(v * (float)(STATIC_SHADOW_HEIGHT - 1u) + 0.5f);
        const float caster_depth = fminf(fmaxf(depth, 0.0f), 1.0f);
        /* The footprint radii are constant for this caster. Reuse their
           reciprocals instead of dividing for every covered shadow texel. */
        const float inverse_radius_x = 1.0f / (float)radius_x;
        const float inverse_radius_y = 1.0f / (float)radius_y;

        for (int dy = -radius_y; dy <= radius_y; dy++)
        {
            const int y = center_y + dy;
            if (y < 0 || y >= (int)STATIC_SHADOW_HEIGHT)
                continue;
            for (int dx = -radius_x; dx <= radius_x; dx++)
            {
                const int x = center_x + dx;
                if (x < 0 || x >= (int)STATIC_SHADOW_WIDTH)
                    continue;
                const float nx = (float)dx * inverse_radius_x;
                const float ny = (float)dy * inverse_radius_y;
                const float radius_sq = nx * nx + ny * ny;
                if (radius_sq >= 1.0f)
                    continue;

                const float falloff = 1.0f - radius_sq;
                const float strength = caster->strength *
                                       falloff * falloff;
                if (strength < 0.01f)
                    continue;

                const size_t pixel_index = static_shadow_morton_index(
                    (unsigned)x, (unsigned)y);
                float old_depth = 1.0f;
                float old_strength = 0.0f;
                unpack_static_shadow_pixel(pixels[pixel_index],
                                    &old_depth, &old_strength);
                if (caster_depth < old_depth - 0.00001f)
                {
                    pixels[pixel_index] =
                        pack_static_shadow_pixel(caster_depth, strength);
                }
                else if (fabsf(caster_depth - old_depth) < 0.01f &&
                         strength > old_strength)
                {
                    pixels[pixel_index] =
                        pack_static_shadow_pixel(old_depth, strength);
                }
            }
        }
    }

    C3D_TexFlush(&static_shadow_texture);
    static_shadow_projection.ready = true;
    return true;
}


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
    vertex->texcoord[0] = x * 0.75f + 0.5f;
    vertex->texcoord[1] = z * 0.35f;
}

static float pow3_nonnegative(float value)
{
    const float squared = value * value;
    return squared * value;
}

static float pow6_nonnegative(float value)
{
    const float squared = value * value;
    return squared * squared * squared;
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
    /* Warm key light, cool sky fill, and a restrained blue rim on
       grazing surfaces are baked once into the vertex colors. */
    const float intensity = 0.66f + 0.34f * diffuse;
    const float rim = pow3_nonnegative(fmaxf(0.0f, 1.0f - fabsf(
        normal_length > 0.0001f ? ny / normal_length : 1.0f)));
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


static bool build_vertex_part_map(
    uint8_t* vertex_parts, size_t capacity,
    const uint16_t* indices, size_t index_count,
    const NsxPart* parts, size_t part_count, size_t vertex_count)
{
    if (vertex_parts == NULL || indices == NULL || parts == NULL ||
        vertex_count == 0u || vertex_count > capacity)
        return false;

    memset(vertex_parts, 0xFF, vertex_count);
    size_t covered_indices = 0u;
    for (size_t part_index = 0u; part_index < part_count; part_index++)
    {
        const NsxPart* part = &parts[part_index];
        if ((part->count % 3u) != 0u ||
            (size_t)part->first + (size_t)part->count > index_count)
            return false;

        for (size_t i = 0u; i < part->count; i++)
        {
            const uint16_t vertex_index =
                indices[(size_t)part->first + i];
            if (vertex_index >= vertex_count ||
                (vertex_parts[vertex_index] != 0xFFu &&
                 vertex_parts[vertex_index] != (uint8_t)part_index))
                return false;
            vertex_parts[vertex_index] = (uint8_t)part_index;
            covered_indices++;
        }
    }

    if (covered_indices != index_count)
        return false;
    for (size_t i = 0u; i < vertex_count; i++)
    {
        if (vertex_parts[i] == 0xFFu)
            return false;
    }
    return true;
}

static void build_player_model_local_vertices(void)
{
    static const float palette[NPC_TRAFFIC_COLOR_COUNT][3] =
    {
        { 190.0f / 255.0f, 8.0f / 255.0f, 16.0f / 255.0f },
        { 232.0f / 255.0f, 174.0f / 255.0f, 20.0f / 255.0f },
        { 18.0f / 255.0f, 70.0f / 255.0f, 176.0f / 255.0f },
        { 18.0f / 255.0f, 20.0f / 255.0f, 24.0f / 255.0f },
        { 224.0f / 255.0f, 228.0f / 255.0f, 232.0f / 255.0f },
        { 96.0f / 255.0f, 54.0f / 255.0f, 151.0f / 255.0f },
        { 236.0f / 255.0f, 158.0f / 255.0f, 42.0f / 255.0f },
        { 32.0f / 255.0f, 178.0f / 255.0f, 190.0f / 255.0f }
    };

    if (player_car_mesh == NULL)
        return;

    for (size_t i = 0u; i < player_car_mesh->vertex_count; i++)
    {
        const NsxVertex* source = &player_car_mesh->vertices[i];
        RenderVertex* output = &player_local_vertices[i];
        const size_t part_index = player_car_vertex_part[i];
        const float diffuse = fabsf(
            source->normal[0] * -0.36f +
            source->normal[1] * 0.86f +
            source->normal[2] * 0.36f);
        const float rim = pow3_nonnegative(fmaxf(
            0.0f, 1.0f - fabsf(source->normal[1])));
        const float intensity = 0.66f + 0.34f * diffuse;
        const float clearcoat = part_index == NSX_BODY
            ? pow6_nonnegative(fmaxf(0.0f,
                source->normal[1] * NSX_CLEARCOAT_HALF_Y +
                source->normal[2] * NSX_CLEARCOAT_HALF_Z)) *
                    NSX_CLEARCOAT_STRENGTH
            : 0.0f;

        memcpy(output->position, source->pos, sizeof(source->pos));
        output->texcoord[0] = 0.0f;
        output->texcoord[1] = 0.0f;

        float red = source->rgba[0] / 255.0f * intensity * 1.055f;
        float green = source->rgba[1] / 255.0f * intensity * 1.015f;
        float blue = source->rgba[2] / 255.0f * intensity * 1.025f +
                     rim * 0.045f;
        if (part_index == NSX_BODY &&
            source->rgba[0] >= 110u && source->rgba[0] <= 195u &&
            source->rgba[1] <= 12u && source->rgba[2] <= 20u)
        {
            const float paint_shade = (float)source->rgba[0] / 190.0f;
            red = palette[player_car_color][0] *
                  paint_shade * intensity * 1.055f;
            green = palette[player_car_color][1] *
                    paint_shade * intensity * 1.015f;
            blue = palette[player_car_color][2] *
                   paint_shade * intensity * 1.025f + rim * 0.045f;
        }
        output->color[0] = fminf(1.0f, red + clearcoat);
        output->color[1] = fminf(1.0f, green + clearcoat);
        output->color[2] = fminf(1.0f, blue + clearcoat);
        output->color[3] = 1.0f;
    }

    for (size_t i = 0u; i < player_car_mesh->lod_vertex_count; i++)
    {
        const NsxVertex* source = &player_car_mesh->lod_vertices[i];
        RenderVertex* output = &player_lod_local_vertices[i];
        const size_t part_index = player_lod_vertex_part[i];
        const float diffuse = fabsf(
            source->normal[0] * -0.36f +
            source->normal[1] * 0.86f +
            source->normal[2] * 0.36f);
        const float rim = pow3_nonnegative(fmaxf(
            0.0f, 1.0f - fabsf(source->normal[1])));
        const float intensity = 0.66f + 0.34f * diffuse;
        const float clearcoat = part_index == NSX_BODY
            ? pow6_nonnegative(fmaxf(0.0f,
                source->normal[1] * NSX_CLEARCOAT_HALF_Y +
                source->normal[2] * NSX_CLEARCOAT_HALF_Z)) *
                    NSX_CLEARCOAT_STRENGTH
            : 0.0f;

        memcpy(output->position, source->pos, sizeof(source->pos));
        output->texcoord[0] = 0.0f;
        output->texcoord[1] = 0.0f;

        float red = source->rgba[0] / 255.0f * intensity * 1.055f;
        float green = source->rgba[1] / 255.0f * intensity * 1.015f;
        float blue = source->rgba[2] / 255.0f * intensity * 1.025f +
                     rim * 0.045f;
        if (part_index == NSX_BODY &&
            source->rgba[0] >= 110u && source->rgba[0] <= 195u &&
            source->rgba[1] <= 12u && source->rgba[2] <= 20u)
        {
            const float paint_shade = (float)source->rgba[0] / 190.0f;
            red = palette[player_car_color][0] *
                  paint_shade * intensity * 1.055f;
            green = palette[player_car_color][1] *
                    paint_shade * intensity * 1.015f;
            blue = palette[player_car_color][2] *
                   paint_shade * intensity * 1.025f + rim * 0.045f;
        }
        output->color[0] = fminf(1.0f, red + clearcoat);
        output->color[1] = fminf(1.0f, green + clearcoat);
        output->color[2] = fminf(1.0f, blue + clearcoat);
        output->color[3] = 1.0f;
    }
}

static bool build_player_car(void)
{
    player_shadow_vertex_start = scene_vertex_count;
    for (unsigned ring = 0; ring < 3u; ring++)
    {
        const float rx = 0.94f - (float)ring * 0.13f;
        const float rz = 1.98f - (float)ring * 0.23f;
        const float ix = rx - 0.14f;
        const float iz = rz - 0.18f;
        for (unsigned segment = 0; segment < 24u; segment++)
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

    player_car_mesh = get_player_vehicle_mesh();
    initialize_cached_render_trig();
    if (player_car_mesh != NULL && player_car_mesh->pod_down_rad > 0.0f)
    {
        player_car_pod_down_cos = nsx_pod_down_cos;
        player_car_pod_down_sin = nsx_pod_down_sin;
    }
    else
    {
        player_car_pod_down_cos = 1.0f;
        player_car_pod_down_sin = 0.0f;
    }
    if (player_car_mesh == NULL ||
        player_car_mesh->part_count != NSX_PART_COUNT ||
        player_car_mesh->lod_part_count != NSX_PART_COUNT ||
        player_car_mesh->vertex_count > NSX_VERTEX_COUNT ||
        player_car_mesh->lod_vertex_count > NSX_LOD_VERTEX_COUNT ||
        player_car_mesh->index_count == 0u ||
        player_car_mesh->lod_index_count == 0u ||
        scene_vertex_count + player_car_mesh->vertex_count >
            MAX_SCENE_VERTICES)
        return false;

    if (!build_vertex_part_map(
            player_car_vertex_part, NSX_VERTEX_COUNT,
            player_car_mesh->indices, player_car_mesh->index_count,
            player_car_mesh->parts, player_car_mesh->part_count,
            player_car_mesh->vertex_count) ||
        !build_vertex_part_map(
            player_lod_vertex_part, NSX_LOD_VERTEX_COUNT,
            player_car_mesh->lod_indices, player_car_mesh->lod_index_count,
            player_car_mesh->lod_parts, player_car_mesh->lod_part_count,
            player_car_mesh->lod_vertex_count))
        return false;

    player_car_vertex_start = scene_vertex_count;
    for (size_t i = 0u; i < player_car_mesh->vertex_count; i++)
    {
        const NsxVertex* source = &player_car_mesh->vertices[i];
        const float diffuse = fabsf(
            source->normal[0] * -0.36f +
            source->normal[1] * 0.86f +
            source->normal[2] * 0.36f);
        const float rim = pow3_nonnegative(fmaxf(
            0.0f, 1.0f - fabsf(source->normal[1])));
        const float intensity = 0.66f + 0.34f * diffuse;
        const float clearcoat = player_car_vertex_part[i] == NSX_BODY
            ? pow6_nonnegative(fmaxf(0.0f,
                source->normal[1] * NSX_CLEARCOAT_HALF_Y +
                source->normal[2] * NSX_CLEARCOAT_HALF_Z)) *
                    NSX_CLEARCOAT_STRENGTH
            : 0.0f;
        add_vertex(source->pos[0], source->pos[1], source->pos[2],
            fminf(1.0f, source->rgba[0] / 255.0f * intensity * 1.055f + clearcoat),
            fminf(1.0f, source->rgba[1] / 255.0f * intensity * 1.015f + clearcoat),
            fminf(1.0f, source->rgba[2] / 255.0f * intensity * 1.025f +
                          rim * 0.045f + clearcoat));
    }

    player_car_vertex_count =
        scene_vertex_count - player_car_vertex_start;
    player_car_index_count = player_car_mesh->index_count;
    player_car_lod_vertex_count = player_car_mesh->lod_vertex_count;
    player_car_lod_index_count = player_car_mesh->lod_index_count;

    player_car_index_buffer = (uint16_t*)linearAlloc(
        player_car_index_count * sizeof(uint16_t));
    player_car_lod_index_buffer = (uint16_t*)linearAlloc(
        player_car_lod_index_count * sizeof(uint16_t));
    if (player_car_index_buffer == NULL ||
        player_car_lod_index_buffer == NULL)
        return false;

    memcpy(player_car_index_buffer, player_car_mesh->indices,
           player_car_index_count * sizeof(uint16_t));
    memcpy(player_car_lod_index_buffer, player_car_mesh->lod_indices,
           player_car_lod_index_count * sizeof(uint16_t));
    GSPGPU_FlushDataCache(
        player_car_index_buffer,
        (u32)(player_car_index_count * sizeof(uint16_t)));
    GSPGPU_FlushDataCache(
        player_car_lod_index_buffer,
        (u32)(player_car_lod_index_count * sizeof(uint16_t)));

    player_vertex_attributes_dirty = true;
    build_player_model_local_vertices();
    return player_car_vertex_count == player_car_mesh->vertex_count;
}


static void build_npc_color_variants(void)
{
    static const float palette[NPC_TRAFFIC_COLOR_COUNT][3] =
    {
        { 190.0f / 255.0f, 8.0f / 255.0f, 16.0f / 255.0f },
        { 232.0f / 255.0f, 174.0f / 255.0f, 20.0f / 255.0f },
        { 18.0f / 255.0f, 70.0f / 255.0f, 176.0f / 255.0f },
        { 18.0f / 255.0f, 20.0f / 255.0f, 24.0f / 255.0f },
        { 224.0f / 255.0f, 228.0f / 255.0f, 232.0f / 255.0f },
        { 96.0f / 255.0f, 54.0f / 255.0f, 151.0f / 255.0f }
    };

    if (!build_vertex_part_map(
            npc_vertex_part, NSX_VERTEX_COUNT,
            nsx_indices, NSX_INDEX_COUNT,
            nsx_parts, NSX_PART_COUNT, NSX_VERTEX_COUNT))
        return;

    for (unsigned color = 0u; color < NPC_TRAFFIC_COLOR_COUNT; color++)
    {
        for (size_t i = 0u; i < NSX_VERTEX_COUNT; i++)
        {
            const NsxVertex* source = &nsx_vertices[i];
            RenderVertex* output = &npc_local_vertices[color][i];
            const size_t part_index = npc_vertex_part[i];
            const float diffuse = fabsf(
                source->normal[0] * -0.36f +
                source->normal[1] * 0.86f +
                source->normal[2] * 0.36f);
            const float rim = pow3_nonnegative(fmaxf(
                0.0f, 1.0f - fabsf(source->normal[1])));
            const float intensity = 0.66f + 0.34f * diffuse;
            const float clearcoat = part_index == NSX_BODY
                ? pow6_nonnegative(fmaxf(0.0f,
                    source->normal[1] * NSX_CLEARCOAT_HALF_Y +
                    source->normal[2] * NSX_CLEARCOAT_HALF_Z)) *
                        NSX_CLEARCOAT_STRENGTH
                : 0.0f;

            memcpy(output->position, source->pos, sizeof(source->pos));
            output->texcoord[0] = 0.0f;
            output->texcoord[1] = 0.0f;
            float red = source->rgba[0] / 255.0f * intensity * 1.055f;
            float green = source->rgba[1] / 255.0f * intensity * 1.015f;
            float blue = source->rgba[2] / 255.0f * intensity * 1.025f +
                         rim * 0.045f;

            if (part_index == NSX_BODY &&
                source->rgba[0] >= 110u && source->rgba[0] <= 195u &&
                source->rgba[1] <= 12u && source->rgba[2] <= 20u)
            {
                const float paint_shade =
                    (float)source->rgba[0] / 190.0f;
                red = palette[color][0] * paint_shade *
                      intensity * 1.055f;
                green = palette[color][1] * paint_shade *
                        intensity * 1.015f;
                blue = palette[color][2] * paint_shade *
                       intensity * 1.025f + rim * 0.045f;
            }

            output->color[0] = fminf(1.0f, red + clearcoat);
            output->color[1] = fminf(1.0f, green + clearcoat);
            output->color[2] = fminf(1.0f, blue + clearcoat);
            output->color[3] = 1.0f;
        }
    }
}

static void build_npc_lod_color_variants(void)
{
    static const float palette[NPC_TRAFFIC_COLOR_COUNT][3] =
    {
        { 190.0f / 255.0f, 8.0f / 255.0f, 16.0f / 255.0f },
        { 232.0f / 255.0f, 174.0f / 255.0f, 20.0f / 255.0f },
        { 18.0f / 255.0f, 70.0f / 255.0f, 176.0f / 255.0f },
        { 18.0f / 255.0f, 20.0f / 255.0f, 24.0f / 255.0f },
        { 224.0f / 255.0f, 228.0f / 255.0f, 232.0f / 255.0f },
        { 96.0f / 255.0f, 54.0f / 255.0f, 151.0f / 255.0f }
    };

    for (size_t part = 0; part < NSX_PART_COUNT; part++)
    {
        const size_t first = nsx_lod_vertex_first[part];
        const size_t end = first + nsx_lod_vertex_count[part];
        for (size_t i = first; i < end; i++)
            npc_lod_vertex_part[i] = (uint8_t)part;
    }

    for (unsigned color = 0; color < NPC_TRAFFIC_COLOR_COUNT; color++)
    {
        for (size_t i = 0; i < NSX_LOD_VERTEX_COUNT; i++)
        {
            const NsxVertex* source = &nsx_lod_vertices[i];
            RenderVertex* output = &npc_lod_local_vertices[color][i];
            const float diffuse = fabsf(
                source->normal[0] * -0.36f +
                source->normal[1] * 0.86f +
                source->normal[2] * 0.36f);
            const float rim = pow3_nonnegative(fmaxf(
                0.0f, 1.0f - fabsf(source->normal[1])));
            const float intensity = 0.66f + 0.34f * diffuse;
            const float clearcoat =
                npc_lod_vertex_part[i] == NSX_BODY
                ? pow6_nonnegative(fmaxf(0.0f,
                    source->normal[1] * NSX_CLEARCOAT_HALF_Y +
                    source->normal[2] * NSX_CLEARCOAT_HALF_Z)) * NSX_CLEARCOAT_STRENGTH
                : 0.0f;

            output->position[0] = source->pos[0];
            output->position[1] = source->pos[1];
            output->position[2] = source->pos[2];
            output->color[0] = fminf(1.0f,
                source->rgba[0] / 255.0f * intensity * 1.055f + clearcoat);
            output->color[1] = fminf(1.0f,
                source->rgba[1] / 255.0f * intensity * 1.015f + clearcoat);
            output->color[2] = fminf(1.0f,
                source->rgba[2] / 255.0f * intensity * 1.025f +
                rim * 0.045f + clearcoat);
            output->color[3] = source->rgba[3] / 255.0f;
            output->texcoord[0] = source->pos[0] * 0.75f + 0.5f;
            output->texcoord[1] = source->pos[2] * 0.35f + 0.5f;

            if (npc_lod_vertex_part[i] == NSX_BODY &&
                source->rgba[0] >= 110u &&
                source->rgba[0] <= 195u &&
                source->rgba[1] <= 12u &&
                source->rgba[2] <= 20u)
            {
                const float paint_shade =
                    (float)source->rgba[0] / 190.0f;
                output->color[0] = fminf(1.0f,
                    palette[color][0] * paint_shade * intensity * 1.055f +
                    clearcoat);
                output->color[1] = fminf(1.0f,
                    palette[color][1] * paint_shade * intensity * 1.015f +
                    clearcoat);
                output->color[2] = fminf(1.0f,
                    palette[color][2] * paint_shade * intensity * 1.025f +
                    rim * 0.045f + clearcoat);
            }
        }
    }
}


static void npc_shadow_vertex(const TrackPose* pose, float x, float z,
                               float red, float green, float blue)
{
    if (npc_shadow_buffer == NULL ||
        npc_shadow_vertex_count >= NPC_OPPONENT_COUNT * 24u * 12u)
        return;

    RenderVertex* vertex = &npc_shadow_buffer[npc_shadow_vertex_count++];
    vertex->position[0] = pose->position[0] +
        pose->right[0] * x + pose->up[0] * 0.04f +
        pose->forward[0] * z;
    vertex->position[1] = pose->position[1] +
        pose->right[1] * x + pose->up[1] * 0.04f +
        pose->forward[1] * z;
    vertex->position[2] = pose->position[2] +
        pose->right[2] * x + pose->up[2] * 0.04f +
        pose->forward[2] * z;
    vertex->color[0] = red;
    vertex->color[1] = green;
    vertex->color[2] = blue;
    vertex->color[3] = 1.0f;
    vertex->texcoord[0] = 0.0f;
    vertex->texcoord[1] = 0.0f;
}

static void npc_shadow_quad(const TrackPose* pose,
                            float outer_x, float outer_z,
                            float inner_x, float inner_z,
                            float red, float green, float blue)
{
    for (unsigned segment = 0; segment < NPC_SHADOW_SEGMENTS; segment++)
    {
        const unsigned next = (segment + 1u) % NPC_SHADOW_SEGMENTS;
        const float c0 = npc_shadow_ring_cos[segment];
        const float s0 = npc_shadow_ring_sin[segment];
        const float c1 = npc_shadow_ring_cos[next];
        const float s1 = npc_shadow_ring_sin[next];

        npc_shadow_vertex(pose, c0 * outer_x, s0 * outer_z,
                          red, green, blue);
        npc_shadow_vertex(pose, c1 * outer_x, s1 * outer_z,
                          red, green, blue);
        npc_shadow_vertex(pose, c1 * inner_x, s1 * inner_z,
                          red, green, blue);
        npc_shadow_vertex(pose, c0 * outer_x, s0 * outer_z,
                          red, green, blue);
        npc_shadow_vertex(pose, c1 * inner_x, s1 * inner_z,
                          red, green, blue);
        npc_shadow_vertex(pose, c0 * inner_x, s0 * inner_z,
                          red, green, blue);
    }
}

static void update_npc_contact_shadows(void)
{
    npc_shadow_vertex_count = 0;
    const NpcState* states = npc_get_states();
    if (states == NULL || npc_shadow_buffer == NULL)
        return;

    for (size_t i = 0; i < npc_get_count(); i++)
    {
        if (!npc_render_pose_valid[i])
            continue;

        const TrackPose* pose = &npc_render_poses[i];
        /* Two opaque, nested contact-shadow bands avoid alpha sorting and
           shadow-map render passes while grounding every visible rival. */
        npc_shadow_quad(pose, 1.08f, 2.18f, 0.78f, 1.75f,
                        0.018f, 0.022f, 0.030f);
        npc_shadow_quad(pose, 0.78f, 1.75f, 0.48f, 1.30f,
                        0.010f, 0.014f, 0.022f);
    }

    if (npc_shadow_vertex_count > 0u)
    {
        GSPGPU_FlushDataCache(
            npc_shadow_buffer,
            (u32)(npc_shadow_vertex_count * sizeof(RenderVertex)));
    }
}

typedef struct
{
    float wheel_cos;
    float wheel_sin;
    float steer_cos;
    float steer_sin;
    float pod_cos;
    float pod_sin;
} NpcMeshTransform;

typedef struct
{
    float pivot[3];
    uint8_t flags;
} NpcVertexAnimation;

enum
{
    NPC_VERTEX_WHEEL = 1u << 0,
    NPC_VERTEX_FRONT_WHEEL = 1u << 1,
    NPC_VERTEX_POD = 1u << 2,
    NPC_VERTEX_TAILLAMP = 1u << 3
};

static NpcVertexAnimation npc_vertex_animation[NSX_VERTEX_COUNT];
static NpcVertexAnimation npc_lod_vertex_animation[NSX_LOD_VERTEX_COUNT];

static bool build_npc_vertex_animation_map(
    const uint8_t* vertex_parts, const NsxPart* parts, size_t part_count,
    size_t vertex_count, NpcVertexAnimation* output)
{
    if (vertex_parts == NULL || parts == NULL || output == NULL ||
        vertex_count == 0u || part_count == 0u)
        return false;

    for (size_t i = 0u; i < vertex_count; i++)
    {
        const size_t part_index = vertex_parts[i];
        if (part_index >= part_count)
            return false;

        const NsxPart* part = &parts[part_index];
        NpcVertexAnimation* animation = &output[i];
        memcpy(animation->pivot, part->pivot, sizeof(animation->pivot));
        animation->flags = 0u;

        if (part_index >= NSX_WHEEL_FL && part_index <= NSX_WHEEL_RR)
            animation->flags |= NPC_VERTEX_WHEEL;
        if (part_index == NSX_WHEEL_FL || part_index == NSX_WHEEL_FR)
            animation->flags |= NPC_VERTEX_FRONT_WHEEL;
        if (part_index == NSX_POD_L || part_index == NSX_LENS_L ||
            part_index == NSX_POD_R || part_index == NSX_LENS_R)
            animation->flags |= NPC_VERTEX_POD;
        if (part_index == NSX_TAILLAMP)
            animation->flags |= NPC_VERTEX_TAILLAMP;
    }
    return true;
}

static bool build_npc_vertex_animation_maps(void)
{
    return build_npc_vertex_animation_map(
               npc_vertex_part, nsx_parts, NSX_PART_COUNT,
               NSX_VERTEX_COUNT, npc_vertex_animation) &&
           build_npc_vertex_animation_map(
               npc_lod_vertex_part, nsx_lod_parts, NSX_PART_COUNT,
               NSX_LOD_VERTEX_COUNT, npc_lod_vertex_animation);
}


static bool nsx_is_lens_part(size_t part_index)
{
    return part_index == NSX_LENS_L || part_index == NSX_LENS_R;
}

static void initialize_npc_render_attributes(const NpcState* states)
{
    if (npc_render_buffers_initialized || states == NULL ||
        npc_vertex_buffer == NULL || npc_lod_vertex_buffer == NULL)
        return;

    for (size_t npc_index = 0; npc_index < NPC_OPPONENT_COUNT; npc_index++)
    {
        unsigned color = (unsigned)states[npc_index].color;
        if (color >= NPC_TRAFFIC_COLOR_COUNT)
            color = NPC_COLOR_RED;

        RenderVertex* full_output = npc_vertex_buffer +
            npc_index * NSX_VERTEX_COUNT;
        const RenderVertex* full_source = npc_local_vertices[color];
        memcpy(full_output, full_source,
               NSX_VERTEX_COUNT * sizeof(RenderVertex));
        for (size_t vertex = 0; vertex < NSX_VERTEX_COUNT; vertex++)
        {
            if (!nsx_is_lens_part(npc_vertex_part[vertex]))
                continue;
            full_output[vertex].color[0] *= 0.18f;
            full_output[vertex].color[1] *= 0.18f;
            full_output[vertex].color[2] *= 0.18f;
        }

        RenderVertex* lod_output = npc_lod_vertex_buffer +
            npc_index * NSX_LOD_VERTEX_COUNT;
        const RenderVertex* lod_source = npc_lod_local_vertices[color];
        memcpy(lod_output, lod_source,
               NSX_LOD_VERTEX_COUNT * sizeof(RenderVertex));
        for (size_t vertex = 0; vertex < NSX_LOD_VERTEX_COUNT; vertex++)
        {
            if (!nsx_is_lens_part(npc_lod_vertex_part[vertex]))
                continue;
            lod_output[vertex].color[0] *= 0.18f;
            lod_output[vertex].color[1] *= 0.18f;
            lod_output[vertex].color[2] *= 0.18f;
        }
    }

    GSPGPU_FlushDataCache(
        npc_vertex_buffer,
        (u32)(NPC_OPPONENT_COUNT * NSX_VERTEX_COUNT * sizeof(RenderVertex)));
    GSPGPU_FlushDataCache(
        npc_lod_vertex_buffer,
        (u32)(NPC_OPPONENT_COUNT * NSX_LOD_VERTEX_COUNT * sizeof(RenderVertex)));
    npc_render_buffers_initialized = true;
}

static void transform_npc_mesh(const NpcState* npc,
                               const TrackPose* pose,
                               const NpcMeshTransform* animation,
                               const RenderVertex* local_vertices,
                               RenderVertex* output_vertices,
                               const NpcVertexAnimation* vertex_animation,
                               size_t vertex_count)
{
    for (size_t i = 0; i < vertex_count; i++)
    {
        const NpcVertexAnimation* part = &vertex_animation[i];
        const uint8_t flags = part->flags;
        const bool is_wheel = (flags & NPC_VERTEX_WHEEL) != 0u;
        const bool is_front_wheel =
            (flags & NPC_VERTEX_FRONT_WHEEL) != 0u;
        const bool is_pod = (flags & NPC_VERTEX_POD) != 0u;

        const RenderVertex* local = &local_vertices[i];
        RenderVertex* world = &output_vertices[i];

        float x = local->position[0] - part->pivot[0];
        float y = local->position[1] - part->pivot[1];
        float z = local->position[2] - part->pivot[2];

        if (is_wheel || is_pod)
        {
            const float rotation_cos = is_wheel ? animation->wheel_cos : animation->pod_cos;
            const float rotation_sin = is_wheel ? animation->wheel_sin : animation->pod_sin;
            const float rotated_y = y * rotation_cos - z * rotation_sin;
            const float rotated_z = y * rotation_sin + z * rotation_cos;
            y = rotated_y;
            z = rotated_z;
        }

        if (is_front_wheel)
        {
            const float rotated_x = x * animation->steer_cos + z * animation->steer_sin;
            const float rotated_z = -x * animation->steer_sin + z * animation->steer_cos;
            x = rotated_x;
            z = rotated_z;
        }

        x += part->pivot[0];
        y += part->pivot[1];
        z += part->pivot[2];

        world->position[0] = pose->position[0] +
            pose->right[0] * x + pose->up[0] * y + pose->forward[0] * z;
        world->position[1] = pose->position[1] +
            pose->right[1] * x + pose->up[1] * y + pose->forward[1] * z;
        world->position[2] = pose->position[2] +
            pose->right[2] * x + pose->up[2] * y + pose->forward[2] * z;

        /* Paint and UVs are static after buffer initialization. Only the
           brake lamp changes while racing, so avoid rewriting six floats
           for every other vertex on every rendered frame. */
        if ((flags & NPC_VERTEX_TAILLAMP) != 0u)
        {
            const float brightness = npc->braking ? NSX_TAIL_BRAKE : 1.0f;
            world->color[0] = fminf(1.0f, local->color[0] * brightness);
            world->color[1] = fminf(1.0f, local->color[1] * brightness);
            world->color[2] = fminf(1.0f, local->color[2] * brightness);
        }
    }
}

static void update_npc_car_transforms(const TrackPose* player_pose)
{
    for (size_t i = 0u; i < NPC_OPPONENT_COUNT; i++)
        npc_render_pose_valid[i] = false;

    const NpcState* states = npc_get_states();
    const VehicleState* player = vehicle_get_state();
    if (npc_vertex_buffer == NULL || npc_lod_vertex_buffer == NULL ||
        states == NULL || player == NULL || player_pose == NULL)
        return;

    initialize_npc_render_attributes(states);

    for (size_t npc_index = 0; npc_index < npc_get_count(); npc_index++)
    {
        const NpcState* npc = &states[npc_index];
        const float relative_distance = npc->distance - player->distance;
        if (relative_distance < -36.0f || relative_distance > 220.0f)
            continue;

        TrackPose* pose = &npc_render_poses[npc_index];
        if (!track_sample(npc->distance, npc->lateral_offset, pose) ||
            !render_visibility_npc(player_pose, pose, relative_distance))
            continue;
        npc_render_pose_valid[npc_index] = true;

        const float distance_from_player =
            fabsf(npc->distance - player->distance);
        if (!npc_lod_active[npc_index] &&
            distance_from_player > NPC_LOD_ENTER_DISTANCE)
            npc_lod_active[npc_index] = true;
        else if (npc_lod_active[npc_index] &&
                 distance_from_player < NPC_LOD_EXIT_DISTANCE)
            npc_lod_active[npc_index] = false;

        const bool use_lod = npc_lod_active[npc_index];
        render_stats.visible_npcs++;
        if (use_lod)
            render_stats.lod_npcs++;
        else
            render_stats.full_detail_npcs++;
        const float wheel_spin = fmodf(
            npc->distance / NSX_WHEEL_RADIUS, 6.28318530718f);
        const float steering = npc->steering * 0.436332313f;
        const NpcMeshTransform animation =
        {
            cosf(wheel_spin), sinf(wheel_spin),
            cosf(steering), sinf(steering),
            nsx_pod_down_cos, nsx_pod_down_sin
        };
        RenderVertex* output_vertices;
        const RenderVertex* local_vertices;
        const NpcVertexAnimation* vertex_animation;
        size_t vertex_count;

        if (use_lod)
        {
            output_vertices = npc_lod_vertex_buffer +
                npc_index * NSX_LOD_VERTEX_COUNT;
            local_vertices = npc_lod_local_vertices[npc->color];
            vertex_animation = npc_lod_vertex_animation;
            vertex_count = NSX_LOD_VERTEX_COUNT;
        }
        else
        {
            output_vertices = npc_vertex_buffer +
                npc_index * NSX_VERTEX_COUNT;
            local_vertices = npc_local_vertices[npc->color];
            vertex_animation = npc_vertex_animation;
            vertex_count = NSX_VERTEX_COUNT;
        }

        transform_npc_mesh(npc, pose, &animation, local_vertices, output_vertices,
                           vertex_animation, vertex_count);
        GSPGPU_FlushDataCache(
            output_vertices,
            (u32)(vertex_count * sizeof(RenderVertex)));

        /* Keep a low-detail caster mesh current only while this opponent
           is close enough to contribute to the dynamic car-shadow map. */
        if (!use_lod && distance_from_player <= SHADOW_CAR_RANGE)
        {
            RenderVertex* shadow_lod = npc_lod_vertex_buffer +
                npc_index * NSX_LOD_VERTEX_COUNT;
            transform_npc_mesh(
                npc, pose, &animation, npc_lod_local_vertices[npc->color], shadow_lod,
                npc_lod_vertex_animation, NSX_LOD_VERTEX_COUNT);
            GSPGPU_FlushDataCache(
                shadow_lod,
                (u32)(NSX_LOD_VERTEX_COUNT * sizeof(RenderVertex)));
        }
    }
    update_npc_contact_shadows();
}

static void update_player_car_transform(const TrackPose* pose)
{
    if (vertex_buffer == NULL || player_car_vertex_count == 0u ||
        player_car_mesh == NULL || pose == NULL)
        return;

    for (size_t i = 0u; i < player_shadow_vertex_count; i++)
    {
        const RenderVertex* local =
            &scene_vertices[player_shadow_vertex_start + i];
        RenderVertex* world =
            &vertex_buffer[player_shadow_vertex_start + i];
        world->position[0] = pose->position[0] +
            pose->right[0] * local->position[0] +
            pose->up[0] * (local->position[1] + 0.025f) +
            pose->forward[0] * local->position[2];
        world->position[1] = pose->position[1] +
            pose->right[1] * local->position[0] +
            pose->up[1] * (local->position[1] + 0.025f) +
            pose->forward[1] * local->position[2];
        world->position[2] = pose->position[2] +
            pose->right[2] * local->position[0] +
            pose->up[2] * (local->position[1] + 0.025f) +
            pose->forward[2] * local->position[2];
    }
    if (player_shadow_vertex_count > 0u)
        GSPGPU_FlushDataCache(
            vertex_buffer + player_shadow_vertex_start,
            (u32)(player_shadow_vertex_count * sizeof(RenderVertex)));

    const VehicleState* vehicle = vehicle_get_state();
    const InputState* input = input_get_state();
    if (vehicle == NULL)
        return;
    if (input != NULL && input->headlights_toggle)
        headlights_on = !headlights_on;

    if (player_vertex_attributes_dirty)
    {
        build_player_model_local_vertices();
        for (size_t i = 0u; i < player_car_vertex_count; i++)
        {
            RenderVertex* output =
                &vertex_buffer[player_car_vertex_start + i];
            const RenderVertex* local = &player_local_vertices[i];
            memcpy(output->color, local->color, sizeof(output->color));
            memcpy(output->texcoord, local->texcoord, sizeof(output->texcoord));
        }
        if (player_shadow_lod_buffer != NULL)
        {
            memcpy(player_shadow_lod_buffer, player_lod_local_vertices,
                player_car_lod_vertex_count * sizeof(RenderVertex));
        }
        player_vertex_attributes_dirty = false;
    }

    const float wheel_radius = player_car_mesh->wheel_radius > 0.01f
        ? player_car_mesh->wheel_radius : NSX_WHEEL_RADIUS;
    const float wheel_spin = fmodf(
        vehicle->distance / wheel_radius, 6.28318530718f);
    const float steering = vehicle->steer_angle;
    const float wheel_cos = cosf(wheel_spin);
    const float wheel_sin = sinf(wheel_spin);
    const float steer_cos = cosf(steering);
    const float steer_sin = sinf(steering);
    const float pod_cos = headlights_on ? 1.0f : player_car_pod_down_cos;
    const float pod_sin = headlights_on ? 0.0f : player_car_pod_down_sin;

    for (size_t i = 0u; i < player_car_vertex_count; i++)
    {
        const size_t part_index = player_car_vertex_part[i];
        const NsxPart* part = &player_car_mesh->parts[part_index];
        const bool is_wheel = part_index >= NSX_WHEEL_FL &&
                              part_index <= NSX_WHEEL_RR;
        const bool is_front_wheel = part_index == NSX_WHEEL_FL ||
                                    part_index == NSX_WHEEL_FR;
        const bool is_pod = part_index == NSX_POD_L ||
                            part_index == NSX_LENS_L ||
                            part_index == NSX_POD_R ||
                            part_index == NSX_LENS_R;
        const bool is_lens = part_index == NSX_LENS_L ||
                             part_index == NSX_LENS_R;
        const RenderVertex* local = &player_local_vertices[i];
        RenderVertex* world =
            &vertex_buffer[player_car_vertex_start + i];

        float x = local->position[0] - part->pivot[0];
        float y = local->position[1] - part->pivot[1];
        float z = local->position[2] - part->pivot[2];

        if (is_wheel || is_pod)
        {
            const float rotation_cos = is_wheel ? wheel_cos : pod_cos;
            const float rotation_sin = is_wheel ? wheel_sin : pod_sin;
            const float rotated_y = y * rotation_cos - z * rotation_sin;
            const float rotated_z = y * rotation_sin + z * rotation_cos;
            y = rotated_y;
            z = rotated_z;
        }
        if (is_front_wheel)
        {
            const float rotated_x = x * steer_cos + z * steer_sin;
            const float rotated_z = -x * steer_sin + z * steer_cos;
            x = rotated_x;
            z = rotated_z;
        }

        x += part->pivot[0];
        y += part->pivot[1];
        z += part->pivot[2];
        world->position[0] = pose->position[0] +
            pose->right[0] * x + pose->up[0] * y + pose->forward[0] * z;
        world->position[1] = pose->position[1] +
            pose->right[1] * x + pose->up[1] * y + pose->forward[1] * z;
        world->position[2] = pose->position[2] +
            pose->right[2] * x + pose->up[2] * y + pose->forward[2] * z;

        if (part_index == NSX_TAILLAMP || is_lens)
        {
            float brightness = 1.0f;
            if (part_index == NSX_TAILLAMP)
                brightness = input != NULL && input->brake
                    ? NSX_TAIL_BRAKE
                    : (headlights_on ? NSX_TAIL_ON : NSX_TAIL_OFF);
            else if (!headlights_on)
                brightness = 0.18f;
            world->color[0] = fminf(1.0f, local->color[0] * brightness);
            world->color[1] = fminf(1.0f, local->color[1] * brightness);
            world->color[2] = fminf(1.0f, local->color[2] * brightness);
        }
    }

    GSPGPU_FlushDataCache(
        vertex_buffer + player_car_vertex_start,
        (u32)(player_car_vertex_count * sizeof(RenderVertex)));

    if (player_shadow_lod_buffer != NULL)
    {
        for (size_t i = 0u; i < player_car_lod_vertex_count; i++)
        {
            const size_t part_index = player_lod_vertex_part[i];
            const NsxPart* part = &player_car_mesh->lod_parts[part_index];
            const bool is_wheel = part_index >= NSX_WHEEL_FL &&
                                  part_index <= NSX_WHEEL_RR;
            const bool is_front_wheel = part_index == NSX_WHEEL_FL ||
                                        part_index == NSX_WHEEL_FR;
            const bool is_pod = part_index == NSX_POD_L ||
                                part_index == NSX_LENS_L ||
                                part_index == NSX_POD_R ||
                                part_index == NSX_LENS_R;
            const RenderVertex* local = &player_lod_local_vertices[i];
            RenderVertex* world = &player_shadow_lod_buffer[i];
            float x = local->position[0] - part->pivot[0];
            float y = local->position[1] - part->pivot[1];
            float z = local->position[2] - part->pivot[2];

            if (is_wheel || is_pod)
            {
                const float rotation_cos = is_wheel ? wheel_cos : pod_cos;
                const float rotation_sin = is_wheel ? wheel_sin : pod_sin;
                const float rotated_y = y * rotation_cos - z * rotation_sin;
                const float rotated_z = y * rotation_sin + z * rotation_cos;
                y = rotated_y;
                z = rotated_z;
            }
            if (is_front_wheel)
            {
                const float rotated_x = x * steer_cos + z * steer_sin;
                const float rotated_z = -x * steer_sin + z * steer_cos;
                x = rotated_x;
                z = rotated_z;
            }

            x += part->pivot[0];
            y += part->pivot[1];
            z += part->pivot[2];
            world->position[0] = pose->position[0] +
                pose->right[0] * x + pose->up[0] * y + pose->forward[0] * z;
            world->position[1] = pose->position[1] +
                pose->right[1] * x + pose->up[1] * y + pose->forward[1] * z;
            world->position[2] = pose->position[2] +
                pose->right[2] * x + pose->up[2] * y + pose->forward[2] * z;
        }
        GSPGPU_FlushDataCache(
            player_shadow_lod_buffer,
            (u32)(player_car_lod_vertex_count * sizeof(RenderVertex)));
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

static void effect_add_weather_quad(const float a[3], const float b[3],
                                    const float c[3], const float d[3],
                                    float alpha)
{
    if (effect_vertex_count + 6u > MAX_EFFECT_VERTICES)
        return;
    effect_add_quad(a, b, c, d, 0.68f, 0.78f, 0.88f, alpha);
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
    const EnvironmentState* environment = environment_state_get();
    if (environment == NULL || !environment->paused)
        effect_phase += 0.08f + speed_ratio * 0.38f;

    const bool drifting = vehicle->drift_amount > 0.22f &&
                          vehicle->speed > 13.0f;
    const bool offroad = fabsf(vehicle->lateral_offset) >
                         track_get_road_width() * 0.5f - 0.22f;
    const bool scraping = fabsf(vehicle->lateral_offset) >
                          track_get_road_width() * 0.5f - 0.055f;

    /* Headlight beams are small world-space road patches. They follow the
       track frame, stay ahead of the car, and use the existing translucent
       effect batch rather than adding a draw call or render target. */
    if (headlights_on)
    {
        for (unsigned lamp = 0; lamp < 2u; lamp++)
        {
            const float side = lamp == 0u ? -0.52f : 0.52f;
            const float near_width = 0.22f;
            const float far_width = 0.78f;
            const float near_forward = 1.35f;
            const float far_forward = 9.0f;
            float p0[3], p1[3], p2[3], p3[3];
            effect_point(pose->position, pose->right, pose->forward,
                         side - near_width, 0.075f, near_forward, p0);
            effect_point(pose->position, pose->right, pose->forward,
                         side + near_width, 0.075f, near_forward, p1);
            effect_point(pose->position, pose->right, pose->forward,
                         side + far_width, 0.035f, far_forward, p2);
            effect_point(pose->position, pose->right, pose->forward,
                         side - far_width, 0.035f, far_forward, p3);
            effect_add_quad(p0, p1, p2, p3,
                            1.0f, 0.91f, 0.68f, 0.075f);
        }
    }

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
                    (side * 2.45f) +
                    pose->forward[0] * longitudinal,
                pose->position[1] + 0.62f + (float)(i & 1u) * 0.24f,
                pose->position[2] + pose->right[2] *
                    (side * 2.45f) +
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
                        (side + sinf(phase) * spread) -
                        pose->forward[0] * (1.55f + (float)puff * 0.23f),
                    pose->position[1] + 0.22f + (float)puff * 0.15f,
                    pose->position[2] + pose->right[2] *
                        (side + sinf(phase) * spread) -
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

    if (environment != NULL && environment->rain_intensity > 0.01f)
    {
        const unsigned rain_count = 2u +
            (unsigned)(environment->rain_intensity * 6.0f);
        for (unsigned drop = 0u; drop < rain_count; drop++)
        {
            const float phase = effect_phase * 0.17f +
                                (float)drop * 1.71f;
            const float lateral = sinf(phase) * 5.2f;
            const float forward = -4.0f + (float)drop * 2.1f;
            const float height = 3.2f +
                (float)((drop * 3u) % 5u) * 0.72f;
            float p0[3], p1[3], p2[3], p3[3];
            effect_point(pose->position, pose->right, pose->forward,
                         lateral, height, forward, p0);
            effect_point(pose->position, pose->right, pose->forward,
                         lateral + 0.025f, height, forward, p1);
            effect_point(pose->position, pose->right, pose->forward,
                         lateral + 0.19f, height - 0.62f,
                         forward - 0.10f, p2);
            effect_point(pose->position, pose->right, pose->forward,
                         lateral + 0.165f, height - 0.62f,
                         forward - 0.10f, p3);
            effect_add_weather_quad(p0, p1, p2, p3,
                0.22f + environment->rain_intensity * 0.34f);
        }
    }

    if (effect_vertex_count > 0)
        GSPGPU_FlushDataCache(effect_buffer,
                              (u32)(effect_vertex_count * sizeof(RenderVertex)));
}

static void update_car_shadow_map(const TrackPose* player_pose)
{
    if (shadow_target == NULL || !shadow_map_ready ||
        player_pose == NULL || player_shadow_lod_buffer == NULL)
        return;

    /* The directional light follows the player so the small shadow map
       spends its resolution on the active racing corridor. */
    const C3D_FVec light_position = FVec4_New(
        player_pose->position[0] - 0.36f * 72.0f,
        player_pose->position[1] + 0.86f * 72.0f,
        player_pose->position[2] + 0.36f * 72.0f,
        1.0f);
    const C3D_FVec target_position = FVec4_New(
        player_pose->position[0],
        player_pose->position[1],
        player_pose->position[2],
        1.0f);
    const C3D_FVec light_up = FVec4_New(
        player_pose->forward[0],
        player_pose->forward[1],
        player_pose->forward[2],
        0.0f);
    C3D_Mtx light_view;
    C3D_Mtx light_projection;
    Mtx_LookAt(&light_view, light_position, target_position, light_up, false);
    Mtx_OrthoTilt(
        &light_projection,
        -SHADOW_MAP_HALF_WIDTH, SHADOW_MAP_HALF_WIDTH,
        -SHADOW_MAP_HALF_LENGTH, SHADOW_MAP_HALF_LENGTH,
        SHADOW_MAP_NEAR, SHADOW_MAP_FAR, false);
    Mtx_Multiply(
        &shadow_view_projection, &light_projection, &light_view);

    C3D_RenderTargetClear(shadow_target, C3D_CLEAR_ALL, 0x000000FF, 0);
    C3D_FrameDrawOn(shadow_target);
    C3D_BindProgram(&shadow_shader_program);
    C3D_SetAttrInfo(&render_attributes);
    C3D_FVUnifMtx4x4(
        GPU_VERTEX_SHADER, shadow_projection_location,
        &shadow_view_projection);

    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    C3D_FragOpMode(GPU_FRAGOPMODE_SHADOW);
    C3D_FragOpShadow(1.0f, 0.0f);
    C3D_TexEnv* shadow_environment = C3D_GetTexEnv(0);
    C3D_TexEnvSrc(shadow_environment, C3D_Both,
                  GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(shadow_environment, C3D_Both, GPU_REPLACE);

    /* Low-detail car silhouettes cast into the map. Static circuit geometry
       remains baked; this pass is deliberately limited to dynamic racers. */
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers, player_shadow_lod_buffer,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    RENDER_DRAW_ELEMENTS(GPU_TRIANGLES, (int)player_car_lod_index_count,
                     C3D_UNSIGNED_SHORT, player_car_lod_index_buffer);

    const NpcState* states = npc_get_states();
    const VehicleState* player = vehicle_get_state();
    if (states != NULL && player != NULL && npc_lod_vertex_buffer != NULL)
    {
        for (size_t i = 0; i < npc_get_count(); i++)
        {
            if (!npc_render_pose_valid[i] ||
                fabsf(states[i].distance - player->distance) >
                    SHADOW_CAR_RANGE)
                continue;

            BufInfo_Init(&render_buffers);
            BufInfo_Add(
                &render_buffers,
                npc_lod_vertex_buffer + i * NSX_LOD_VERTEX_COUNT,
                sizeof(RenderVertex), 3, 0x210);
            C3D_SetBufInfo(&render_buffers);
            RENDER_DRAW_ELEMENTS(GPU_TRIANGLES, NSX_LOD_INDEX_COUNT,
                             C3D_UNSIGNED_SHORT, nsx_lod_index_buffer);
        }
    }

    C3D_FragOpMode(GPU_FRAGOPMODE_GL);
    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    render_stats.shadow_map_updates++;
}

/* PICA200 state is shared across render targets and stereo eyes. The
   shadow pass and road lighting use fixed-function modes that must never
   leak into the general vertex-colour scene pipeline. */
static void render_restore_scene_state(void)
{
    /* Citro2D and the shadow/road passes share PICA200 state with this
       renderer. Restore the complete opaque-scene baseline, not just the
       depth/fog/shadow switches. Citro2D also configures TEV stages 4 and 5;
       reset all six stages so its fade combiner cannot leak into 3D draws. */
    C3D_FragOpMode(GPU_FRAGOPMODE_GL);
    C3D_FragOpShadow(0.0f, 1.0f);
    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    C3D_EarlyDepthTest(false, GPU_EARLYDEPTH_GREATER, 0);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_StencilTest(false, GPU_ALWAYS, 0, 0xFF, 0);
    C3D_StencilOp(GPU_STENCIL_KEEP, GPU_STENCIL_KEEP, GPU_STENCIL_KEEP);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD,
                   GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
                   GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
    C3D_FogLutBind(NULL);
    C3D_LightEnvBind(NULL);
    C3D_TexShadowParams(false, 0.0f);

    for (int stage = 0; stage < 6; stage++)
        C3D_TexEnvInit(C3D_GetTexEnv(stage));
}

static u32 render_environment_tint_colour(void)
{
    const EnvironmentState* state = environment_state_get();
    const float brightness = state != NULL
        ? fminf(fmaxf(state->ambient_tint[0], 0.0f), 1.0f) : 1.0f;
    const u32 channel = (u32)(brightness * 255.0f + 0.5f);
    return channel | (channel << 8u) | (channel << 16u) | 0xFF000000u;
}

static void render_draw_eye(C3D_RenderTarget* target, float eye_offset,
                            const TrackPose* player_pose)
{
    C3D_Mtx view;
    C3D_Mtx projection;

    /* Citro2D and the preceding shadow-map pass can leave global PICA200
       state behind. Establish a complete baseline independently for each eye. */
    render_restore_scene_state();
    C3D_BindProgram(&shader_program);
    C3D_SetAttrInfo(&render_attributes);

    if (player_pose == NULL)
        return;
    render_stats.stereo_eyes++;

    camera_build_follow_matrices(
        &projection,
        &view,
        eye_offset,
        C3D_AspectRatioTop,
        player_pose->position,
        player_pose->forward
    );
    C3D_RenderTargetClear(target, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
    C3D_FrameDrawOn(target);

    /* Draw a screen-space atmospheric gradient before the road and world.
       Colour-only depth state leaves the cleared scene depth untouched. */
    if (sky_buffer != NULL)
    {
        C3D_Mtx identity;
        Mtx_Identity(&identity);
        C3D_BindProgram(&shader_program);
        C3D_SetAttrInfo(&render_attributes);
        C3D_FVUnifMtx4x4(
            GPU_VERTEX_SHADER, projection_location, &identity);
        C3D_FVUnifMtx4x4(
            GPU_VERTEX_SHADER, model_view_location, &identity);
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
        C3D_TexEnv* sky_environment = C3D_GetTexEnv(0);
        C3D_TexEnvSrc(sky_environment, C3D_Both,
                      GPU_PRIMARY_COLOR, 0, 0);
        C3D_TexEnvFunc(sky_environment, C3D_Both, GPU_REPLACE);
        BufInfo_Init(&render_buffers);
        BufInfo_Add(&render_buffers, sky_buffer,
                    sizeof(RenderVertex), 3, 0x210);
        C3D_SetBufInfo(&render_buffers);
        RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, 12);
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
        C3D_FVUnifMtx4x4(
            GPU_VERTEX_SHADER, projection_location, &projection);
        C3D_FVUnifMtx4x4(
            GPU_VERTEX_SHADER, model_view_location, &view);
    }

    /* Keep the complete 3D scene visible while hardware fog remains
       disabled pending target-side depth validation. */
    render_restore_scene_state();

    C3D_TexEnv* environment = C3D_GetTexEnv(0);
    C3D_TexEnv* road_lighting = C3D_GetTexEnv(1);
    C3D_TexEnv* road_specular = C3D_GetTexEnv(2);
    C3D_TexEnv* road_lightmap = C3D_GetTexEnv(3);

    /* Texture unit 0 performs the hardware shadow comparison. Unit 1
       remains the bump-map normal input; unit 2 carries asphalt albedo.
       The old lightmap is baked into road vertex colour at initialization. */
    C3D_BindProgram(&road_shader_program);
    C3D_SetAttrInfo(&road_attributes);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, road_projection_location,
                     &projection);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, road_model_view_location, &view);
    C3D_FVUnifMtx4x4(
        GPU_VERTEX_SHADER, road_shadow_matrix_location, &shadow_view_projection);
    C3D_TexBind(0, &shadow_texture);
    C3D_TexShadowParams(false, SHADOW_MAP_BIAS);
    C3D_TexBind(1, &asphalt_normal_texture);
    C3D_TexBind(2, &asphalt_texture);
    C3D_LightEnvBind(&road_light_env);

    C3D_TexEnvSrc(environment, C3D_Both,
                  GPU_TEXTURE2, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
    C3D_TexEnvSrc(road_lighting, C3D_Both,
                  GPU_PREVIOUS, GPU_FRAGMENT_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(road_lighting, C3D_Both, GPU_MODULATE);
    C3D_TexEnvSrc(road_specular, C3D_Both,
                  GPU_PREVIOUS, GPU_FRAGMENT_SECONDARY_COLOR, 0);
    C3D_TexEnvFunc(road_specular, C3D_Both, GPU_ADD);
    C3D_TexEnvSrc(road_lightmap, C3D_Both,
                  GPU_PREVIOUS, GPU_CONSTANT, 0);
    C3D_TexEnvFunc(road_lightmap, C3D_Both, GPU_MODULATE);
    C3D_TexEnvColor(road_lightmap, render_environment_tint_colour());

    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers, track_vertex_buffer,
                sizeof(RoadVertex), 4, 0x3210);
    C3D_SetBufInfo(&render_buffers);
    RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)track_vertex_count);

    /* Restore the lightweight vertex-colour path for the world and cars. */
    render_restore_scene_state();
    C3D_TexEnvInit(road_lighting);
    C3D_TexEnvInit(road_specular);
    C3D_TexEnvInit(road_lightmap);
    C3D_BindProgram(&shader_program);
    C3D_SetAttrInfo(&render_attributes);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, projection_location,
                     &projection);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, model_view_location, &view);
    C3D_TexEnvSrc(environment, C3D_Both,
                  GPU_PRIMARY_COLOR, GPU_CONSTANT, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
    C3D_TexEnvColor(environment, render_environment_tint_colour());

    /* Permanent circuit terrain, facilities and trackside assets. */
    C3D_TexEnvSrc(environment, C3D_Both,
                  GPU_PRIMARY_COLOR, GPU_CONSTANT, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
    C3D_TexEnvColor(environment, render_environment_tint_colour());
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers, environment_vertex_buffer,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)environment_vertex_count);

    /* All visible opponent contact shadows are batched into one draw. */
    if (npc_shadow_buffer != NULL && npc_shadow_vertex_count > 0u)
    {
        C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
        C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
        BufInfo_Init(&render_buffers);
        BufInfo_Add(&render_buffers, npc_shadow_buffer,
                    sizeof(RenderVertex), 3, 0x210);
        C3D_SetBufInfo(&render_buffers);
        RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)npc_shadow_vertex_count);
    }

    /* Opponents share the indexed NSX source mesh. Their CPU-side
       transforms are built once per frame and reused by both stereo eyes. */
    if (npc_vertex_buffer != NULL && npc_lod_vertex_buffer != NULL &&
        nsx_lod_index_buffer != NULL)
    {
        const NpcState* npc_states = npc_get_states();
        for (size_t i = 0; i < npc_get_count(); i++)
        {
            if (npc_states == NULL || !npc_render_pose_valid[i])
                continue;

            BufInfo_Init(&render_buffers);
            if (npc_lod_active[i])
            {
                BufInfo_Add(&render_buffers,
                            npc_lod_vertex_buffer + i * NSX_LOD_VERTEX_COUNT,
                            sizeof(RenderVertex), 3, 0x210);
                C3D_SetBufInfo(&render_buffers);
                RENDER_DRAW_ELEMENTS(GPU_TRIANGLES, NSX_LOD_INDEX_COUNT,
                                 C3D_UNSIGNED_SHORT, nsx_lod_index_buffer);
            }
            else
            {
                BufInfo_Add(&render_buffers,
                            npc_vertex_buffer + i * NSX_VERTEX_COUNT,
                            sizeof(RenderVertex), 3, 0x210);
                C3D_SetBufInfo(&render_buffers);
                RENDER_DRAW_ELEMENTS(GPU_TRIANGLES, NSX_INDEX_COUNT,
                                 C3D_UNSIGNED_SHORT, nsx_index_buffer);
            }
        }
    }

    /* Player shadow and car remain in their own compact vertex buffer. */
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers, vertex_buffer,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)player_shadow_vertex_start);

    /* Soft-edged nested ellipses are rendered immediately below the car. */
    RENDER_DRAW_ARRAYS(GPU_TRIANGLES, (int)player_shadow_vertex_start,
                   (int)player_shadow_vertex_count);

    /* Use the original 10,010-vertex indexed mesh. Each part owns a
       disjoint vertex range, so animation updates each vertex only once. */
    C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers,
                vertex_buffer + player_car_vertex_start,
                sizeof(RenderVertex), 3, 0x210);
    C3D_SetBufInfo(&render_buffers);
    /* All ten animated parts have already been transformed into their
       final world-space positions. The audited part ranges are contiguous
       and share one material, so submit the complete indexed model once. */
    RENDER_DRAW_ELEMENTS(GPU_TRIANGLES, (int)player_car_index_count,
                     C3D_UNSIGNED_SHORT, player_car_index_buffer);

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
        RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)effect_vertex_count);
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
    initialize_cached_render_trig();
    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);

    target_left = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    target_right = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (target_left == NULL || target_right == NULL)
        return false;

    C3D_RenderTargetSetOutput(target_left, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
    C3D_RenderTargetSetOutput(target_right, GFX_TOP, GFX_RIGHT, DISPLAY_TRANSFER_FLAGS);

    if (!C3D_TexInitShadow(&shadow_texture, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE))
        return false;
    shadow_texture_ready = true;
    shadow_target = C3D_RenderTargetCreateFromTex(
        &shadow_texture, GPU_TEXFACE_2D, 0, GPU_RB_DEPTH24_STENCIL8);
    if (shadow_target == NULL)
        return false;
    C3D_TexSetFilter(&shadow_texture, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&shadow_texture, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    shadow_map_ready = true;

    vertex_shader = DVLB_ParseFile((u32*)vshader_shbin, vshader_shbin_size);
    if (vertex_shader == NULL)
        return false;

    shaderProgramInit(&shader_program);
    shader_ready = true;
    shaderProgramSetVsh(&shader_program, &vertex_shader->DVLE[0]);
    C3D_BindProgram(&shader_program);

    projection_location = shaderInstanceGetUniformLocation(
        shader_program.vertexShader, "projection");
    model_view_location = shaderInstanceGetUniformLocation(
        shader_program.vertexShader, "modelView");
    if (projection_location < 0 || model_view_location < 0)
        return false;

    road_vertex_shader = DVLB_ParseFile((u32*)road_shbin, road_shbin_size);
    if (road_vertex_shader == NULL)
        return false;

    shaderProgramInit(&road_shader_program);
    road_shader_ready = true;
    shaderProgramSetVsh(&road_shader_program, &road_vertex_shader->DVLE[0]);
    road_projection_location = shaderInstanceGetUniformLocation(
        road_shader_program.vertexShader, "projection");
    road_model_view_location = shaderInstanceGetUniformLocation(
        road_shader_program.vertexShader, "modelView");
    road_shadow_matrix_location = shaderInstanceGetUniformLocation(
        road_shader_program.vertexShader, "shadowMatrix");
    if (road_projection_location < 0 || road_model_view_location < 0 ||
        road_shadow_matrix_location < 0)
        return false;

    shadow_vertex_shader = DVLB_ParseFile(
        (u32*)shadow_shbin, shadow_shbin_size);
    if (shadow_vertex_shader == NULL)
        return false;
    shaderProgramInit(&shadow_shader_program);
    shadow_shader_ready = true;
    shaderProgramSetVsh(&shadow_shader_program, &shadow_vertex_shader->DVLE[0]);
    shadow_projection_location = shaderInstanceGetUniformLocation(
        shadow_shader_program.vertexShader, "lightViewProjection");
    if (shadow_projection_location < 0)
        return false;

    AttrInfo_Init(&road_attributes);
    AttrInfo_AddLoader(&road_attributes, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(&road_attributes, 1, GPU_FLOAT, 4);
    AttrInfo_AddLoader(&road_attributes, 2, GPU_FLOAT, 2);
    AttrInfo_AddLoader(&road_attributes, 3, GPU_FLOAT, 3);

    AttrInfo_Init(&render_attributes);
    AttrInfo_AddLoader(&render_attributes, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(&render_attributes, 1, GPU_FLOAT, 4);
    AttrInfo_AddLoader(&render_attributes, 2, GPU_FLOAT, 2);

    /* A matte directional lighting setup drives the PICA200 bump unit.
       The road keeps its baked albedo while the normal map adds small-scale
       surface relief; no extra post-process or shadow pass is involved. */
    static const C3D_Material road_material =
    {
        { 0.46f, 0.46f, 0.48f },
        { 0.68f, 0.68f, 0.70f },
        { 0.12f, 0.12f, 0.13f },
        { 0.00f, 0.00f, 0.00f },
        { 0.00f, 0.00f, 0.00f }
    };
    C3D_LightEnvInit(&road_light_env);
    C3D_LightEnvMaterial(&road_light_env, &road_material);
    C3D_LightEnvAmbient(&road_light_env, 0.62f, 0.62f, 0.66f);
    LightLut_Phong(&road_phong_lut, 8);
    C3D_LightEnvLut(&road_light_env, GPU_LUT_D0,
                    GPU_LUTINPUT_LN, false, &road_phong_lut);
    C3D_LightEnvBumpMode(&road_light_env, GPU_BUMP_AS_TANG);
    C3D_LightEnvBumpSel(&road_light_env, 1);
    C3D_LightEnvBumpNormalZ(&road_light_env, true);
    C3D_LightEnvShadowMode(
        &road_light_env, GPU_SHADOW_PRIMARY | GPU_SHADOW_ALPHA);
    C3D_LightEnvShadowSel(&road_light_env, 0);
    if (C3D_LightInit(&road_light, &road_light_env) < 0)
        return false;
    road_light_ready = true;
    C3D_LightDiffuse(&road_light, 0.78f, 0.78f, 0.82f);
    C3D_LightSpecular0(&road_light, 0.14f, 0.14f, 0.16f);
    C3D_LightSpecular1(&road_light, 0.0f, 0.0f, 0.0f);
    C3D_LightTwoSideDiffuse(&road_light, true);
    C3D_FVec road_light_position = FVec4_New(-0.36f, 0.86f, 0.36f, 0.0f);
    C3D_LightPosition(&road_light, &road_light_position);

    camera_init();
    if (!track_init())
        return false;

    if (!environment_init())
        return false;

    const EnvironmentVertex* environment_mesh = environment_get_vertices();
    environment_vertex_count = environment_get_vertex_count();
    const TrackVertex* track_mesh = track_get_vertices();
    track_vertex_count = track_get_vertex_count();
    if (environment_mesh == NULL || environment_vertex_count == 0u ||
        track_mesh == NULL || track_vertex_count == 0u ||
        (track_vertex_count % 3u) != 0u)
        return false;

    /* Build one global static map from the registered environment casters.
       Bake it into terrain first; the temporary map is kept until road
       vertices have also sampled it. */
    if (build_static_scene_shadow_map(
            track_mesh, track_vertex_count,
            environment_mesh, environment_vertex_count))
        environment_bake_ground_shadows(sample_static_shadow_strength);

    environment_vertex_buffer = (RenderVertex*)linearAlloc(
        environment_vertex_count * sizeof(RenderVertex));
    if (environment_vertex_buffer == NULL)
        return false;

    for (size_t i = 0; i < environment_vertex_count; i++)
    {
        memcpy(environment_vertex_buffer[i].position,
               environment_mesh[i].position,
               sizeof(environment_mesh[i].position));
        memcpy(environment_vertex_buffer[i].color,
               environment_mesh[i].color,
               sizeof(environment_mesh[i].color));
        environment_vertex_buffer[i].texcoord[0] = 0.0f;
        environment_vertex_buffer[i].texcoord[1] = 0.0f;
    }
    GSPGPU_FlushDataCache(
        environment_vertex_buffer,
        (u32)(environment_vertex_count * sizeof(RenderVertex)));

    track_vertex_buffer = (RoadVertex*)linearAlloc(
        track_vertex_count * sizeof(RoadVertex));
    if (track_vertex_buffer == NULL)
        return false;

    /* Bake the previous track lightmap into vertex colour. This keeps
       its edge/curvature shading while freeing texture unit 0 for shadows. */
    float curve_shade[ROAD_LIGHTMAP_HEIGHT];
    const float road_length = track_get_length();
    for (unsigned y = 0; y < ROAD_LIGHTMAP_HEIGHT; y++)
    {
        const float along = (float)y /
            (float)(ROAD_LIGHTMAP_HEIGHT - 1u);
        TrackPose sample;
        curve_shade[y] = 1.0f;
        if (track_sample(road_length * along, 0.0f, &sample))
            curve_shade[y] = 1.0f -
                fminf(fabsf(sample.curvature) * 2.5f, 0.08f);
    }

    /* The track mesh is a triangle list. Build one stable, upward-facing
       world normal per triangle for the road light-environment shader. */
    for (size_t i = 0; i < track_vertex_count; i += 3u)
    {
        const TrackVertex* a = &track_mesh[i + 0u];
        const TrackVertex* b = &track_mesh[i + 1u];
        const TrackVertex* c = &track_mesh[i + 2u];
        const float abx = b->position[0] - a->position[0];
        const float aby = b->position[1] - a->position[1];
        const float abz = b->position[2] - a->position[2];
        const float acx = c->position[0] - a->position[0];
        const float acy = c->position[1] - a->position[1];
        const float acz = c->position[2] - a->position[2];
        float nx = aby * acz - abz * acy;
        float ny = abz * acx - abx * acz;
        float nz = abx * acy - aby * acx;
        const float normal_length = sqrtf(nx * nx + ny * ny + nz * nz);
        if (normal_length > 0.0001f)
        {
            nx /= normal_length;
            ny /= normal_length;
            nz /= normal_length;
        }
        else
        {
            nx = 0.0f;
            ny = 1.0f;
            nz = 0.0f;
        }
        if (ny < 0.0f)
        {
            nx = -nx;
            ny = -ny;
            nz = -nz;
        }

        for (unsigned vertex = 0; vertex < 3u; vertex++)
        {
            const TrackVertex* source = &track_mesh[i + vertex];
            RoadVertex* output = &track_vertex_buffer[i + vertex];
            memcpy(output->position, source->position,
                   sizeof(output->position));
            memcpy(output->color, source->color, sizeof(output->color));
            memcpy(output->texcoord, source->texcoord,
                   sizeof(output->texcoord));

            const float across = fabsf(
                source->track_uv[0] - 0.5f) * 2.0f;
            const float along = fminf(fmaxf(
                source->track_uv[1], 0.0f), 1.0f);
            const float row = along * (float)(ROAD_LIGHTMAP_HEIGHT - 1u);
            const unsigned row0 = (unsigned)row;
            const unsigned row1 = row0 + 1u < ROAD_LIGHTMAP_HEIGHT
                ? row0 + 1u : row0;
            const float row_fraction = row - (float)row0;
            const float curve = curve_shade[row0] +
                (curve_shade[row1] - curve_shade[row0]) * row_fraction;
            const float edge = 1.0f - 0.16f * across * across;
            const float subtle = 0.985f +
                0.015f * sinf(along * 6.28318530718f * 8.0f);
            const float illumination = fminf(fmaxf(
                edge * curve * subtle, 0.72f), 1.0f);
            const float static_shadow = sample_static_shadow_strength(
                source->position);
            const float shadow_illumination = 1.0f - static_shadow;
            output->color[0] *= illumination * shadow_illumination;
            output->color[1] *= illumination * shadow_illumination;
            output->color[2] *= illumination * shadow_illumination;

            output->normal[0] = nx;
            output->normal[1] = ny;
            output->normal[2] = nz;
        }
    }

    GSPGPU_FlushDataCache(
        track_vertex_buffer,
        (u32)(track_vertex_count * sizeof(RoadVertex)));

    if (static_shadow_texture_ready)
    {
        C3D_TexDelete(&static_shadow_texture);
        static_shadow_texture_ready = false;
        static_shadow_projection.ready = false;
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

    if (!C3D_TexInit(&asphalt_normal_texture, 128, 128, GPU_RGB8))
        return false;
    asphalt_normal_texture_ready = true;

    /* A subtle seamless tangent-space normal map adds asphalt aggregate and
       fine surface relief. Pixels are written in PICA200's 8x8 Morton layout. */
    u8* normal_pixels = (u8*)asphalt_normal_texture.data;
    for (unsigned y = 0; y < 128; y++)
    {
        for (unsigned x = 0; x < 128; x++)
        {
            const float u = (float)x / 128.0f;
            const float v = (float)y / 128.0f;
            const float phase_u = 6.28318530718f * 14.0f * u +
                0.8f * sinf(6.28318530718f * 4.0f * v);
            const float phase_v = 6.28318530718f * 9.0f * v +
                0.6f * sinf(6.28318530718f * 5.0f * u);
            const float dh_du =
                0.02f * 6.28318530718f * 14.0f * cosf(phase_u) +
                0.012f * 0.6f * 6.28318530718f * 5.0f *
                    cosf(phase_v) * cosf(6.28318530718f * 5.0f * u);
            const float dh_dv =
                0.02f * 0.8f * 6.28318530718f * 4.0f *
                    cosf(phase_u) * cosf(6.28318530718f * 4.0f * v) +
                0.012f * 6.28318530718f * 9.0f * cosf(phase_v);
            float nx = -dh_du * 0.18f;
            float ny = -dh_dv * 0.18f;
            float nz = 1.0f;
            const float length = sqrtf(nx * nx + ny * ny + nz * nz);
            nx /= length;
            ny /= length;
            nz /= length;

            const unsigned morton =
                (x & 1u) | ((y & 1u) << 1) |
                ((x & 2u) << 1) | ((y & 2u) << 2) |
                ((x & 4u) << 2) | ((y & 4u) << 3);
            const unsigned block = (y >> 3) * 16u + (x >> 3);
            const size_t pixel = (size_t)(block * 64u + morton) * 3u;
            normal_pixels[pixel + 0u] =
                (u8)((nx * 0.5f + 0.5f) * 255.0f);
            normal_pixels[pixel + 1u] =
                (u8)((ny * 0.5f + 0.5f) * 255.0f);
            normal_pixels[pixel + 2u] =
                (u8)((nz * 0.5f + 0.5f) * 255.0f);
        }
    }
    C3D_TexFlush(&asphalt_normal_texture);
    C3D_TexSetFilter(&asphalt_normal_texture, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&asphalt_normal_texture, GPU_REPEAT, GPU_REPEAT);

    if (!build_player_car() || scene_vertex_count == 0)
        return false;

    build_npc_color_variants();
    build_npc_lod_color_variants();
    if (!build_npc_vertex_animation_maps())
        return false;
    memset(npc_lod_active, 0, sizeof(npc_lod_active));

    npc_vertex_buffer = (RenderVertex*)linearAlloc(
        NPC_OPPONENT_COUNT * NSX_VERTEX_COUNT * sizeof(RenderVertex));
    if (npc_vertex_buffer == NULL)
        return false;

    npc_lod_vertex_buffer = (RenderVertex*)linearAlloc(
        NPC_OPPONENT_COUNT * NSX_LOD_VERTEX_COUNT * sizeof(RenderVertex));
    if (npc_lod_vertex_buffer == NULL)
        return false;

    player_shadow_lod_buffer = (RenderVertex*)linearAlloc(
        player_car_lod_vertex_count * sizeof(RenderVertex));
    if (player_shadow_lod_buffer == NULL)
        return false;

    npc_shadow_buffer = (RenderVertex*)linearAlloc(
        NPC_OPPONENT_COUNT * 24u * 12u * sizeof(RenderVertex));
    if (npc_shadow_buffer == NULL)
        return false;

    sky_buffer = (RenderVertex*)linearAlloc(
        12u * sizeof(RenderVertex));
    if (sky_buffer == NULL)
        return false;

    static const float sky_positions[12][3] = {
        { -1.0f,  1.0f, -0.5f }, { -1.0f,  0.10f, -0.5f },
        {  1.0f,  0.10f, -0.5f }, { -1.0f,  1.0f, -0.5f },
        {  1.0f,  0.10f, -0.5f }, {  1.0f,  1.0f, -0.5f },
        { -1.0f,  0.10f, -0.5f }, { -1.0f, -1.0f, -0.5f },
        {  1.0f, -1.0f, -0.5f }, { -1.0f,  0.10f, -0.5f },
        {  1.0f, -1.0f, -0.5f }, {  1.0f,  0.10f, -0.5f }
    };
    static const float sky_palettes[4][3][3] = {
        /* North Ridge: clear, saturated blue with a cool pale horizon. */
        {
            { 0.16f, 0.31f, 0.55f },
            { 0.34f, 0.52f, 0.68f },
            { 0.67f, 0.73f, 0.74f }
        },
        /* Long Beach: coastal cyan light with warm marine haze. */
        {
            { 0.15f, 0.34f, 0.56f },
            { 0.39f, 0.61f, 0.71f },
            { 0.82f, 0.77f, 0.66f }
        },
        /* Laguna Seca: dry California light and a warmer horizon. */
        {
            { 0.18f, 0.31f, 0.49f },
            { 0.48f, 0.56f, 0.62f },
            { 0.82f, 0.68f, 0.50f }
        },
        /* Silverpine: cooler high-altitude blue with a crisp pale ridge horizon. */
        {
            { 0.12f, 0.25f, 0.45f },
            { 0.31f, 0.47f, 0.62f },
            { 0.68f, 0.76f, 0.80f }
        }
    };
    unsigned sky_palette = 0u;
    const char* track_id = track_get_id();
    if (track_id != NULL && strcmp(track_id, "long_beach_1983") == 0)
        sky_palette = 1u;
    else if (track_id != NULL && strcmp(track_id, "laguna_seca_1987") == 0)
        sky_palette = 2u;
    else if (track_id != NULL && strcmp(track_id, "silverpine_pass") == 0)
        sky_palette = 3u;

    for (unsigned i = 0; i < 12u; i++)
    {
        const float* color = sky_palettes[sky_palette][sky_band[i]];
        sky_buffer[i].position[0] = sky_positions[i][0];
        sky_buffer[i].position[1] = sky_positions[i][1];
        sky_buffer[i].position[2] = sky_positions[i][2];
        sky_buffer[i].color[0] = color[0];
        sky_buffer[i].color[1] = color[1];
        sky_buffer[i].color[2] = color[2];
        sky_day_colors[i][0] = color[0];
        sky_day_colors[i][1] = color[1];
        sky_day_colors[i][2] = color[2];
        sky_buffer[i].color[3] = 1.0f;
        sky_buffer[i].texcoord[0] = 0.0f;
        sky_buffer[i].texcoord[1] = 0.0f;
    }
    GSPGPU_FlushDataCache(sky_buffer, 12u * sizeof(RenderVertex));

    effect_buffer = (RenderVertex*)linearAlloc(
        MAX_EFFECT_VERTICES * sizeof(RenderVertex));
    if (effect_buffer == NULL)
        return false;

    vertex_buffer = (RenderVertex*)linearAlloc(scene_vertex_count * sizeof(RenderVertex));
    if (vertex_buffer == NULL)
        return false;

    memcpy(vertex_buffer, scene_vertices, scene_vertex_count * sizeof(RenderVertex));
    GSPGPU_FlushDataCache(
        vertex_buffer, (u32)(scene_vertex_count * sizeof(RenderVertex)));

    nsx_index_buffer = (uint16_t*)linearAlloc(
        NSX_INDEX_COUNT * sizeof(uint16_t));
    if (nsx_index_buffer == NULL)
        return false;
    memcpy(nsx_index_buffer, nsx_indices,
           NSX_INDEX_COUNT * sizeof(uint16_t));
    GSPGPU_FlushDataCache(
        nsx_index_buffer, (u32)(NSX_INDEX_COUNT * sizeof(uint16_t)));

    nsx_lod_index_buffer = (uint16_t*)linearAlloc(
        NSX_LOD_INDEX_COUNT * sizeof(uint16_t));
    if (nsx_lod_index_buffer == NULL)
        return false;
    memcpy(nsx_lod_index_buffer, nsx_lod_indices,
           NSX_LOD_INDEX_COUNT * sizeof(uint16_t));
    GSPGPU_FlushDataCache(
        nsx_lod_index_buffer,
        (u32)(NSX_LOD_INDEX_COUNT * sizeof(uint16_t)));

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


void render_set_player_color(NpcColor color)
{
    if ((unsigned)color < NPC_TRAFFIC_COLOR_COUNT && player_car_color != color)
    {
        player_car_color = color;
        player_vertex_attributes_dirty = true;
    }
}

static void update_sky_environment(void)
{
    static const float night_colours[3][3] = {
        { 0.012f, 0.020f, 0.055f },
        { 0.035f, 0.048f, 0.085f },
        { 0.055f, 0.075f, 0.13f }
    };
    static const float dusk_horizon[3] = { 0.78f, 0.36f, 0.19f };
    const EnvironmentState* state = environment_state_get();
    if (state == NULL || sky_buffer == NULL)
        return;

    const float cloud_dim = 1.0f - state->cloud_cover * 0.24f;
    const float rain_dim = 1.0f - state->rain_intensity * 0.10f;
    const float overcast = state->cloud_cover * 0.30f;
    for (unsigned i = 0u; i < 12u; i++)
    {
        const unsigned band = sky_band[i];
        for (unsigned channel = 0u; channel < 3u; channel++)
        {
            float colour = night_colours[band][channel] +
                (sky_day_colors[i][channel] -
                 night_colours[band][channel]) * state->daylight;
            if (state->preset == ENVIRONMENT_PRESET_DUSK && band == 2u)
                colour += (dusk_horizon[channel] - colour) * 0.58f;
            const float grey = 0.22f + (float)channel * 0.025f;
            colour = (colour * (1.0f - overcast) +
                      grey * overcast) * cloud_dim * rain_dim;
            sky_buffer[i].color[channel] = fminf(
                fmaxf(colour, 0.0f), 1.0f);
        }
    }
    GSPGPU_FlushDataCache(sky_buffer, 12u * sizeof(RenderVertex));
}

void render_draw(float slider)
{
    memset(&render_stats, 0, sizeof(render_stats));
    render_stats.environment_vertices = (uint32_t)environment_vertex_count;
    render_stats.track_vertices = (uint32_t)track_vertex_count;
    size_t shadow_caster_count = 0u;
    (void)environment_get_shadow_casters(&shadow_caster_count);
    render_stats.shadow_casters = (uint32_t)shadow_caster_count;

    const float iod = slider / 3.0f;
    TrackPose player_pose;
    const bool player_pose_valid = vehicle_get_track_pose(&player_pose);
    update_player_car_transform(player_pose_valid ? &player_pose : NULL);
    update_npc_car_transforms(player_pose_valid ? &player_pose : NULL);
    update_sky_environment();
    if (player_pose_valid)
    {
        update_speed_effects(&player_pose, vehicle_get_state());
        render_stats.effect_vertices = (uint32_t)effect_vertex_count;
        update_car_shadow_map(&player_pose);
    }

    render_draw_eye(target_left, -iod,
                    player_pose_valid ? &player_pose : NULL);

    /* At zero slider, the left-eye image is also the correct 2D image. */
    if (iod > 0.0f)
        render_draw_eye(target_right, iod,
                        player_pose_valid ? &player_pose : NULL);

    /* Keep Citro2D's HUD outside the 3D distance-fog state. */
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
    C3D_FogLutBind(NULL);
    C3D_DepthMap(true, -1.0f, 0.0f);
    diagnostics_set_render_stats(&render_stats);
}

const RenderStats* render_get_stats(void)
{
    return &render_stats;
}

void render_exit(void)
{
    /* render_init can fail before C3D_Init succeeds. Never issue GPU state
       commands unless the Citro3D service was actually initialized. */
    if (citro3d_ready)
    {
        C3D_FragOpMode(GPU_FRAGOPMODE_GL);
        C3D_LightEnvBind(NULL);
        C3D_TexShadowParams(false, 0.0f);
    }
    environment_exit();
    track_exit();
    npc_render_buffers_initialized = false;
    player_vertex_attributes_dirty = true;
    memset(&render_stats, 0, sizeof(render_stats));

    if (shadow_target != NULL)
    {
        C3D_RenderTargetDelete(shadow_target);
        shadow_target = NULL;
    }
    if (shadow_texture_ready)
    {
        C3D_TexDelete(&shadow_texture);
        shadow_texture_ready = false;
    }
    shadow_map_ready = false;

    if (static_shadow_texture_ready)
    {
        C3D_TexDelete(&static_shadow_texture);
        static_shadow_texture_ready = false;
        static_shadow_projection.ready = false;
    }

    if (environment_vertex_buffer != NULL)
    {
        linearFree(environment_vertex_buffer);
        environment_vertex_buffer = NULL;
        environment_vertex_count = 0;
    }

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
    if (asphalt_normal_texture_ready)
    {
        C3D_TexDelete(&asphalt_normal_texture);
        asphalt_normal_texture_ready = false;
    }
    if (npc_vertex_buffer != NULL)
    {
        linearFree(npc_vertex_buffer);
        npc_vertex_buffer = NULL;
    }
    if (npc_lod_vertex_buffer != NULL)
    {
        linearFree(npc_lod_vertex_buffer);
        npc_lod_vertex_buffer = NULL;
    }
    if (player_shadow_lod_buffer != NULL)
    {
        linearFree(player_shadow_lod_buffer);
        player_shadow_lod_buffer = NULL;
    }
    if (npc_shadow_buffer != NULL)
    {
        linearFree(npc_shadow_buffer);
        npc_shadow_buffer = NULL;
    }
    npc_shadow_vertex_count = 0;

    if (sky_buffer != NULL)
    {
        linearFree(sky_buffer);
        sky_buffer = NULL;
    }

    if (effect_buffer != NULL)
    {
        linearFree(effect_buffer);
        effect_buffer = NULL;
        effect_vertex_count = 0;
    }

    if (nsx_index_buffer != NULL)
    {
        linearFree(nsx_index_buffer);
        nsx_index_buffer = NULL;
    }
    if (nsx_lod_index_buffer != NULL)
    {
        linearFree(nsx_lod_index_buffer);
        nsx_lod_index_buffer = NULL;
    }
    if (player_car_index_buffer != NULL)
    {
        linearFree(player_car_index_buffer);
        player_car_index_buffer = NULL;
    }
    if (player_car_lod_index_buffer != NULL)
    {
        linearFree(player_car_lod_index_buffer);
        player_car_lod_index_buffer = NULL;
    }
    player_car_mesh = NULL;
    player_car_index_count = 0u;
    player_car_lod_index_count = 0u;
    player_car_lod_vertex_count = 0u;

    if (vertex_buffer != NULL)
    {
        linearFree(vertex_buffer);
        vertex_buffer = NULL;
    }

    if (road_light_ready)
    {
        C3D_LightEnvBind(NULL);
        road_light_ready = false;
    }

    if (road_shader_ready)
    {
        shaderProgramFree(&road_shader_program);
        road_shader_ready = false;
    }
    if (shadow_shader_ready)
    {
        shaderProgramFree(&shadow_shader_program);
        shadow_shader_ready = false;
    }
    if (shadow_vertex_shader != NULL)
    {
        DVLB_Free(shadow_vertex_shader);
        shadow_vertex_shader = NULL;
    }
    if (road_vertex_shader != NULL)
    {
        DVLB_Free(road_vertex_shader);
        road_vertex_shader = NULL;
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
        C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
        C3D_FogLutBind(NULL);
        C3D_Fini();
        citro3d_ready = false;
    }
}
