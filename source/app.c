#include <3ds.h>
#include <stdio.h>

#include "app.h"

static void app_show_startup_screen(void)
{
    consoleInit(GFX_TOP, NULL);

    printf("\x1b[3;4HArcadeRacer");
    printf("\x1b[5;4HNintendo 3DS homebrew foundation");
    printf("\x1b[8;4HStage 0 - application startup test");
    printf("\x1b[11;4HThe project toolchain is running.");
    printf("\x1b[14;4HPress START to return to the Homebrew Launcher.");
}

void app_run(void)
{
    gfxInitDefault();
    app_show_startup_screen();

    while (aptMainLoop())
    {
        hidScanInput();

        const u32 keys_down = hidKeysDown();
        if ((keys_down & KEY_START) != 0)
        {
            break;
        }

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    gfxExit();
}
