#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <stdio.h>
#include <string.h>

#include "menu.h"
#include "game_mode.h"
#include "save.h"

typedef enum
{
    MENU_PAGE_HOME = 0,
    MENU_PAGE_MODE,
    MENU_PAGE_CIRCUIT,
    MENU_PAGE_VEHICLE,
    MENU_PAGE_PAINT,
    MENU_PAGE_WEATHER
} MenuPage;

static const char* const circuit_names[] =
{
    "NORTH RIDGE CIRCUIT",
    "LONG BEACH 1983",
    "LAGUNA SECA 1987",
    "MESA RUN DESERT",
    "SILVERPINE PASS"
};

static const char* const circuit_ids[] =
{
    "north_ridge_circuit",
    "long_beach_1983",
    "laguna_seca_1987",
    "mesa_run_desert",
    "silverpine_pass"
};

#define CIRCUIT_COUNT (sizeof(circuit_ids) / sizeof(circuit_ids[0]))

static const char* const environment_names[ENVIRONMENT_PRESET_COUNT] =
{
    "CLEAR DAY",
    "OVERCAST",
    "RAIN",
    "DUSK",
    "NIGHT"
};

static const char* const mode_names[GAME_MODE_COUNT] =
{
    "SINGLE RACE",
    "SPRINT",
    "TIME TRIAL",
    "CHAMPIONSHIP",
    "ELIMINATION",
    "DRIFT CHALLENGE",
    "ENDLESS"
};

static const char* const mode_descriptions[GAME_MODE_COUNT] =
{
    "3 LAPS  /  7 RIVALS",
    "1 LAP  /  7 RIVALS",
    "1 LAP  /  SOLO",
    "5 CIRCUITS  /  POINTS",
    "LAST PLACE OUT  /  7 LAPS",
    "1 LAP  /  DRIFT SCORE",
    "DISTANCE RECORD"
};

static const char* const color_names[NPC_COLOR_COUNT] =
{
    "FORMULA RED",
    "SUNBURST YELLOW",
    "RACING BLUE",
    "ONYX BLACK",
    "PEARL WHITE",
    "MIDNIGHT PURPLE",
    "CHAMPIONSHIP GOLD",
    "DRIFT CYAN"
};

static const u8 color_values[NPC_COLOR_COUNT][3] =
{
    { 215, 25, 32 },
    { 232, 174, 20 },
    { 18, 70, 176 },
    { 23, 26, 32 },
    { 224, 228, 232 },
    { 96, 54, 151 },
    { 236, 158, 42 },
    { 32, 178, 190 }
};

static unsigned menu_next_unlocked_paint(unsigned vehicle,
                                           unsigned current, int direction)
{
    const SaveData* saved = save_get_data();
    for (unsigned attempt = 0u; attempt < NPC_COLOR_COUNT; attempt++)
    {
        if (direction < 0)
            current = current == 0u ? NPC_COLOR_COUNT - 1u : current - 1u;
        else
            current = (current + 1u) % NPC_COLOR_COUNT;

        if (saved == NULL || save_is_paint_unlocked(vehicle, current))
            return current;
    }
    return current;
}

static void format_record_time(uint32_t milliseconds,
                                 char* output, size_t output_size)
{
    const unsigned minutes = (unsigned)(milliseconds / 60000u);
    const unsigned seconds = (unsigned)((milliseconds / 1000u) % 60u);
    const unsigned millis = (unsigned)(milliseconds % 1000u);
    (void)snprintf(output, output_size, "%02u:%02u.%03u",
                   minutes, seconds, millis);
}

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
                      MenuPage page, unsigned selected_circuit,
                      unsigned selected_vehicle, unsigned selected_color,
                      GameMode selected_mode,
                      EnvironmentPreset selected_environment)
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

    if (page == MENU_PAGE_HOME)
    {
        draw_rect(30.0f, 112.0f, 340.0f, 58.0f, selected_panel);
        draw_rect(30.0f, 112.0f, 5.0f, 58.0f, gold);
        draw_text(buffer, "RACE MODE", 48.0f, 124.0f, 0.72f, white);
        draw_text(buffer, "CHOOSE HOW TO COMPETE", 49.0f, 149.0f,
                  0.32f, muted);
        draw_text(buffer, "A  OPEN", 30.0f, 190.0f, 0.34f, gold);
    }
    else if (page == MENU_PAGE_MODE)
    {
        const SaveData* saved = save_get_data();
        char record_text[80] = "NO RECORD YET";
        if (saved != NULL)
        {
            if (selected_mode == GAME_MODE_SINGLE_RACE &&
                saved->single[selected_circuit].best_finish_ms > 0u)
            {
                char time_text[20];
                format_record_time(
                    saved->single[selected_circuit].best_finish_ms,
                    time_text, sizeof(time_text));
                (void)snprintf(record_text, sizeof(record_text),
                    "BEST %s  POSITION %u", time_text,
                    (unsigned)saved->single[selected_circuit].best_position);
            }
            else if (selected_mode == GAME_MODE_SPRINT &&
                     saved->sprint[selected_circuit].best_finish_ms > 0u)
            {
                char time_text[20];
                format_record_time(
                    saved->sprint[selected_circuit].best_finish_ms,
                    time_text, sizeof(time_text));
                (void)snprintf(record_text, sizeof(record_text),
                    "SPRINT %s  POSITION %u  WINS %u",
                    time_text,
                    (unsigned)saved->sprint[selected_circuit].best_position,
                    (unsigned)saved->sprint[selected_circuit].wins);
            }
            else if (selected_mode == GAME_MODE_ELIMINATION &&
                     saved->elimination[selected_circuit].best_position > 0u)
            {
                (void)snprintf(record_text, sizeof(record_text),
                    "BEST PLACE %u  WINS %u",
                    (unsigned)saved->elimination[selected_circuit].best_position,
                    (unsigned)saved->elimination[selected_circuit].wins);
            }
            else if (selected_mode == GAME_MODE_DRIFT_CHALLENGE &&
                     saved->drift[selected_circuit].runs > 0u)
            {
                (void)snprintf(record_text, sizeof(record_text),
                    "BEST SCORE %u  COMBO x%u",
                    (unsigned)saved->drift[selected_circuit].best_score,
                    (unsigned)saved->drift[selected_circuit].best_combo);
            }
            else if (selected_mode == GAME_MODE_TIME_TRIAL &&
                     selected_vehicle < SAVE_VEHICLE_COUNT &&
                     saved->time_trial[selected_circuit][selected_vehicle]
                         .best_lap_ms > 0u)
            {
                char time_text[20];
                format_record_time(
                    saved->time_trial[selected_circuit][selected_vehicle]
                        .best_lap_ms,
                    time_text, sizeof(time_text));
                (void)snprintf(record_text, sizeof(record_text),
                    "BEST LAP %s", time_text);
            }
            else if (selected_mode == GAME_MODE_CHAMPIONSHIP &&
                     saved->championship.best_points > 0u)
            {
                (void)snprintf(record_text, sizeof(record_text),
                    "BEST %u POINTS  WINS %u",
                    (unsigned)saved->championship.best_points,
                    (unsigned)saved->championship.championships_won);
            }
            else if (selected_mode == GAME_MODE_ENDLESS &&
                     saved->endless[selected_circuit].best_distance_m > 0u)
            {
                (void)snprintf(record_text, sizeof(record_text),
                    "BEST DISTANCE %.2f KM",
                    (float)saved->endless[selected_circuit].best_distance_m /
                    1000.0f);
            }
        }
        draw_text(buffer, record_text, 31.0f, 88.0f, 0.24f, muted);
        draw_text(buffer, "SELECT MODE", 31.0f, 105.0f,
                  0.48f, white);
        for (unsigned i = 0u; i < GAME_MODE_COUNT; i++)
        {
            const float y = 121.0f + (float)i * 24.0f;
            draw_rect(30.0f, y, 340.0f, 22.0f,
                      selected_mode == (GameMode)i ? selected_panel : panel);
            if (selected_mode == (GameMode)i)
                draw_rect(30.0f, y, 4.0f, 22.0f, gold);
            draw_text(buffer, mode_names[i], 46.0f, y + 2.0f,
                      0.32f, selected_mode == (GameMode)i ? white : muted);
            draw_text(buffer, mode_descriptions[i], 224.0f, y + 4.0f,
                      0.24f, muted);
        }
        draw_text(buffer, "UP/DOWN SELECT   A CONTINUE   B BACK",
                  30.0f, 229.0f, 0.22f, gold);
    }
    else if (page == MENU_PAGE_CIRCUIT)
    {
        draw_text(buffer, "SELECT CIRCUIT", 31.0f, 105.0f,
                  0.48f, white);
        for (unsigned i = 0u; i < CIRCUIT_COUNT; i++)
        {
            const float y = 133.0f + (float)i * 22.0f;
            draw_rect(30.0f, y, 340.0f, 20.0f,
                      selected_circuit == i ? selected_panel : panel);
            if (selected_circuit == i)
                draw_rect(30.0f, y, 4.0f, 25.0f, gold);
            draw_text(buffer, circuit_names[i], 46.0f, y + 3.0f,
                      0.34f, selected_circuit == i ? white : muted);
        }
        draw_text(buffer, "UP/DOWN SELECT   A CONTINUE   B BACK",
                  30.0f, 229.0f, 0.22f, gold);
    }
    else if (page == MENU_PAGE_VEHICLE)
    {
        const VehicleDefinition* definition =
            vehicle_get_definition((VehicleModelId)selected_vehicle);
        char speed_text[48];
        char acceleration_text[48];
        char cornering_text[48];
        snprintf(speed_text, sizeof(speed_text), "TOP SPEED  %u KM/H",
                 (unsigned)(definition->max_speed * 3.6f + 0.5f));
        snprintf(acceleration_text, sizeof(acceleration_text),
                 "ACCELERATION  %.1f", definition->acceleration);
        snprintf(cornering_text, sizeof(cornering_text),
                 "CORNERING GRIP  %.1f", definition->max_lateral_acceleration);

        draw_text(buffer, "SELECT VEHICLE", 31.0f, 105.0f,
                  0.48f, white);
        draw_rect(30.0f, 132.0f, 340.0f, 74.0f, selected_panel);
        draw_rect(30.0f, 132.0f, 5.0f, 74.0f, gold);
        draw_text(buffer, definition->name, 48.0f, 143.0f,
                  0.66f, white);
        draw_text(buffer, definition->class_name, 49.0f, 169.0f,
                  0.30f, muted);
        draw_text(buffer, speed_text, 218.0f, 140.0f,
                  0.28f, white);
        draw_text(buffer, acceleration_text, 218.0f, 160.0f,
                  0.28f, white);
        draw_text(buffer, cornering_text, 218.0f, 180.0f,
                  0.28f, white);
        draw_text(buffer, "UP/DOWN CHANGE CAR   A CONTINUE   B BACK",
                  30.0f, 229.0f, 0.22f, gold);
    }
    else if (page == MENU_PAGE_PAINT)
    {
        const VehicleDefinition* definition =
            vehicle_get_definition((VehicleModelId)selected_vehicle);
        char title[48];
        snprintf(title, sizeof(title), "CUSTOMIZE %s", definition->name);
        draw_text(buffer, title, 31.0f, 105.0f,
                  0.43f, white);
        draw_text(buffer, "SELECT BODY PAINT", 31.0f, 124.0f,
                  0.27f, muted);

        const SaveData* saved = save_get_data();
        for (unsigned i = 0; i < NPC_COLOR_COUNT; i++)
        {
            const float x = 15.0f + (float)i * 46.0f;
            const bool unlocked = saved == NULL ||
                save_is_paint_unlocked(selected_vehicle, i);
            const u32 swatch = unlocked
                ? C2D_Color32(color_values[i][0], color_values[i][1],
                              color_values[i][2], 255)
                : C2D_Color32(52, 58, 65, 255);
            draw_rect(x, 151.0f, 42.0f, 34.0f,
                      selected_color == i ? gold : border);
            draw_rect(x + 3.0f, 154.0f, 36.0f, 28.0f, swatch);
            if (!unlocked)
                draw_text(buffer, "LOCK", x + 5.0f, 163.0f,
                          0.18f, white);
            if (selected_color == i)
                draw_rect(x + 4.0f, 183.0f, 34.0f, 3.0f, gold);
        }

        draw_text(buffer, color_names[selected_color], 31.0f, 194.0f,
                  0.42f, white);
        draw_text(buffer, "GOLD: WIN CHAMPIONSHIP  CYAN: DRIFT COMBO X5",
                  18.0f, 211.0f, 0.18f, muted);
        draw_text(buffer, "LEFT/RIGHT PAINT   A CONTINUE   B BACK",
                  30.0f, 229.0f, 0.22f, gold);
    }
    else
    {
        draw_text(buffer, "SELECT CONDITIONS", 31.0f, 105.0f,
                  0.48f, white);
        for (unsigned i = 0u; i < ENVIRONMENT_PRESET_COUNT; i++)
        {
            const float y = 124.0f + (float)i * 20.0f;
            draw_rect(30.0f, y, 340.0f, 18.0f,
                      selected_environment == (EnvironmentPreset)i
                          ? selected_panel : panel);
            if (selected_environment == (EnvironmentPreset)i)
                draw_rect(30.0f, y, 4.0f, 18.0f, gold);
            draw_text(buffer, environment_names[i], 46.0f, y + 1.0f,
                      0.30f,
                      selected_environment == (EnvironmentPreset)i
                          ? white : muted);
        }
        draw_text(buffer, "DAY/NIGHT CYCLE  /  UP/DOWN SELECT",
                  30.0f, 214.0f, 0.22f, muted);
        draw_text(buffer, "A START RACE   B BACK",
                  30.0f, 229.0f, 0.22f, gold);
    }
}

bool menu_run(char* selected_track, size_t selected_track_size,
              VehicleModelId* selected_vehicle, NpcColor* selected_color,
              GameMode* selected_mode,
              EnvironmentPreset* selected_environment)
{
    if (selected_track == NULL || selected_track_size == 0u ||
        selected_vehicle == NULL || selected_color == NULL ||
        selected_mode == NULL || selected_environment == NULL)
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

    MenuPage page = MENU_PAGE_HOME;
    GameMode mode = (unsigned)*selected_mode < GAME_MODE_COUNT
        ? *selected_mode : GAME_MODE_SINGLE_RACE;
    unsigned selected_circuit = 0u;
    unsigned vehicle_index = (unsigned)*selected_vehicle;
    if (vehicle_index >= VEHICLE_MODEL_COUNT)
        vehicle_index = VEHICLE_MODEL_NSX;
    unsigned color_index = (unsigned)*selected_color;
    if (color_index >= NPC_COLOR_COUNT)
        color_index = NPC_COLOR_RED;
    EnvironmentPreset environment = *selected_environment;
    if (environment < ENVIRONMENT_PRESET_CLEAR ||
        environment >= ENVIRONMENT_PRESET_COUNT)
        environment = ENVIRONMENT_PRESET_CLEAR;
    bool finished = false;

    while (aptMainLoop() && !finished)
    {
        hidScanInput();
        const u32 down = hidKeysDown();

        if ((down & KEY_START) != 0u)
            break;

        if (page == MENU_PAGE_HOME)
        {
            if ((down & KEY_A) != 0u)
                page = MENU_PAGE_MODE;
        }
        else if (page == MENU_PAGE_MODE)
        {
            if ((down & KEY_B) != 0u)
                page = MENU_PAGE_HOME;
            if ((down & KEY_UP) != 0u)
                mode = mode == GAME_MODE_SINGLE_RACE
                    ? (GameMode)(GAME_MODE_COUNT - 1u)
                    : (GameMode)((unsigned)mode - 1u);
            if ((down & KEY_DOWN) != 0u)
                mode = (GameMode)(((unsigned)mode + 1u) % GAME_MODE_COUNT);
            if ((down & KEY_A) != 0u)
                page = MENU_PAGE_CIRCUIT;
        }
        else if (page == MENU_PAGE_CIRCUIT)
        {
            if ((down & KEY_B) != 0u)
                page = MENU_PAGE_MODE;
            if ((down & KEY_UP) != 0u)
                selected_circuit = selected_circuit == 0u
                    ? (unsigned)CIRCUIT_COUNT - 1u
                    : selected_circuit - 1u;
            if ((down & KEY_DOWN) != 0u)
                selected_circuit = (selected_circuit + 1u) % CIRCUIT_COUNT;
            if ((down & KEY_A) != 0u)
            {
                const size_t id_length = strlen(circuit_ids[selected_circuit]) + 1u;
                if (id_length <= selected_track_size)
                {
                    strcpy(selected_track, circuit_ids[selected_circuit]);
                    page = MENU_PAGE_VEHICLE;
                }
            }
        }
        else if (page == MENU_PAGE_VEHICLE)
        {
            if ((down & KEY_B) != 0u)
                page = MENU_PAGE_CIRCUIT;
            if ((down & KEY_UP) != 0u)
                vehicle_index = vehicle_index == 0u
                    ? VEHICLE_MODEL_COUNT - 1u : vehicle_index - 1u;
            if ((down & KEY_DOWN) != 0u)
                vehicle_index = (vehicle_index + 1u) % VEHICLE_MODEL_COUNT;
            if ((down & KEY_A) != 0u)
                page = MENU_PAGE_PAINT;
        }
        else if (page == MENU_PAGE_PAINT)
        {
            if ((down & KEY_B) != 0u)
                page = MENU_PAGE_VEHICLE;
            if ((down & KEY_LEFT) != 0u)
                color_index = menu_next_unlocked_paint(
                    vehicle_index, color_index, -1);
            if ((down & KEY_RIGHT) != 0u)
                color_index = menu_next_unlocked_paint(
                    vehicle_index, color_index, 1);
            if ((down & KEY_A) != 0u)
            {
                *selected_vehicle = (VehicleModelId)vehicle_index;
                *selected_color = (NpcColor)color_index;
                page = MENU_PAGE_WEATHER;
            }
        }
        else
        {
            if ((down & KEY_B) != 0u)
                page = MENU_PAGE_PAINT;
            if ((down & KEY_UP) != 0u)
                environment = environment == ENVIRONMENT_PRESET_CLEAR
                    ? (EnvironmentPreset)(ENVIRONMENT_PRESET_COUNT - 1u)
                    : (EnvironmentPreset)((unsigned)environment - 1u);
            if ((down & KEY_DOWN) != 0u)
                environment = (EnvironmentPreset)(
                    ((unsigned)environment + 1u) % ENVIRONMENT_PRESET_COUNT);
            if ((down & KEY_A) != 0u)
            {
                *selected_vehicle = (VehicleModelId)vehicle_index;
                *selected_color = (NpcColor)color_index;
                *selected_mode = mode;
                *selected_environment = environment;
                result = true;
                finished = true;
            }
        }

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_Prepare();
        draw_menu(target, text_buffer, page,
                  selected_circuit, vehicle_index, color_index, mode,
                  environment);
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
