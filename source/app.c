#include <3ds.h>
#include <citro3d.h>

#include "app.h"
#include "render.h"
#include "hud.h"

void app_run(void)
{
    gfxInitDefault();
    gfxSet3D(true);

    if (!render_init())
    {
        render_exit();
        gfxExit();
        return;
    }

    if (!hud_init())
    {
        hud_exit();
        render_exit();
        gfxExit();
        return;
    }

    while (aptMainLoop())
    {
        hidScanInput();

        const u32 keys_down = hidKeysDown();
        if ((keys_down & KEY_START) != 0)
            break;

        const float slider = osGet3DSliderState();

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        render_draw(slider);
        hud_draw(slider);
        C3D_FrameEnd(0);
    }

    hud_exit();
    render_exit();
    gfxExit();
}
