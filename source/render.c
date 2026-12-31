#include <3ds.h>
#include <citro3d.h>
#include <string.h>

#include "render.h"
#include "camera.h"
#include "track.h"
#include "vehicle.h"
#include "environment.h"
#include "vshader_shbin.h"

#define CLEAR_COLOR 0x68B0D8FF
#define MAX_SCENE_VERTICES 16384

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

static void build_scene(void)
{
    scene_vertex_count = 0;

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

    /* Stylized 3D sports car, authored in vehicle-local coordinates.
       The body sits just above the road; negative Z is behind the vehicle. */
    player_car_vertex_start = scene_vertex_count;

    /* Main lower body and sculpted side panels. */
    add_quad(-0.62f, 0.10f, -2.62f,
             -0.62f, 0.43f, -2.62f,
             -0.62f, 0.43f, -4.72f,
             -0.62f, 0.10f, -4.72f,
             0.63f, 0.075f, 0.055f);
    add_quad(0.62f, 0.10f, -4.72f,
             0.62f, 0.43f, -4.72f,
             0.62f, 0.43f, -2.62f,
             0.62f, 0.10f, -2.62f,
             0.78f, 0.10f, 0.07f);

    /* Hood, rear deck and lower bumper faces. */
    add_quad(-0.62f, 0.43f, -2.62f,
              0.62f, 0.43f, -2.62f,
              0.56f, 0.47f, -3.48f,
             -0.56f, 0.47f, -3.48f,
             0.86f, 0.12f, 0.075f);
    add_quad(-0.58f, 0.43f, -4.35f,
              0.58f, 0.43f, -4.35f,
              0.62f, 0.38f, -4.72f,
             -0.62f, 0.38f, -4.72f,
             0.67f, 0.085f, 0.065f);
    add_quad(-0.58f, 0.10f, -2.60f,
              0.58f, 0.10f, -2.60f,
              0.58f, 0.31f, -2.60f,
             -0.58f, 0.31f, -2.60f,
             0.28f, 0.30f, 0.28f);
    add_quad(0.58f, 0.10f, -4.74f,
             -0.58f, 0.10f, -4.74f,
             -0.58f, 0.30f, -4.74f,
              0.58f, 0.30f, -4.74f,
             0.30f, 0.035f, 0.035f);

    /* Sloped windshield, roof and rear glass. */
    add_quad(-0.56f, 0.47f, -3.48f,
              0.56f, 0.47f, -3.48f,
              0.39f, 0.82f, -3.88f,
             -0.39f, 0.82f, -3.88f,
             0.12f, 0.22f, 0.27f);
    add_quad(-0.39f, 0.82f, -3.88f,
              0.39f, 0.82f, -3.88f,
              0.37f, 0.82f, -4.34f,
             -0.37f, 0.82f, -4.34f,
             0.88f, 0.11f, 0.075f);
    add_quad(-0.37f, 0.82f, -4.34f,
              0.37f, 0.82f, -4.34f,
              0.55f, 0.43f, -4.55f,
             -0.55f, 0.43f, -4.55f,
             0.10f, 0.19f, 0.23f);

    /* Cabin side glass and door trim. */
    add_quad(-0.625f, 0.46f, -3.54f,
             -0.625f, 0.77f, -3.90f,
             -0.625f, 0.77f, -4.30f,
             -0.625f, 0.44f, -4.48f,
             0.10f, 0.20f, 0.25f);
    add_quad(0.625f, 0.46f, -3.54f,
             0.625f, 0.44f, -4.48f,
             0.625f, 0.77f, -4.30f,
             0.625f, 0.77f, -3.90f,
             0.13f, 0.24f, 0.29f);
    add_quad(-0.63f, 0.14f, -3.82f,
             -0.63f, 0.39f, -3.82f,
             -0.63f, 0.39f, -4.05f,
             -0.63f, 0.14f, -4.05f,
             0.94f, 0.29f, 0.11f);
    add_quad(0.63f, 0.14f, -4.05f,
             0.63f, 0.39f, -4.05f,
             0.63f, 0.39f, -3.82f,
             0.63f, 0.14f, -3.82f,
             0.94f, 0.29f, 0.11f);

    /* Four dark tires with visible metallic hubs. */
    const float wheel_z[2] = { -3.02f, -4.30f };
    for (unsigned wheel = 0; wheel < 2; wheel++)
    {
        const float z = wheel_z[wheel];
        add_quad(-0.73f, 0.07f, z - 0.22f,
                 -0.73f, 0.07f, z + 0.22f,
                 -0.73f, 0.44f, z + 0.22f,
                 -0.73f, 0.44f, z - 0.22f,
                 0.035f, 0.040f, 0.045f);
        add_quad(0.73f, 0.07f, z + 0.22f,
                 0.73f, 0.07f, z - 0.22f,
                 0.73f, 0.44f, z - 0.22f,
                 0.73f, 0.44f, z + 0.22f,
                 0.035f, 0.040f, 0.045f);
        add_quad(-0.745f, 0.17f, z - 0.12f,
                 -0.745f, 0.17f, z + 0.12f,
                 -0.745f, 0.34f, z + 0.12f,
                 -0.745f, 0.34f, z - 0.12f,
                 0.60f, 0.62f, 0.64f);
        add_quad(0.745f, 0.17f, z + 0.12f,
                 0.745f, 0.17f, z - 0.12f,
                 0.745f, 0.34f, z - 0.12f,
                 0.745f, 0.34f, z + 0.12f,
                 0.60f, 0.62f, 0.64f);
    }

    /* Headlights, rear lamps, mirrors and a contrasting roof stripe. */
    add_quad(-0.48f, 0.34f, -2.615f,
              -0.22f, 0.34f, -2.615f,
              -0.22f, 0.41f, -2.615f,
             -0.48f, 0.41f, -2.615f,
             1.00f, 0.84f, 0.55f);
    add_quad(0.22f, 0.34f, -2.615f,
              0.48f, 0.34f, -2.615f,
              0.48f, 0.41f, -2.615f,
              0.22f, 0.41f, -2.615f,
             1.00f, 0.84f, 0.55f);
    add_quad(-0.48f, 0.32f, -4.755f,
              -0.18f, 0.32f, -4.755f,
              -0.18f, 0.40f, -4.755f,
             -0.48f, 0.40f, -4.755f,
             1.00f, 0.035f, 0.025f);
    add_quad(0.18f, 0.32f, -4.755f,
              0.48f, 0.32f, -4.755f,
              0.48f, 0.40f, -4.755f,
              0.18f, 0.40f, -4.755f,
             1.00f, 0.035f, 0.025f);
    add_quad(-0.11f, 0.476f, -2.78f,
              0.11f, 0.476f, -2.78f,
              0.10f, 0.484f, -3.38f,
             -0.10f, 0.484f, -3.38f,
             1.00f, 0.76f, 0.36f);

    player_car_vertex_count = scene_vertex_count - player_car_vertex_start;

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
    if (!environment_init())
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
    environment_exit();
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
