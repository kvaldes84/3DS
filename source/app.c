#include <3ds.h>
#include <stdint.h>

#include "app.h"
#include "diagnostics.h"
#include "game.h"

#define APP_MAX_FRAME_DELTA 0.25f

void app_run(void)
{
    gfxInitDefault();
    osSetSpeedupEnable(true);

    if (!game_init())
    {
        game_exit();
        gfxExit();
        osSetSpeedupEnable(false);
        return;
    }

    diagnostics_reset();
    TickCounter delta_timer;
    osTickCounterStart(&delta_timer);

    while (aptMainLoop() && game_is_running())
    {
        hidScanInput();
        const uint32_t keys_down = hidKeysDown();

        osTickCounterUpdate(&delta_timer);
        float frame_delta =
            (float)(osTickCounterRead(&delta_timer) * 0.001);
        if (frame_delta > APP_MAX_FRAME_DELTA)
            frame_delta = APP_MAX_FRAME_DELTA;

        diagnostics_frame_begin();
        diagnostics_update_begin();
        const unsigned simulation_steps =
            game_update(frame_delta, keys_down);
        diagnostics_update_end();

        if (game_is_running())
        {
            diagnostics_render_begin();
            game_draw(osGet3DSliderState());
            diagnostics_render_end();
        }

        diagnostics_frame_end(simulation_steps);
    }

    game_exit();
    gfxExit();
    osSetSpeedupEnable(false);
}
