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

/* Every controller slot is read, so any of them can play: Wii Remote, Classic Controller,
   Wii U Pro Controller (which reports itself as a Classic Controller) and GameCube. */
typedef struct {
    u32 wh, wd;             /* Wii Remote and Classic buttons, held and just pressed */
    u16 ph, pd;             /* GameCube buttons */
    int x, y;               /* sticks, -100 to 100, up is positive */
} pads;

static void stick(int *to, int value)
{
    if (abs(value) > abs(*to))
        *to = value;
}

/* A Classic or Pro stick as -100 to 100, using the range the controller reports. */
static int classic_axis(int pos, int center, int max)
{
    return max > center ? (pos - center) * 100 / (max - center) : 0;
}

static void read_pads(pads *p)
{
    *p = (pads){ 0 };
    WPAD_ScanPads();
    u32 gc = PAD_ScanPads();

    for (int c = 0; c < WPAD_MAX_WIIMOTES; c++) {
        u32 type;
        if (WPAD_Probe(c, &type) != WPAD_ERR_NONE)
            continue;
        /* The high bits belong to whatever is plugged in, and a Nunchuk's C and Z
           share them with the Classic D-pad. */
        u32 mask = type == WPAD_EXP_CLASSIC ? 0xFFFFFFFF : 0xFFFF;
        p->wh |= WPAD_ButtonsHeld(c) & mask;
        p->wd |= WPAD_ButtonsDown(c) & mask;
        if (type == WPAD_EXP_CLASSIC) {
            const struct joystick_t *l = &WPAD_Data(c)->exp.classic.ljs;
            stick(&p->x, classic_axis(l->pos.x, l->center.x, l->max.x));
            stick(&p->y, classic_axis(l->pos.y, l->center.y, l->max.y));
        }
    }
    for (int c = 0; c < PAD_CHANMAX; c++) {
        if (!(gc & (1u << c)))
            continue;
        p->ph |= PAD_ButtonsHeld(c);
        p->pd |= PAD_ButtonsDown(c);
        stick(&p->x, PAD_StickX(c) * 100 / 80);
        stick(&p->y, PAD_StickY(c) * 100 / 80);
    }
}

static void read_input(input *in)
{
    static int counts[4];
    pads p;
    read_pads(&p);
    u32 wh = p.wh, wd = p.wd;
    u16 ph = p.ph, pd = p.pd;

    /* The Wii Remote is held sideways, so D-pad up points left. */
    in->left = (wh & (WPAD_BUTTON_UP | WPAD_CLASSIC_BUTTON_LEFT)) || (ph & PAD_BUTTON_LEFT) || p.x < -50;
    in->right = (wh & (WPAD_BUTTON_DOWN | WPAD_CLASSIC_BUTTON_RIGHT)) || (ph & PAD_BUTTON_RIGHT) || p.x > 50;
    in->up = (wh & (WPAD_BUTTON_RIGHT | WPAD_CLASSIC_BUTTON_UP)) || (ph & PAD_BUTTON_UP) || p.y > 50;
    in->down = (wh & (WPAD_BUTTON_LEFT | WPAD_CLASSIC_BUTTON_DOWN)) || (ph & PAD_BUTTON_DOWN) || p.y < -50;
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
