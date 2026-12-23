/* RunWii: a Wii port of the Flash game by player_03. */
#include <gccore.h>
#include <stdlib.h>
#include <time.h>
#include <wiiuse/wpad.h>

#include "app.h"
#include "audio.h"
#include "game.h"
#include "gfx.h"
#include "save.h"

#define REPEAT_DELAY 18
#define REPEAT_RATE 5

/* True on the first frame a direction is held, then again at a steady rate. */
static bool repeat(bool held, int *count)
{
    if (!held) {
        *count = 0;
        return false;
    }
    int n = (*count)++;
    return n == 0 || (n >= REPEAT_DELAY && (n - REPEAT_DELAY) % REPEAT_RATE == 0);
}

static void read_input(input *in)
{
    static int counts[4];
    WPAD_ScanPads();
    PAD_ScanPads();
    u32 wh = WPAD_ButtonsHeld(0), wd = WPAD_ButtonsDown(0);
    u16 ph = PAD_ButtonsHeld(0), pd = PAD_ButtonsDown(0);
    s8 sx = PAD_StickX(0), sy = PAD_StickY(0);

    /* The Wii Remote is held sideways, so D-pad up points left. */
    in->left = (wh & (WPAD_BUTTON_UP | WPAD_CLASSIC_BUTTON_LEFT)) || (ph & PAD_BUTTON_LEFT) || sx < -40;
    in->right = (wh & (WPAD_BUTTON_DOWN | WPAD_CLASSIC_BUTTON_RIGHT)) || (ph & PAD_BUTTON_RIGHT) || sx > 40;
    in->up = (wh & (WPAD_BUTTON_RIGHT | WPAD_CLASSIC_BUTTON_UP)) || (ph & PAD_BUTTON_UP) || sy > 40;
    in->down = (wh & (WPAD_BUTTON_LEFT | WPAD_CLASSIC_BUTTON_DOWN)) || (ph & PAD_BUTTON_DOWN) || sy < -40;
    in->jump = (wh & (WPAD_BUTTON_2 | WPAD_CLASSIC_BUTTON_A | WPAD_CLASSIC_BUTTON_B)) ||
               (ph & PAD_BUTTON_A);
    in->confirm_held = (wh & (WPAD_BUTTON_2 | WPAD_CLASSIC_BUTTON_A)) || (ph & PAD_BUTTON_A);
    in->confirm = (wd & (WPAD_BUTTON_2 | WPAD_CLASSIC_BUTTON_A)) || (pd & PAD_BUTTON_A);
    in->back = (wd & (WPAD_BUTTON_1 | WPAD_CLASSIC_BUTTON_B)) || (pd & PAD_BUTTON_B);
    in->pause = (wd & (WPAD_BUTTON_PLUS | WPAD_CLASSIC_BUTTON_PLUS)) || (pd & PAD_BUTTON_START);
    in->replay = (wd & (WPAD_BUTTON_MINUS | WPAD_CLASSIC_BUTTON_MINUS)) || (pd & PAD_TRIGGER_Z);
    in->quit = wd & (WPAD_BUTTON_HOME | WPAD_CLASSIC_BUTTON_HOME);

    in->move_left = repeat(in->left, &counts[0]);
    in->move_right = repeat(in->right, &counts[1]);
    in->move_up = repeat(in->up, &counts[2]);
    in->move_down = repeat(in->down, &counts[3]);

}

int main(int argc, char **argv)
{
    gfx_init();
    WPAD_Init();
    WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS);
    PAD_Init();
    audio_init();
    save_init(argc > 0 ? argv[0] : NULL);
    srand(time(NULL));
    app_init();

    input in = { 0 };
    bool to_wii_menu = false;
    while (SYS_MainLoop()) {
        read_input(&in);
        if (!app_frame(&in)) {
            to_wii_menu = true;
            break;
        }
    }

    app_shutdown();
    audio_close();
    if (to_wii_menu)
        SYS_ResetSystem(SYS_RETURNTOMENU, 0, 0);
    return 0;
}
