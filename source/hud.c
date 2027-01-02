#include <citro2d.h>
#include <math.h>
#include <stdio.h>
#include <stddef.h>

#include "vehicle.h"
#include "npc.h"
#include "race.h"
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

static void draw_dynamic_text(const char* text, float x, float y,
                              float scale, float z, u32 color)
{
    if (status_buffer == NULL || text == NULL)
        return;

    C2D_TextBufClear(status_buffer);
    if (C2D_TextParse(&status_text, status_buffer, text) != NULL)
    {
        C2D_DrawText(&status_text, C2D_WithColor,
            x, y, z, scale, scale, color);
    }
}

static void format_race_time(float seconds, char* output, size_t output_size)
{
    if (!isfinite(seconds) || seconds < 0.0f)
        seconds = 0.0f;
    const unsigned minutes = (unsigned)(seconds / 60.0f);
    const float remaining_seconds =
        seconds - (float)minutes * 60.0f;
    (void)snprintf(output, output_size, "%02u:%05.2f",
                   minutes, remaining_seconds);
}

static void hud_draw_results(const RaceSnapshot* race)
{
    const u32 background = C2D_Color32(5, 10, 18, 255);
    const u32 panel = C2D_Color32(15, 25, 38, 255);
    const u32 panel_edge = C2D_Color32(35, 51, 68, 255);
    const u32 title_color = C2D_Color32(247, 249, 245, 255);
    const u32 detail_color = C2D_Color32(174, 190, 203, 255);
    const u32 accent = C2D_Color32(239, 164, 54, 255);
    const u32 player_color = C2D_Color32(255, 207, 116, 255);

    C2D_Prepare();
    C2D_TargetClear(bottom_target, background);
    C2D_SceneBegin(bottom_target);
    C2D_DrawRectangle(8.0f, 8.0f, 0.0f, 304.0f, 224.0f,
        panel_edge, panel_edge, panel_edge, panel_edge);
    C2D_DrawRectangle(10.0f, 10.0f, 0.1f, 300.0f, 220.0f,
        panel, panel, panel, panel);
    C2D_DrawRectangle(10.0f, 10.0f, 0.2f, 300.0f, 4.0f,
        accent, accent, accent, accent);

    draw_dynamic_text("RACE RESULTS", 24.0f, 20.0f, 0.55f, 0.4f,
                      title_color);
    draw_dynamic_text("FINAL STANDINGS", 24.0f, 44.0f, 0.27f, 0.4f,
                      detail_color);

    size_t standing_count = 0u;
    const RaceStanding* standings =
        race_get_standings(&standing_count);
    const VehicleState* player = vehicle_get_state();
    for (size_t i = 0u; i < standing_count; i++)
    {
        char line[64];
        if (standings[i].is_player)
        {
            char finish_time[16];
            format_race_time(race->finish_time,
                             finish_time, sizeof(finish_time));
            (void)snprintf(line, sizeof(line), "%u   YOU       %s",
                           (unsigned)standings[i].position, finish_time);
            draw_dynamic_text(line, 24.0f, 64.0f + (float)i * 17.0f,
                              0.31f, 0.4f, player_color);
        }
        else
        {
            const float gap = player != NULL
                ? player->distance - standings[i].distance : 0.0f;
            if (gap >= 0.0f)
                (void)snprintf(line, sizeof(line),
                    "%u   RIVAL %u   +%05.1fm",
                    (unsigned)standings[i].position,
                    (unsigned)standings[i].racer_id, gap);
            else
                (void)snprintf(line, sizeof(line),
                    "%u   RIVAL %u   AHEAD %04.1fm",
                    (unsigned)standings[i].position,
                    (unsigned)standings[i].racer_id, -gap);
            draw_dynamic_text(line, 24.0f, 64.0f + (float)i * 17.0f,
                              0.31f, 0.4f, detail_color);
        }
    }

    draw_dynamic_text("A RESTART RACE       START QUIT",
                      24.0f, 205.0f, 0.28f, 0.4f, title_color);
}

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
    const RaceSnapshot* race = race_get_snapshot();
    if (race != NULL && race->state == RACE_STATE_FINISHED)
    {
        hud_draw_results(race);
        return;
    }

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
    const unsigned speed_mph =
        (unsigned)(vehicle->speed * 2.236936f + 0.5f);
    char status[64];
    (void)snprintf(status, sizeof(status),
        "PLACE %u/%u  %03u mph  LAP %02u/%02u",
        race != NULL ? (unsigned)race->position : 1u,
        NPC_RACER_COUNT, speed_mph,
        race != NULL ? (unsigned)race->current_lap : (unsigned)vehicle->lap,
        race != NULL ? (unsigned)race->total_laps : 3u);
    draw_dynamic_text(status, 20.0f, 112.0f, 0.57f, 0.3f, status_color);

    char total_time[16];
    char lap_time[16];
    char best_time[16];
    format_race_time(race != NULL ? race->elapsed_time : 0.0f,
                     total_time, sizeof(total_time));
    format_race_time(race != NULL ? race->current_lap_time : 0.0f,
                     lap_time, sizeof(lap_time));
    format_race_time(race != NULL ? race->best_lap_time : 0.0f,
                     best_time, sizeof(best_time));
    char timing[64];
    (void)snprintf(timing, sizeof(timing),
        "TIME %s  LAP %s  BEST %s", total_time, lap_time, best_time);
    draw_dynamic_text(timing, 20.0f, 132.0f, 0.27f, 0.3f, detail_color);

    char checkpoint[32];
    (void)snprintf(checkpoint, sizeof(checkpoint),
        "CHECKPOINT %u/%u",
        race != NULL ? (unsigned)race->checkpoint : 0u,
        race != NULL ? (unsigned)race->checkpoint_count : 4u);
    draw_dynamic_text(checkpoint, 20.0f, 148.0f, 0.25f, 0.3f, label_color);

    C2D_DrawRectangle(20.0f, 169.0f, 0.3f, 280.0f, 8.0f,
        empty_bar, empty_bar, empty_bar, empty_bar);
    float speed_fill = vehicle->speed / 45.0f;
    if (speed_fill < 0.0f)
        speed_fill = 0.0f;
    if (speed_fill > 1.0f)
        speed_fill = 1.0f;
    if (speed_fill > 0.0f)
    {
        C2D_DrawRectangle(20.0f, 169.0f, 0.4f,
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

    if (race != NULL && race->countdown_display >= 0)
    {
        const u32 overlay = C2D_Color32(5, 9, 15, 240);
        C2D_DrawRectangle(48.0f, 72.0f, 0.8f, 224.0f, 96.0f,
            overlay, overlay, overlay, overlay);
        C2D_DrawRectangle(48.0f, 72.0f, 0.9f, 224.0f, 4.0f,
            accent, accent, accent, accent);
        const char* countdown_text =
            race->countdown_display == 0 ? "GO!" :
            race->countdown_display == 1 ? "1" :
            race->countdown_display == 2 ? "2" : "3";
        draw_dynamic_text(countdown_text, 136.0f, 83.0f,
                          1.15f, 1.0f, title_color);
        draw_dynamic_text(
            race->countdown_display == 0 ? "RACE START" : "GET READY",
            105.0f, 145.0f, 0.30f, 1.0f, detail_color);
    }

    if (race_paused)
    {
        const u32 pause_panel = C2D_Color32(5, 9, 15, 255);
        C2D_DrawRectangle(42.0f, 76.0f, 1.1f, 236.0f, 88.0f,
            pause_panel, pause_panel, pause_panel, pause_panel);
        C2D_DrawRectangle(42.0f, 76.0f, 1.2f, 236.0f, 4.0f,
            accent, accent, accent, accent);
        draw_dynamic_text("PAUSED", 115.0f, 91.0f,
                          0.72f, 1.3f, title_color);
        draw_dynamic_text("SELECT RESUME    START QUIT",
                          62.0f, 133.0f, 0.30f, 1.3f, detail_color);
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
