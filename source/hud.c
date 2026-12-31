#include <citro2d.h>

#include "hud.h"

static C3D_RenderTarget* bottom_target = NULL;
static C2D_TextBuf text_buffer = NULL;
static C2D_Text title_text;
static bool citro2d_ready = false;

bool hud_init(void)
{
    if (!C2D_Init(C2D_DEFAULT_MAX_OBJECTS))
        return false;

    citro2d_ready = true;
    C2D_Prepare();

    bottom_target = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    if (bottom_target == NULL)
        return false;

    text_buffer = C2D_TextBufNew(256);
    if (text_buffer == NULL)
        return false;

    if (C2D_TextParse(&title_text, text_buffer,
        "ARCADE RACER\n3D GRAPHICS FOUNDATION\n\n"
        "Move the 3D slider to adjust depth.\n"
        "Press START to exit.") == NULL)
        return false;

    C2D_TextOptimize(&title_text);
    return true;
}

void hud_draw(float slider)
{
    const u32 background = C2D_Color32(12, 20, 34, 255);
    const u32 panel = C2D_Color32(25, 42, 62, 255);
    const u32 accent = C2D_Color32(244, 184, 70, 255);
    const u32 empty_bar = C2D_Color32(54, 68, 84, 255);

    /* The 3D renderer binds its own shader and vertex buffers each eye.
       Re-prepare Citro2D before drawing the bottom-screen HUD. */
    C2D_Prepare();
    C2D_TargetClear(bottom_target, background);
    C2D_SceneBegin(bottom_target);

    C2D_DrawRectangle(10.0f, 10.0f, 0.0f, 300.0f, 220.0f,
        panel, panel, panel, panel);
    C2D_DrawRectangle(10.0f, 10.0f, 0.1f, 300.0f, 4.0f,
        accent, accent, accent, accent);

    C2D_DrawText(&title_text, 0, 22.0f, 28.0f, 0.2f, 0.48f, 0.48f);

    C2D_DrawRectangle(22.0f, 178.0f, 0.2f, 276.0f, 12.0f,
        empty_bar, empty_bar, empty_bar, empty_bar);

    if (slider > 0.0f)
    {
        const float width = 276.0f * slider;
        C2D_DrawRectangle(22.0f, 178.0f, 0.3f, width, 12.0f,
            accent, accent, accent, accent);
    }
}

void hud_exit(void)
{
    if (text_buffer != NULL)
    {
        C2D_TextBufDelete(text_buffer);
        text_buffer = NULL;
    }

    if (citro2d_ready)
    {
        C2D_Fini();
        citro2d_ready = false;
    }

    bottom_target = NULL;
}
