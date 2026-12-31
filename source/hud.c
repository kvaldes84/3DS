#include <citro2d.h>
#include <stdio.h>

#include "vehicle.h"

#include "hud.h"

static C3D_RenderTarget* bottom_target = NULL;
static C2D_TextBuf text_buffer = NULL;
static C2D_TextBuf status_buffer = NULL;
static C2D_Text title_text;
static C2D_Text detail_text;
static C2D_Text status_text;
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
    status_buffer = C2D_TextBufNew(128);
    if (text_buffer == NULL || status_buffer == NULL)
        return false;

    if (C2D_TextParse(&title_text, text_buffer, "ARCADE RACER") == NULL)
        return false;

    if (C2D_TextParse(&detail_text, text_buffer,
        "A: accelerate    B: brake\n"
        "Circle Pad / D-pad: steer\n\n"
        "Follow the circuit and complete laps.\n"
        "The chase camera follows your car.\n\n"
        "Press START to exit.") == NULL)
        return false;

    C2D_TextOptimize(&title_text);
    C2D_TextOptimize(&detail_text);
    return true;
}

void hud_draw(float slider)
{
    const u32 background = C2D_Color32(8, 14, 25, 255);
    const u32 panel = C2D_Color32(20, 34, 52, 255);
    const u32 title_color = C2D_Color32(250, 250, 245, 255);
    const u32 detail_color = C2D_Color32(210, 220, 230, 255);
    const u32 accent = C2D_Color32(245, 177, 64, 255);
    const u32 empty_bar = C2D_Color32(55, 70, 88, 255);
    const u32 status_color = C2D_Color32(250, 250, 245, 255);

    /* Restore Citro2D's own shader and vertex state after the 3D eye passes. */
    C2D_Prepare();
    C2D_TargetClear(bottom_target, background);
    C2D_SceneBegin(bottom_target);

    C2D_DrawRectangle(10.0f, 10.0f, 0.0f, 300.0f, 220.0f,
        panel, panel, panel, panel);
    C2D_DrawRectangle(10.0f, 10.0f, 0.1f, 300.0f, 4.0f,
        accent, accent, accent, accent);

    C2D_DrawText(&title_text, C2D_WithColor,
        22.0f, 25.0f, 0.2f, 0.58f, 0.58f, title_color);
    C2D_DrawText(&detail_text, C2D_WithColor,
        22.0f, 62.0f, 0.2f, 0.42f, 0.42f, detail_color);

    const VehicleState* vehicle = vehicle_get_state();
    char status[64];
    const unsigned speed_kmh = (unsigned)(vehicle->speed * 3.6f + 0.5f);
    snprintf(status, sizeof(status), "SPEED %03u km/h    LAP %u",
             speed_kmh, (unsigned)vehicle->lap);

    C2D_TextBufClear(status_buffer);
    if (C2D_TextParse(&status_text, status_buffer, status) != NULL)
    {
        C2D_DrawText(&status_text, C2D_WithColor,
            22.0f, 158.0f, 0.2f, 0.48f, 0.48f, status_color);
    }

    C2D_DrawRectangle(22.0f, 190.0f, 0.2f, 276.0f, 10.0f,
        empty_bar, empty_bar, empty_bar, empty_bar);

    if (slider > 0.0f)
    {
        const float width = 276.0f * slider;
        C2D_DrawRectangle(22.0f, 190.0f, 0.3f, width, 10.0f,
            accent, accent, accent, accent);
    }
}

void hud_exit(void)
{
    if (status_buffer != NULL)
    {
        C2D_TextBufDelete(status_buffer);
        status_buffer = NULL;
    }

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
