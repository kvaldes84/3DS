#include <3ds.h>
#include <citro3d.h>
#include <string.h>

#include "render.h"
#include "camera.h"
#include "track.h"
#include "vehicle.h"
#include "vshader_shbin.h"

#define CLEAR_COLOR 0x68B0D8FF
#define MAX_SCENE_VERTICES 4096

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

typedef struct
{
    float position[3];
    float color[4];
} RenderVertex;

static RenderVertex scene_vertices[MAX_SCENE_VERTICES];
static size_t scene_vertex_count = 0;
static size_t player_car_vertex_start = 0;
static size_t player_car_vertex_count = 0;

static DVLB_s* vertex_shader = NULL;
static shaderProgram_s shader_program;
static C3D_RenderTarget* target_left = NULL;
static C3D_RenderTarget* target_right = NULL;
static RenderVertex* vertex_buffer = NULL;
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
}

static void add_triangle(float ax, float ay, float az,
                         float bx, float by, float bz,
                         float cx, float cy, float cz,
                         float red, float green, float blue)
{
    if (scene_vertex_count + 3 > MAX_SCENE_VERTICES)
        return;

    add_vertex(ax, ay, az, red, green, blue);
    add_vertex(bx, by, bz, red, green, blue);
    add_vertex(cx, cy, cz, red, green, blue);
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

static void add_tree(float center_x, float z, float height, float scale)
{
    const float ground = -1.045f;
    const float trunk_half = 0.09f * scale;
    const float trunk_top = ground + height * 0.42f;

    /* Flat billboard trunk, followed by three layered foliage tiers. */
    add_quad(center_x - trunk_half, ground, z,
             center_x + trunk_half, ground, z,
             center_x + trunk_half, trunk_top, z,
             center_x - trunk_half, trunk_top, z,
             0.34f, 0.20f, 0.10f);

    add_triangle(center_x, ground + height, z,
                 center_x - height * 0.31f, trunk_top - height * 0.05f, z,
                 center_x + height * 0.31f, trunk_top - height * 0.05f, z,
                 0.08f, 0.36f, 0.20f);

    add_triangle(center_x, ground + height * 0.79f, z - 0.015f,
                 center_x - height * 0.28f, ground + height * 0.34f, z - 0.015f,
                 center_x + height * 0.28f, ground + height * 0.34f, z - 0.015f,
                 0.10f, 0.43f, 0.22f);

    add_triangle(center_x, ground + height * 0.58f, z - 0.03f,
                 center_x - height * 0.24f, ground + height * 0.20f, z - 0.03f,
                 center_x + height * 0.24f, ground + height * 0.20f, z - 0.03f,
                 0.14f, 0.49f, 0.25f);
}

static void build_scene(void)
{
    scene_vertex_count = 0;

    /* Background ground and distant hills. */
    add_quad(-80.0f, -1.075f, -3.0f,
              80.0f, -1.075f, -3.0f,
              80.0f, -1.075f, -75.0f,
             -80.0f, -1.075f, -75.0f,
             0.19f, 0.43f, 0.24f);

    add_triangle(-35.0f, -1.0f, -42.0f,
                 -20.0f,  3.2f, -42.0f,
                  -5.0f, -1.0f, -42.0f,
                 0.30f, 0.48f, 0.43f);
    add_triangle(-20.0f, -1.0f, -43.0f,
                  -4.0f,  2.2f, -43.0f,
                  12.0f, -1.0f, -43.0f,
                 0.35f, 0.53f, 0.46f);
    add_triangle(4.0f, -1.0f, -44.0f,
                 21.0f, 3.6f, -44.0f,
                 38.0f, -1.0f, -44.0f,
                 0.28f, 0.45f, 0.40f);

    /* Append the data-driven closed-loop track mesh. */
    const TrackVertex* track_mesh = track_get_vertices();
    const size_t track_count = track_get_vertex_count();
    if (track_mesh != NULL && track_count <=
        (MAX_SCENE_VERTICES - scene_vertex_count))
    {
        for (size_t i = 0; i < track_count; i++)
        {
            add_vertex(
                track_mesh[i].position[0],
                track_mesh[i].position[1],
                track_mesh[i].position[2],
                track_mesh[i].color[0],
                track_mesh[i].color[1],
                track_mesh[i].color[2]
            );
        }
    }

    /* Initial roadside props flank the start straight. */
    add_tree(-4.15f, -8.0f, 2.55f, 1.0f);
    add_tree( 4.35f, -8.8f, 2.75f, 1.05f);
    add_tree(-6.20f, -15.0f, 2.75f, 0.95f);
    add_tree( 6.50f, -16.5f, 2.55f, 0.90f);
    add_tree(-9.10f, -27.0f, 2.50f, 0.82f);
    add_tree( 9.45f, -29.0f, 2.70f, 0.85f);

    /* Player car silhouette is stored in track-local coordinates. */
    player_car_vertex_start = scene_vertex_count;
    add_quad(-0.70f, -0.96f, -3.70f,
             -0.52f, -0.96f, -3.70f,
             -0.52f, -0.56f, -3.70f,
             -0.70f, -0.56f, -3.70f,
             0.055f, 0.060f, 0.070f);
    add_quad(0.52f, -0.96f, -3.70f,
             0.70f, -0.96f, -3.70f,
             0.70f, -0.56f, -3.70f,
             0.52f, -0.56f, -3.70f,
             0.055f, 0.060f, 0.070f);

    add_quad(-0.64f, -0.91f, -3.88f,
              0.64f, -0.91f, -3.88f,
              0.58f, -0.50f, -4.02f,
             -0.58f, -0.50f, -4.02f,
             0.78f, 0.10f, 0.09f);

    add_quad(-0.67f, -0.91f, -3.84f,
              0.67f, -0.91f, -3.84f,
              0.64f, -0.82f, -3.84f,
             -0.64f, -0.82f, -3.84f,
             0.35f, 0.055f, 0.045f);

    add_quad(-0.43f, -0.52f, -4.04f,
              0.43f, -0.52f, -4.04f,
              0.31f, -0.13f, -4.34f,
             -0.31f, -0.13f, -4.34f,
             0.16f, 0.23f, 0.29f);
    add_quad(-0.34f, -0.48f, -4.025f,
              0.34f, -0.48f, -4.025f,
              0.25f, -0.19f, -4.32f,
             -0.25f, -0.19f, -4.32f,
             0.30f, 0.57f, 0.68f);

    add_quad(-0.55f, -0.64f, -3.82f,
             -0.36f, -0.64f, -3.82f,
             -0.36f, -0.57f, -3.82f,
             -0.55f, -0.57f, -3.82f,
             1.00f, 0.72f, 0.34f);
    add_quad(0.36f, -0.64f, -3.82f,
             0.55f, -0.64f, -3.82f,
             0.55f, -0.57f, -3.82f,
             0.36f, -0.57f, -3.82f,
             1.00f, 0.72f, 0.34f);
    add_quad(-0.18f, -0.78f, -3.815f,
              0.18f, -0.78f, -3.815f,
              0.18f, -0.70f, -3.815f,
             -0.18f, -0.70f, -3.815f,
             0.82f, 0.80f, 0.72f);
    add_quad(-0.54f, -0.48f, -4.02f,
              0.54f, -0.48f, -4.02f,
              0.50f, -0.43f, -4.10f,
             -0.50f, -0.43f, -4.10f,
             0.55f, 0.055f, 0.045f);

    player_car_vertex_count = scene_vertex_count - player_car_vertex_start;

    TrackPose start_pose;
    if (track_sample(0.0f, 0.0f, &start_pose))
    {
        for (size_t i = 0; i < player_car_vertex_count; i++)
        {
            RenderVertex* vertex =
                &scene_vertices[player_car_vertex_start + i];
            const float dx = vertex->position[0] - start_pose.position[0];
            const float dy = vertex->position[1] - start_pose.position[1];
            const float dz = vertex->position[2] - start_pose.position[2];

            const float local_right =
                dx * start_pose.right[0] + dz * start_pose.right[2];
            const float local_forward =
                dx * start_pose.forward[0] + dz * start_pose.forward[2];

            vertex->position[0] = local_right;
            vertex->position[1] = dy;
            vertex->position[2] = local_forward;
        }
    }
}

static void update_player_car_transform(void)
{
    if (vertex_buffer == NULL || player_car_vertex_count == 0)
        return;

    TrackPose pose;
    if (!vehicle_get_track_pose(&pose))
        return;

    for (size_t i = 0; i < player_car_vertex_count; i++)
    {
        const size_t index = player_car_vertex_start + i;
        const RenderVertex* local = &scene_vertices[index];
        RenderVertex* world = &vertex_buffer[index];

        world->position[0] = pose.position[0] +
            pose.right[0] * local->position[0] +
            pose.forward[0] * local->position[2];
        world->position[1] = pose.position[1] + local->position[1];
        world->position[2] = pose.position[2] +
            pose.right[2] * local->position[0] +
            pose.forward[2] * local->position[2];
    }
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
    C3D_DrawArrays(GPU_TRIANGLES, 0, (int)scene_vertex_count);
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

    camera_init();
    if (!track_init())
        return false;

    build_scene();
    if (scene_vertex_count == 0)
        return false;

    vertex_buffer = (RenderVertex*)linearAlloc(scene_vertex_count * sizeof(RenderVertex));
    if (vertex_buffer == NULL)
        return false;

    memcpy(vertex_buffer, scene_vertices, scene_vertex_count * sizeof(RenderVertex));

    BufInfo_Init(&render_buffers);
    BufInfo_Add(&render_buffers, vertex_buffer, sizeof(RenderVertex), 2, 0x10);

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

    render_draw_eye(target_left, -iod);

    /* At zero slider, the left-eye image is also the correct 2D image. */
    if (iod > 0.0f)
        render_draw_eye(target_right, iod);
}

void render_exit(void)
{
    track_exit();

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
