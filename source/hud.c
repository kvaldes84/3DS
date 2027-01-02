#include <citro2d.h>
#include <math.h>
#include <stdio.h>
#include <stddef.h>

#include "vehicle.h"
#include "npc.h"
#include "race.h"
#include "track.h"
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
static bool championship_summary_active;
static uint32_t championship_summary_points;
static uint32_t championship_summary_positions[5];

#define HUD_MINIMAP_POINT_COUNT 40u
#define HUD_MINIMAP_CENTER_X 266.0f
#define HUD_MINIMAP_CENTER_Y 99.0f
#define HUD_MINIMAP_HALF_SIZE 34.0f

typedef struct
{
    float x;
    float z;
} HudMapPoint;

static HudMapPoint minimap_route[HUD_MINIMAP_POINT_COUNT];
static float minimap_center_x;
static float minimap_center_z;
static float minimap_scale;
static bool minimap_ready;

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

static bool hud_build_minimap(void)
{
    const float track_length = track_get_length();
    if (!isfinite(track_length) || track_length <= 0.0f)
        return false;

    float min_x = INFINITY;
    float max_x = -INFINITY;
    float min_z = INFINITY;
    float max_z = -INFINITY;

    for (unsigned i = 0u; i < HUD_MINIMAP_POINT_COUNT; i++)
    {
        const float distance = track_length * (float)i /
                               (float)HUD_MINIMAP_POINT_COUNT;
        TrackPose pose;
        if (!track_sample(distance, 0.0f, &pose) ||
            !isfinite(pose.position[0]) || !isfinite(pose.position[2]))
            return false;

        minimap_route[i].x = pose.position[0];
        minimap_route[i].z = pose.position[2];
        min_x = fminf(min_x, pose.position[0]);
        max_x = fmaxf(max_x, pose.position[0]);
        min_z = fminf(min_z, pose.position[2]);
        max_z = fmaxf(max_z, pose.position[2]);
    }

    const float range_x = max_x - min_x;
    const float range_z = max_z - min_z;
    const float maximum_range = fmaxf(range_x, range_z);
    if (!isfinite(maximum_range) || maximum_range < 1.0f)
        return false;

    minimap_center_x = (min_x + max_x) * 0.5f;
    minimap_center_z = (min_z + max_z) * 0.5f;
    minimap_scale = (HUD_MINIMAP_HALF_SIZE * 2.0f) / maximum_range;
    return isfinite(minimap_scale) && minimap_scale > 0.0f;
}

static void hud_minimap_project(float world_x, float world_z,
                                float* screen_x, float* screen_y)
{
    *screen_x = HUD_MINIMAP_CENTER_X +
        (world_x - minimap_center_x) * minimap_scale;
    *screen_y = HUD_MINIMAP_CENTER_Y -
        (world_z - minimap_center_z) * minimap_scale;
}

static void hud_draw_minimap(void)
{
    if (!minimap_ready)
        return;

    const u32 panel = C2D_Color32(8, 15, 23, 245);
    const u32 border = C2D_Color32(62, 82, 98, 255);
    const u32 road = C2D_Color32(120, 139, 151, 255);
    const u32 player_color = C2D_Color32(255, 190, 75, 255);
    const u32 rival_color = C2D_Color32(110, 190, 225, 255);
    C2D_DrawRectangle(220.0f, 48.0f, 0.15f, 92.0f, 96.0f,
                      border, border, border, border);
    C2D_DrawRectangle(222.0f, 50.0f, 0.16f, 88.0f, 92.0f,
                      panel, panel, panel, panel);
    draw_dynamic_text("MAP", 228.0f, 53.0f, 0.20f, 0.3f, road);

    for (unsigned i = 0u; i < HUD_MINIMAP_POINT_COUNT; i++)
    {
        const unsigned next = (i + 1u) % HUD_MINIMAP_POINT_COUNT;
        float x0, y0, x1, y1;
        hud_minimap_project(minimap_route[i].x, minimap_route[i].z,
                            &x0, &y0);
        hud_minimap_project(minimap_route[next].x, minimap_route[next].z,
                            &x1, &y1);
        (void)C2D_DrawLine(x0, y0, road, x1, y1, road, 1.6f, 0.2f);
    }

    const NpcState* opponents = npc_get_states();
    const size_t opponent_count = npc_get_count();
    for (size_t i = 0u; opponents != NULL && i < opponent_count; i++)
    {
        TrackPose pose;
        if (!track_sample(opponents[i].distance,
                          opponents[i].lateral_offset, &pose))
            continue;
        float x, y;
        hud_minimap_project(pose.position[0], pose.position[2], &x, &y);
        (void)C2D_DrawCircleSolid(x, y, 0.25f, 1.8f, rival_color);
    }

    TrackPose player_pose;
    const VehicleState* player = vehicle_get_state();
    if (player != NULL &&
        track_sample(player->distance, player->lateral_offset, &player_pose))
    {
        float x, y;
        hud_minimap_project(player_pose.position[0], player_pose.position[2],
                            &x, &y);
        (void)C2D_DrawCircleSolid(x, y, 0.24f, 3.0f, player_color);
    }
}

static void hud_draw_championship_summary(void)
{
    const u32 background = C2D_Color32(5, 10, 18, 255);
    const u32 panel = C2D_Color32(15, 25, 38, 255);
    const u32 edge = C2D_Color32(35, 51, 68, 255);
    const u32 white = C2D_Color32(247, 249, 245, 255);
    const u32 muted = C2D_Color32(174, 190, 203, 255);
    const u32 accent = C2D_Color32(239, 164, 54, 255);

    C2D_Prepare();
    C2D_TargetClear(bottom_target, background);
    C2D_SceneBegin(bottom_target);
    C2D_DrawRectangle(8.0f, 8.0f, 0.0f, 304.0f, 224.0f,
                      edge, edge, edge, edge);
    C2D_DrawRectangle(10.0f, 10.0f, 0.1f, 300.0f, 220.0f,
                      panel, panel, panel, panel);
    C2D_DrawRectangle(10.0f, 10.0f, 0.2f, 300.0f, 4.0f,
                      accent, accent, accent, accent);

    draw_dynamic_text("CHAMPIONSHIP COMPLETE", 24.0f, 23.0f,
                      0.48f, 0.4f, white);
    draw_dynamic_text("FINAL POINTS", 24.0f, 52.0f,
                      0.28f, 0.4f, muted);
    char points[40];
    (void)snprintf(points, sizeof(points), "%u POINTS",
                   (unsigned)championship_summary_points);
    draw_dynamic_text(points, 24.0f, 75.0f, 0.62f, 0.4f, accent);

    for (unsigned i = 0u; i < 5u; i++)
    {
        char line[48];
        (void)snprintf(line, sizeof(line), "ROUND %u   FINISHED %u",
                       i + 1u,
                       (unsigned)championship_summary_positions[i]);
        draw_dynamic_text(line, 24.0f, 112.0f + (float)i * 18.0f,
                          0.30f, 0.4f, muted);
    }
    draw_dynamic_text("A RESTART CHAMPIONSHIP    START QUIT",
                      24.0f, 205.0f, 0.25f, 0.4f, white);
}

void hud_draw_results(const RaceSnapshot* race)
{
    if (championship_summary_active)
    {
        hud_draw_championship_summary();
        return;
    }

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

    draw_dynamic_text(
        race->mode == GAME_MODE_ELIMINATION
            ? "ELIMINATION RESULTS"
            : (race->mode == GAME_MODE_DRIFT_CHALLENGE
                ? "DRIFT CHALLENGE RESULTS" : "RACE RESULTS"),
        24.0f, 20.0f, 0.55f, 0.4f, title_color);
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
            if (race->player_eliminated)
            {
                (void)snprintf(line, sizeof(line),
                    "%u   YOU       ELIMINATED",
                    (unsigned)standings[i].position);
            }
            else if (race->mode == GAME_MODE_DRIFT_CHALLENGE)
            {
                (void)snprintf(line, sizeof(line),
                    "%u   YOU       SCORE %u  COMBO x%u",
                    (unsigned)standings[i].position,
                    (unsigned)race->drift_score,
                    (unsigned)race->drift_best_combo);
            }
            else
            {
                char finish_time[16];
                format_race_time(race->finish_time,
                                 finish_time, sizeof(finish_time));
                (void)snprintf(line, sizeof(line), "%u   YOU       %s",
                               (unsigned)standings[i].position, finish_time);
            }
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
    championship_summary_active = false;
    championship_summary_points = 0u;
    memset(championship_summary_positions, 0,
           sizeof(championship_summary_positions));
    minimap_ready = hud_build_minimap();
    return true;
}

void hud_set_championship_summary(
    uint32_t points, const uint32_t positions[5])
{
    if (positions == NULL)
        return;

    championship_summary_points = points;
    memcpy(championship_summary_positions, positions,
           sizeof(championship_summary_positions));
    championship_summary_active = true;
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
    hud_draw_minimap();

    const VehicleState* vehicle = vehicle_get_state();
    const unsigned speed_mph =
        (unsigned)(vehicle->speed * 2.236936f + 0.5f);
    char status[64];
    if (race != NULL && race->mode == GAME_MODE_DRIFT_CHALLENGE)
    {
        (void)snprintf(status, sizeof(status),
            "DRIFT SCORE %06u  COMBO x%u  %03u MPH",
            (unsigned)race->drift_score,
            (unsigned)race->drift_combo, speed_mph);
    }
    else if (race != NULL && race->mode == GAME_MODE_ELIMINATION)
    {
        (void)snprintf(status, sizeof(status),
            "ELIMINATION  PLACE %u/%u  LAP %u/%u",
            (unsigned)race->position, NPC_RACER_COUNT,
            (unsigned)race->current_lap, (unsigned)race->total_laps);
    }
    else if (race != NULL && race->mode == GAME_MODE_ENDLESS)
    {
        (void)snprintf(status, sizeof(status),
            "DIST %05.2f KM  %03u MPH",
            race->distance / 1000.0f, speed_mph);
    }
    else if (race != NULL && race->mode == GAME_MODE_TIME_TRIAL)
    {
        (void)snprintf(status, sizeof(status),
            "TIME TRIAL  %03u MPH  LAP %u/1",
            speed_mph, (unsigned)race->current_lap);
    }
    else if (race != NULL && race->mode == GAME_MODE_SPRINT)
    {
        (void)snprintf(status, sizeof(status),
            "SPRINT  PLACE %u/%u  %03u MPH  LAP 1/1",
            (unsigned)race->position, NPC_RACER_COUNT, speed_mph);
    }
    else
    {
        (void)snprintf(status, sizeof(status),
            "PLACE %u/%u  %03u mph  LAP %02u/%02u",
            race != NULL ? (unsigned)race->position : 1u,
            NPC_RACER_COUNT, speed_mph,
            race != NULL ? (unsigned)race->current_lap : (unsigned)vehicle->lap,
            race != NULL ? (unsigned)race->total_laps : 3u);
    }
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
    if (race != NULL && race->mode == GAME_MODE_ENDLESS)
        (void)snprintf(checkpoint, sizeof(checkpoint), "ENDLESS RUN");
    else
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
    minimap_ready = false;
    race_paused = false;
    championship_summary_active = false;
    championship_summary_points = 0u;
    memset(championship_summary_positions, 0,
           sizeof(championship_summary_positions));
}
