#include <3ds.h>
#include <citro3d.h>
#include <string.h>

#include "render.h"
#include "vshader_shbin.h"

#define CLEAR_COLOR 0x68B0D8FF

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

typedef struct
{
    float position[3];
    float color[4];
} RenderVertex;

#define V(px, py, pz, cr, cg, cb) \
    {{px, py, pz}, {cr, cg, cb, 1.0f}}

/*
 * A deliberately small, static 3D test scene:
 * a receding road, lane markings, roadside terrain and a simple player-car
 * silhouette. These are renderer test meshes, not final game assets.
 */
static const RenderVertex scene_vertices[] =
{
    /* Road surface */
    V(-1.35f, -1.05f, -3.0f, 0.18f, 0.19f, 0.22f),
    V( 1.35f, -1.05f, -3.0f, 0.18f, 0.19f, 0.22f),
    V(-4.20f, -1.05f, -18.0f, 0.12f, 0.13f, 0.16f),
    V( 1.35f, -1.05f, -3.0f, 0.18f, 0.19f, 0.22f),
    V( 4.20f, -1.05f, -18.0f, 0.12f, 0.13f, 0.16f),
    V(-4.20f, -1.05f, -18.0f, 0.12f, 0.13f, 0.16f),

    /* Left and right shoulders */
    V(-1.35f, -1.04f, -3.0f, 0.90f, 0.83f, 0.60f),
    V(-1.60f, -1.04f, -3.0f, 0.90f, 0.83f, 0.60f),
    V(-4.65f, -1.04f, -18.0f, 0.75f, 0.68f, 0.47f),
    V(-1.35f, -1.04f, -3.0f, 0.90f, 0.83f, 0.60f),
    V(-4.65f, -1.04f, -18.0f, 0.75f, 0.68f, 0.47f),
    V(-4.20f, -1.04f, -18.0f, 0.75f, 0.68f, 0.47f),

    V(1.35f, -1.04f, -3.0f, 0.90f, 0.83f, 0.60f),
    V(4.20f, -1.04f, -18.0f, 0.75f, 0.68f, 0.47f),
    V(4.65f, -1.04f, -18.0f, 0.75f, 0.68f, 0.47f),
    V(1.35f, -1.04f, -3.0f, 0.90f, 0.83f, 0.60f),
    V(4.65f, -1.04f, -18.0f, 0.75f, 0.68f, 0.47f),
    V(1.60f, -1.04f, -3.0f, 0.90f, 0.83f, 0.60f),

    /* Center lane marker */
    V(-0.035f, -1.025f, -3.5f, 0.95f, 0.88f, 0.58f),
    V( 0.035f, -1.025f, -3.5f, 0.95f, 0.88f, 0.58f),
    V(-0.025f, -1.025f, -5.0f, 0.95f, 0.88f, 0.58f),
    V( 0.035f, -1.025f, -3.5f, 0.95f, 0.88f, 0.58f),
    V( 0.025f, -1.025f, -5.0f, 0.95f, 0.88f, 0.58f),
    V(-0.025f, -1.025f, -5.0f, 0.95f, 0.88f, 0.58f),

    V(-0.020f, -1.024f, -6.0f, 0.95f, 0.88f, 0.58f),
    V( 0.020f, -1.024f, -6.0f, 0.95f, 0.88f, 0.58f),
    V(-0.010f, -1.024f, -7.0f, 0.95f, 0.88f, 0.58f),
    V( 0.020f, -1.024f, -6.0f, 0.95f, 0.88f, 0.58f),
    V( 0.010f, -1.024f, -7.0f, 0.95f, 0.88f, 0.58f),
    V(-0.010f, -1.024f, -7.0f, 0.95f, 0.88f, 0.58f),

    /* Player car body */
    V(-0.62f, -0.78f, -2.25f, 0.80f, 0.12f, 0.10f),
    V( 0.62f, -0.78f, -2.25f, 0.80f, 0.12f, 0.10f),
    V(-0.46f, -0.48f, -2.55f, 0.92f, 0.18f, 0.12f),
    V( 0.62f, -0.78f, -2.25f, 0.80f, 0.12f, 0.10f),
    V( 0.46f, -0.48f, -2.55f, 0.92f, 0.18f, 0.12f),
    V(-0.46f, -0.48f, -2.55f, 0.92f, 0.18f, 0.12f),

    /* Windscreen */
    V(-0.38f, -0.47f, -2.57f, 0.10f, 0.25f, 0.34f),
    V( 0.38f, -0.47f, -2.57f, 0.10f, 0.25f, 0.34f),
    V(-0.25f, -0.25f, -2.78f, 0.20f, 0.42f, 0.52f),
    V( 0.38f, -0.47f, -2.57f, 0.10f, 0.25f, 0.34f),
    V( 0.25f, -0.25f, -2.78f, 0.20f, 0.42f, 0.52f),
    V(-0.25f, -0.25f, -2.78f, 0.20f, 0.42f, 0.52f),

    /* Rear/side scenery silhouettes */
    V(-2.20f, -1.04f, -5.0f, 0.12f, 0.38f, 0.23f),
    V(-1.70f, -1.04f, -5.0f, 0.12f, 0.38f, 0.23f),
    V(-1.95f,  0.10f, -5.0f, 0.10f, 0.31f, 0.20f),
    V( 1.70f, -1.04f, -5.0f, 0.12f, 0.38f, 0.23f),
    V( 2.20f, -1.04f, -5.0f, 0.12f, 0.38f, 0.23f),
    V( 1.95f,  0.10f, -5.0f, 0.10f, 0.31f, 0.20f)
};

#undef V

static DVLB_s* vertex_shader = NULL;
static shaderProgram_s shader_program;
static C3D_RenderTarget* target_left = NULL;
static C3D_RenderTarget* target_right = NULL;
static RenderVertex* vertex_buffer = NULL;
static C3D_AttrInfo render_attributes;
static C3D_BufInfo render_buffers;
static int projection_location = -1;
static bool citro3d_ready = false;
static bool shader_ready = false;

static void render_draw_eye(C3D_RenderTarget* target, float eye_offset)
{
    C3D_Mtx projection;

    /* Citro2D changes the active shader and vertex input state. Restore the
       renderer's own state before submitting 3D geometry. */
    C3D_BindProgram(&shader_program);
    C3D_SetAttrInfo(&render_attributes);
    C3D_SetBufInfo(&render_buffers);
    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);

    Mtx_PerspStereoTilt(
        &projection,
        C3D_AngleFromDegrees(55.0f),
        C3D_AspectRatioTop,
        0.1f,
        100.0f,
        eye_offset,
        3.0f,
        false
    );

    C3D_RenderTargetClear(target, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
    C3D_FrameDrawOn(target);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, projection_location, &projection);
    C3D_DrawArrays(GPU_TRIANGLES, 0, (int)(sizeof(scene_vertices) / sizeof(scene_vertices[0])));
}

bool render_init(void)
{
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))
        return false;

    citro3d_ready = true;

    /* PICA200 uses reverse-Z: near values are larger, so clear depth to zero. */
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

    projection_location = shaderInstanceGetUniformLocation(
        shader_program.vertexShader,
        "projection"
    );
    if (projection_location < 0)
        return false;

    AttrInfo_Init(&render_attributes);
    AttrInfo_AddLoader(&render_attributes, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(&render_attributes, 1, GPU_FLOAT, 4);

    vertex_buffer = (RenderVertex*)linearAlloc(sizeof(scene_vertices));
    if (vertex_buffer == NULL)
        return false;

    memcpy(vertex_buffer, scene_vertices, sizeof(scene_vertices));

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

    render_draw_eye(target_left, -iod);

    /* At zero slider, the left-eye image is also the correct 2D image. */
    if (iod > 0.0f)
        render_draw_eye(target_right, iod);
}

void render_exit(void)
{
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
