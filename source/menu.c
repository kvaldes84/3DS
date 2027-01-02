#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <stdio.h>
#include <string.h>

#include "menu.h"

static void draw_rect(float x, float y, float width, float height, u32 color)
{
    C2D_DrawRectangle(x, y, 0.1f, width, height,
                      color, color, color, color);
}

static void draw_text(C2D_TextBuf buffer, const char* value,
                      float x, float y, float scale, u32 color)
{
    C2D_Text text;
    if (C2D_TextParse(&text, buffer, value) != NULL)
        C2D_DrawText(&text, C2D_WithColor, x, y, 0.3f,
                     scale, scale, color);
}

static void draw_menu(C3D_RenderTarget* target, C2D_TextBuf buffer,
                      bool circuit_page, unsigned selected)
{
    const u32 background = C2D_Color32(8, 15, 25, 255);
    const u32 panel = C2D_Color32(17, 29, 43, 255);
    const u32 border = C2D_Color32(48, 65, 82, 255);
    const u32 white = C2D_Color32(244, 246, 242, 255);
    const u32 muted = C2D_Color32(157, 176, 191, 255);
    const u32 gold = C2D_Color32(239, 164, 54, 255);
    const u32 selected_panel = C2D_Color32(57, 48, 34, 255);

    C2D_TextBufClear(buffer);
    C2D_TargetClear(target, background);
    C2D_SceneBegin(target);

    draw_rect(12.0f, 12.0f, 376.0f, 216.0f, border);
    draw_rect(15.0f, 15.0f, 370.0f, 210.0f, panel);
    draw_rect(15.0f, 15.0f, 370.0f, 5.0f, gold);

    draw_text(buffer, "ARCADE RACER", 30.0f, 34.0f, 0.78f, white);
    draw_text(buffer, "COASTAL GRAND PRIX", 31.0f, 65.0f,
              0.42f, muted);

    if (!circuit_page)
    {
        draw_rect(30.0f, 112.0f, 340.0f, 58.0f, selected_panel);
        draw_rect(30.0f, 112.0f, 5.0f, 58.0f, gold);
        draw_text(buffer, "CIRCUIT", 48.0f, 124.0f, 0.72f, white);
        draw_text(buffer, "OPEN CIRCUIT SELECTION", 49.0f, 149.0f,
                  0.32f, muted);
        draw_text(buffer, "A  OPEN", 30.0f, 190.0f, 0.34f, gold);
    }
    else
    {
        draw_text(buffer, "SELECT CIRCUIT", 31.0f, 105.0f,
                  0.48f, white);

        draw_rect(30.0f, 139.0f, 340.0f, 31.0f,
                  selected == 0u ? selected_panel : panel);
        if (selected == 0u)
            draw_rect(30.0f, 139.0f, 4.0f, 31.0f, gold);
        draw_text(buffer, "NORTH RIDGE CIRCUIT", 46.0f, 145.0f,
                  0.42f, selected == 0u ? white : muted);

        draw_rect(30.0f, 175.0f, 340.0f, 31.0f,
                  selected == 1u ? selected_panel : panel);
        if (selected == 1u)
            draw_rect(30.0f, 175.0f, 4.0f, 31.0f, gold);
        draw_rect(30.0f, 175.0f, 340.0f, 26.0f,
                  selected == 1u ? selected_panel : panel);
        if (selected == 1u)
            draw_rect(30.0f, 175.0f, 4.0f, 26.0f, gold);
        draw_text(buffer, "LONG BEACH 1983", 46.0f, 180.0f,
                  0.38f, selected == 1u ? white : muted);

        draw_rect(30.0f, 205.0f, 340.0f, 20.0f,
                  selected == 2u ? selected_panel : panel);
        if (selected == 2u)
            draw_rect(30.0f, 205.0f, 4.0f, 20.0f, gold);
        draw_text(buffer, "LAGUNA SECA 1987", 46.0f, 207.0f,
                  0.32f, selected == 2u ? white : muted);

        draw_text(buffer, "UP/DOWN SELECT   A START   B BACK",
                  30.0f, 229.0f, 0.22f, gold);
    }
}

bool menu_run(char* selected_track, size_t selected_track_size)
{
    if (selected_track == NULL || selected_track_size == 0u)
        return false;

    bool citro3d_started = false;
    bool citro2d_started = false;
    C3D_RenderTarget* target = NULL;
    C2D_TextBuf text_buffer = NULL;
    bool result = false;

    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))
        goto cleanup;
    citro3d_started = true;

    if (!C2D_Init(C2D_DEFAULT_MAX_OBJECTS))
        goto cleanup;
    citro2d_started = true;

    C2D_Prepare();
    target = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    text_buffer = C2D_TextBufNew(256);
    if (target == NULL || text_buffer == NULL)
        goto cleanup;

    while (aptMainLoop())
    {
        hidScanInput();
        if (hidKeysHeld() == 0u)
            break;
        gspWaitForVBlank();
    }

    bool circuit_page = false;
    unsigned selected = 0u;
    bool finished = false;

    while (aptMainLoop() && !finished)
    {
        hidScanInput();
        const u32 down = hidKeysDown();

        if ((down & KEY_START) != 0u)
            break;

        if (!circuit_page)
        {
            if ((down & KEY_A) != 0u)
                circuit_page = true;
        }
        else
        {
            if ((down & KEY_B) != 0u)
                circuit_page = false;
            if ((down & KEY_UP) != 0u)
                selected = selected == 0u ? 2u : selected - 1u;
            if ((down & KEY_DOWN) != 0u)
                selected = (selected + 1u) % 3u;
            if ((down & KEY_A) != 0u)
            {
                const char* id = selected == 0u
                    ? "north_ridge_circuit"
                    : (selected == 1u
                        ? "long_beach_1983" : "laguna_seca_1987");
                if (strlen(id) + 1u <= selected_track_size)
                {
                    strcpy(selected_track, id);
                    result = true;
                    finished = true;
                }
            }
        }

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_Prepare();
        draw_menu(target, text_buffer, circuit_page, selected);
        C3D_FrameEnd(0);
    }

cleanup:
    if (text_buffer != NULL)
        C2D_TextBufDelete(text_buffer);
    if (citro2d_started)
        C2D_Fini();
    if (citro3d_started)
        C3D_Fini();

    return result;
}
