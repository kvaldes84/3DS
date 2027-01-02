#include <citro2d.h>
#include <stdio.h>

#include "vehicle.h"
#include "npc.h"

#include "hud.h"

static C3D_RenderTarget* bottom_target = NULL;
static C2D_TextBuf text_buffer = NULL;
static C2D_TextBuf status_buffer = NULL;
static C2D_Text title_text;
static C2D_Text detail_text;
static C2D_Text status_text;
static C2D_Text depth_label_text;
static bool citro2d_ready = false;
static bool race_paused = false;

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

    if (C2D_TextParse(&title_text, text_buffer, "COASTAL GRAND PRIX") == NULL)
        return false;

    if (C2D_TextParse(&detail_text, text_buffer,
        "A ACCELERATE  B BRAKE  Y HANDBRAKE\n"
        "X LIGHTS  CIRCLE PAD / D-PAD STEER") == NULL)
        return false;

    if (C2D_TextParse(&depth_label_text, text_buffer, "STEREO DEPTH") == NULL)
        return false;

    C2D_TextOptimize(&title_text);
    C2D_TextOptimize(&detail_text);
    C2D_TextOptimize(&depth_label_text);
    return true;
}

void hud_set_paused(bool paused)
{
    race_paused = paused;
}

void hud_draw(float slider)
{
    const u32 background = C2D_Color32(5, 10, 18, 255);
    const u32 panel = C2D_Color32(15, 25, 38, 255);
    const u32 panel_edge = C2D_Color32(35, 51, 68, 255);
    const u32 title_color = C2D_Color32(247, 249, 245, 255);
    const u32 detail_color = C2D_Color32(174, 190, 203, 255);
    const u32 accent = C2D_Color32(239, 164, 54, 255);
    const u32 accent_dim = C2D_Color32(107, 76, 35, 255);
    const u32 empty_bar = C2D_Color32(42, 56, 70, 255);
    const u32 status_color = C2D_Color32(250, 250, 245, 255);
    const u32 label_color = C2D_Color32(116, 142, 160, 255);

    C2D_Prepare();
    C2D_TargetClear(bottom_target, background);
    C2D_SceneBegin(bottom_target);

    C2D_DrawRectangle(8.0f, 8.0f, 0.0f, 304.0f, 224.0f,
        panel_edge, panel_edge, panel_edge, panel_edge);
    C2D_DrawRectangle(10.0f, 10.0f, 0.1f, 300.0f, 220.0f,
        panel, panel, panel, panel);
    C2D_DrawRectangle(10.0f, 10.0f, 0.2f, 300.0f, 4.0f,
        accent, accent, accent, accent);

    C2D_DrawText(&title_text, C2D_WithColor,
        20.0f, 24.0f, 0.3f, 0.48f, 0.48f, title_color);
    C2D_DrawText(&detail_text, C2D_WithColor,
        20.0f, 62.0f, 0.3f, 0.37f, 0.37f, detail_color);

    const VehicleState* vehicle = vehicle_get_state();
    const unsigned speed_mph = (unsigned)(vehicle->speed * 2.236936f + 0.5f);
    char status[64];
    snprintf(status, sizeof(status), "PLACE %u/%u   %03u mph   LAP %02u",
             npc_get_player_position(), NPC_RACER_COUNT,
             speed_mph, (unsigned)vehicle->lap);

    C2D_TextBufClear(status_buffer);
    if (C2D_TextParse(&status_text, status_buffer, status) != NULL)
    {
        C2D_DrawText(&status_text, C2D_WithColor,
            20.0f, 112.0f, 0.3f, 0.72f, 0.72f, status_color);
    }

    C2D_DrawRectangle(20.0f, 165.0f, 0.3f, 280.0f, 8.0f,
        empty_bar, empty_bar, empty_bar, empty_bar);
    float speed_fill = vehicle->speed / 45.0f;
    if (speed_fill < 0.0f)
        speed_fill = 0.0f;
    if (speed_fill > 1.0f)
        speed_fill = 1.0f;
    if (speed_fill > 0.0f)
    {
        C2D_DrawRectangle(20.0f, 165.0f, 0.4f,
            280.0f * speed_fill, 8.0f,
            accent, accent, accent, accent);
    }

    C2D_DrawText(&depth_label_text, C2D_WithColor,
        20.0f, 188.0f, 0.3f, 0.30f, 0.30f, label_color);
    C2D_DrawRectangle(20.0f, 210.0f, 0.3f, 280.0f, 5.0f,
        accent_dim, accent_dim, accent_dim, accent_dim);
    if (slider > 0.0f)
    {
        const float depth_width = 280.0f * slider;
        C2D_DrawRectangle(20.0f, 210.0f, 0.4f, depth_width, 5.0f,
            accent, accent, accent, accent);
    }

    if (race_paused)
    {
        const u32 pause_panel = C2D_Color32(5, 9, 15, 255);
        C2D_DrawRectangle(42.0f, 76.0f, 0.8f, 236.0f, 88.0f,
            pause_panel, pause_panel, pause_panel, pause_panel);
        C2D_DrawRectangle(42.0f, 76.0f, 0.9f, 236.0f, 4.0f,
            accent, accent, accent, accent);

        C2D_TextBufClear(status_buffer);
        if (C2D_TextParse(&status_text, status_buffer, "PAUSED") != NULL)
            C2D_DrawText(&status_text, C2D_WithColor,
                115.0f, 91.0f, 1.0f, 0.72f, 0.72f, title_color);

        C2D_TextBufClear(status_buffer);
        if (C2D_TextParse(&status_text, status_buffer,
            "SELECT  RESUME     START  QUIT") != NULL)
            C2D_DrawText(&status_text, C2D_WithColor,
                62.0f, 133.0f, 1.0f, 0.30f, 0.30f, detail_color);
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
