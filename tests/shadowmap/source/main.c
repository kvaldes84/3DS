#include <3ds.h>
#include <citro3d.h>
#include <stdio.h>
#include <string.h>

#include "shadow_shbin.h"

#define CLEAR_COLOR 0x101820FF
#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | \
     GX_TRANSFER_RAW_COPY(0) | GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | \
     GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

typedef struct
{
    float position[3];
    float color[4];
    float texcoord[2];
    float reference_depth;
} ProbeVertex;

static const ProbeVertex shadow_caster[] =
{
    { { -0.48f, -0.48f, -0.62f }, { 1, 1, 1, 1 }, { 0.5f, 0.5f }, 0.0f },
    { {  0.48f, -0.48f, -0.62f }, { 1, 1, 1, 1 }, { 0.5f, 0.5f }, 0.0f },
    { {  0.00f,  0.48f, -0.62f }, { 1, 1, 1, 1 }, { 0.5f, 0.5f }, 0.0f }
};

static const ProbeVertex receivers[] =
{
    { { -0.90f, -0.78f, -0.40f }, { 0.2f, 1.0f, 0.3f, 1 }, { 0.5f, 0.5f }, 0.40f },
    { { -0.10f, -0.78f, -0.40f }, { 0.2f, 1.0f, 0.3f, 1 }, { 0.5f, 0.5f }, 0.40f },
    { { -0.10f,  0.78f, -0.40f }, { 0.2f, 1.0f, 0.3f, 1 }, { 0.5f, 0.5f }, 0.40f },
    { { -0.90f, -0.78f, -0.40f }, { 0.2f, 1.0f, 0.3f, 1 }, { 0.5f, 0.5f }, 0.40f },
    { { -0.10f,  0.78f, -0.40f }, { 0.2f, 1.0f, 0.3f, 1 }, { 0.5f, 0.5f }, 0.40f },
    { { -0.90f,  0.78f, -0.40f }, { 0.2f, 1.0f, 0.3f, 1 }, { 0.5f, 0.5f }, 0.40f },

    { {  0.10f, -0.78f, -0.40f }, { 1.0f, 0.25f, 0.2f, 1 }, { 0.5f, 0.5f }, 0.82f },
    { {  0.90f, -0.78f, -0.40f }, { 1.0f, 0.25f, 0.2f, 1 }, { 0.5f, 0.5f }, 0.82f },
    { {  0.90f,  0.78f, -0.40f }, { 1.0f, 0.25f, 0.2f, 1 }, { 0.5f, 0.5f }, 0.82f },
    { {  0.10f, -0.78f, -0.40f }, { 1.0f, 0.25f, 0.2f, 1 }, { 0.5f, 0.5f }, 0.82f },
    { {  0.90f,  0.78f, -0.40f }, { 1.0f, 0.25f, 0.2f, 1 }, { 0.5f, 0.5f }, 0.82f },
    { {  0.10f,  0.78f, -0.40f }, { 1.0f, 0.25f, 0.2f, 1 }, { 0.5f, 0.5f }, 0.82f }
};

static C3D_Tex shadow_texture;
static C3D_RenderTarget* shadow_target;
static C3D_RenderTarget* screen_target;
static DVLB_s* shader_dvlb;
static shaderProgram_s shader_program;
static C3D_AttrInfo attributes;
static C3D_BufInfo buffers;
static C3D_Mtx identity;
static int projection_location = -1;
static void* caster_buffer;
static void* receiver_buffer;
static PrintConsole bottom_console;
static bool shadow_texture_ready;
static bool shader_ready;

static bool scene_init(void)
{
    if (!C3D_TexInitShadow(&shadow_texture, 128, 128))
        return false;
    shadow_texture_ready = true;

    shadow_target = C3D_RenderTargetCreateFromTex(
        &shadow_texture, GPU_TEXFACE_2D, 0, GPU_RB_DEPTH24_STENCIL8);
    if (shadow_target == NULL)
        return false;

    screen_target = C3D_RenderTargetCreate(
        240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (screen_target == NULL)
        return false;
    C3D_RenderTargetSetOutput(
        screen_target, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);

    shader_dvlb = DVLB_ParseFile((u32*)shadow_shbin, shadow_shbin_size);
    if (shader_dvlb == NULL)
        return false;
    shaderProgramInit(&shader_program);
    shader_ready = true;
    shaderProgramSetVsh(&shader_program, &shader_dvlb->DVLE[0]);
    C3D_BindProgram(&shader_program);

    projection_location = shaderInstanceGetUniformLocation(
        shader_program.vertexShader, "projection");
    if (projection_location < 0)
        return false;
    Mtx_Identity(&identity);

    AttrInfo_Init(&attributes);
    AttrInfo_AddLoader(&attributes, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(&attributes, 1, GPU_FLOAT, 4);
    AttrInfo_AddLoader(&attributes, 2, GPU_FLOAT, 2);
    AttrInfo_AddLoader(&attributes, 3, GPU_FLOAT, 1);

    caster_buffer = linearAlloc(sizeof(shadow_caster));
    receiver_buffer = linearAlloc(sizeof(receivers));
    if (caster_buffer == NULL || receiver_buffer == NULL)
        return false;
    memcpy(caster_buffer, shadow_caster, sizeof(shadow_caster));
    memcpy(receiver_buffer, receivers, sizeof(receivers));
    GSPGPU_FlushDataCache(caster_buffer, sizeof(shadow_caster));
    GSPGPU_FlushDataCache(receiver_buffer, sizeof(receivers));
    return true;
}

static void draw_buffer(const void* data, size_t bytes, int vertex_count)
{
    (void)bytes;
    BufInfo_Init(&buffers);
    BufInfo_Add(&buffers, data, sizeof(ProbeVertex), 4, 0x3210);
    C3D_SetBufInfo(&buffers);
    C3D_DrawArrays(GPU_TRIANGLES, 0, vertex_count);
}

static void scene_render(void)
{
    C3D_RenderTargetClear(shadow_target, C3D_CLEAR_ALL, 0x000000FF, 0);
    C3D_FrameDrawOn(shadow_target);
    C3D_BindProgram(&shader_program);
    C3D_SetAttrInfo(&attributes);
    C3D_FVUnifMtx4x4(
        GPU_VERTEX_SHADER, projection_location, &identity);
    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    C3D_FragOpMode(GPU_FRAGOPMODE_SHADOW);
    C3D_FragOpShadow(1.0f, 0.0f);
    C3D_TexEnv* environment = C3D_GetTexEnv(0);
    C3D_TexEnvSrc(environment, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_REPLACE);
    draw_buffer(caster_buffer, sizeof(shadow_caster), 3);

    C3D_RenderTargetClear(screen_target, C3D_CLEAR_ALL, CLEAR_COLOR, 0);
    C3D_FrameDrawOn(screen_target);
    C3D_FragOpMode(GPU_FRAGOPMODE_GL);
    C3D_DepthMap(true, -1.0f, 0.0f);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_TexBind(0, &shadow_texture);
    C3D_TexShadowParams(false, 0.0f);
    C3D_TexEnvSrc(environment, C3D_Both,
                  GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(environment, C3D_Both, GPU_MODULATE);
    draw_buffer(receiver_buffer, sizeof(receivers), 12);
}

static void scene_exit(void)
{
    if (caster_buffer != NULL)
        linearFree(caster_buffer);
    if (receiver_buffer != NULL)
        linearFree(receiver_buffer);
    if (shadow_target != NULL)
        C3D_RenderTargetDelete(shadow_target);
    if (screen_target != NULL)
        C3D_RenderTargetDelete(screen_target);
    if (shadow_texture_ready)
        C3D_TexDelete(&shadow_texture);
    if (shader_ready)
        shaderProgramFree(&shader_program);
    if (shader_dvlb != NULL)
        DVLB_Free(shader_dvlb);
}

int main(void)
{
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, &bottom_console);
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))
    {
        gfxExit();
        return 1;
    }
    if (!scene_init())
    {
        scene_exit();
        C3D_Fini();
        gfxExit();
        return 1;
    }

    printf("PICA200 shadow-map probe\n");
    printf("The left and right panels sample the same shadow texel.\n");
    printf("Green uses a near reference depth; red uses a far depth.\n");
    printf("This isolates depth write and hardware compare behavior.\n");

    while (aptMainLoop())
    {
        hidScanInput();
        if (hidKeysDown() & KEY_START)
            break;
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        scene_render();
        C3D_FrameEnd(0);
    }

    scene_exit();
    C3D_Fini();
    gfxExit();
    return 0;
}
