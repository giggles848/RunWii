/*
 * Screens and progress, following the menus, countdown, level complete and
 * unlock rules of the original ActionScript.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "audio.h"
#include "editor.h"
#include "game.h"
#include "gfx.h"
#include "save.h"
#include "ui.h"

#define FRAME_TIME (1.0f / 60.0f)
#define MAX_STEP 0.02f
#define STARTER_END 51.0f
#define TEXT_END 250.0f

enum { MENU, SELECT, PLAY, PAUSE, CONTROLS, CREDITS, FINISHED, EDITOR };
enum { ADVENTURE, INFINITE };

static int screen, next_screen;
static float cube[4];                 /* menu circles: 0 is round, 10 is a cube */
static int mode, level;
static double difficulty;
static float level_scale = 1;
static bool playtesting;
static bool home_open, exit_chosen;
static bool wait_release;             /* a button used in a menu must not also jump */

static float starter, hint;
static int beeps;
static bool complete;

static int pause_intensity;
static double pause_difficulty;

static int first_item(int s)
{
    return s == SELECT ? 1 : 0;
}

static void go(int s)
{
    if (s == PLAY)
        wait_release = true;
    next_screen = s;
}

/*
 * How much further out each side of the screen is than at 4:3. Items near a side
 * move by this much; it is zero on a 4:3 screen.
 */
static float side_shift(void)
{
    return (gfx_view_width() - VIEW_W_43) / 2;
}

static bool intense_unlocked(void)
{
    return save.max_level > level_count || save.max_difficulty > 99;
}

static double best_difficulty(void)
{
    return save.intensity == 2 ? save.max_difficulty_intense : save.max_difficulty;
}

static int best_level(void)
{
    return save.intensity == 2 ? save.max_level_intense : save.max_level;
}

static bool mode_complete(void)
{
    return mode == INFINITE ? difficulty > 99 : level > level_count;
}

static void clean_save(void)
{
    int top = level_count + 1;
    if (save.max_level < 1) save.max_level = 1;
    if (save.max_level_intense < 1) save.max_level_intense = 1;
    if (save.max_level_intense > top) save.max_level_intense = top;
    if (save.max_level_intense > save.max_level) save.max_level = save.max_level_intense;
    if (save.max_level > top) save.max_level = top;
    if (!(save.max_difficulty >= 20 && save.max_difficulty <= 100)) save.max_difficulty = 20;
    if (!(save.max_difficulty_intense >= 20 && save.max_difficulty_intense <= 100))
        save.max_difficulty_intense = 20;
    if (save.intensity < 0 || save.intensity > 2) save.intensity = 0;
    if (save.intensity == 2 && !intense_unlocked()) save.intensity = 1;
}

static void reset_countdown(void)
{
    starter = 1;
    hint = 1;
    beeps = 0;
    complete = false;
}

static void start_level(void)
{
    if (mode_complete()) {
        go(FINISHED);
        return;
    }
    if (mode == INFINITE) {
        game_load_infinite(difficulty);
        level_scale = 1 + difficulty / 300;
    } else {
        game_load_adventure(level);
        difficulty = 10 + level * 60.0 / level_count;
        level_scale = 1 + level * 0.005f;
    }
    reset_countdown();
    go(PLAY);
}

static void finish_level(void)
{
    complete = true;
    if (playtesting)
        return;

    if (mode == ADVENTURE) {
        level++;
        int *best = save.intensity == 2 ? &save.max_level_intense : &save.max_level;
        if (level <= level_count + 1 && level > *best) {
            *best = level;
                        clean_save();
        }
    } else {
        if (difficulty == 99) {
            save.infinite_completions++;
            if (best_difficulty() != 100)
                difficulty = 100;
        } else {
            int deaths = game_deaths();
            double gain = deaths == 0 ? 10 : fmax(5 - deaths / sqrt(difficulty), 2);
            difficulty = fmin(difficulty + gain, 99);
        }
        if (save.intensity == 2 && save.max_difficulty_intense < difficulty)
            save.max_difficulty_intense = difficulty;
        if (save.max_difficulty < difficulty)
            save.max_difficulty = difficulty;
    }
    save_write();
    if (mode_complete())
        go(FINISHED);
}

static void to_menu(void)
{
    playtesting = false;
    save_write();
    go(MENU);
}

/* Text with the dark edge the original lettering has. */
static void edged_text(int font, float x, float y, float size, uint32_t rgb, uint32_t edge,
                       const char *text)
{
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            if (dx || dy)
                gfx_text(font, x + dx * 1.5f, y + dy * 1.5f, size, 0, edge, 1, text);
    gfx_text(font, x, y, size, 0, rgb, 1, text);
}

static void draw_hud(float view_w)
{
    /* The hint scrolls from the right edge to far off the left. */
    if (game_title()[0] && hint < TEXT_END) {
        float x = 279.5f + (view_w - VIEW_W_43) / 2 - (hint - 1) * 10.53f;
        gfx_text(FONT_UI, x, -132, 30, -1, UI_GREEN, 1, game_title());
    }
    if (starter < STARTER_END) {
        int image = starter < 12 ? IMG_START0 : starter < 26 ? IMG_START1
                  : starter < 41 ? IMG_START2 : IMG_START3;
        float alpha = starter > 45 ? (STARTER_END - starter) / 6 : 1;
        gfx_image(image, 0, 13, 1, 0xFFFFFF, alpha);
        if (starter < 41 && !playtesting) {
            char text[16];
            if (mode == ADVENTURE)
                snprintf(text, sizeof(text), "Level %d", level);
            else
                snprintf(text, sizeof(text), "%d%%", (int)floor(difficulty + 0.5));
            gfx_text(FONT_BIG, 0, -45, 50, 0, UI_START_GREEN, 1, text);
        }
    }
}

static void update_countdown(float time)
{
    if (hint < TEXT_END)
        hint += 20 * time;
    if (starter >= STARTER_END)
        return;
    if (game_past_start()) {
        starter = STARTER_END;
        return;
    }
    starter += 12 * time;
    static const float at[3] = { 12, 26, 41 };
    if (beeps < 3 && starter >= at[beeps]) {
        if (!save.sound_muted)
            audio_play(beeps == 2 ? SOUND_GO : SOUND_READY);
        beeps++;
    }
}

static void play_screen(const input *in, float view_w)
{
    const float side = side_shift();
    float time = FRAME_TIME * (playtesting ? 1 : level_scale);
    time *= save.intensity == 1 ? 1.5f : save.intensity > 1 ? 2.0f : 1.0f;
    if (time > 0.2f)
        time = 0.2f;

    game_input held = { in->left, in->right, in->jump };
    for (float left = time; left > 0; left -= MAX_STEP)
        game_step(left > MAX_STEP ? MAX_STEP : left, &held);
    update_countdown(time);

    game_draw(time, view_w);
    draw_hud(view_w);

    if (!playtesting)
        gfx_art(IMG_OPTIONS, 162.5f + side, -189, 1, 0xFFFFFF, 1);

    if (complete) {
        float size = 240 / gfx_text_width(FONT_BIG, 1, "Press space to continue");
        gfx_art(IMG_COMPLETE, -153.25f, -28.05f, 1, 0xFFFFFF, 1);
        edged_text(FONT_BIG, -1, 33, size, UI_START_GREEN, 0x145000,
                   playtesting ? "Press 2 to keep editing" : "Press 2 to continue");
        if (mode == ADVENTURE && !playtesting)
            edged_text(FONT_BIG, -1, 63, size, UI_START_GREEN, 0x145000, "Press - to replay level");
        if (in->confirm) {
            if (playtesting) {
                playtesting = false;
                editor_resume();
                go(EDITOR);
            } else {
                start_level();
            }
        } else if (in->replay && mode == ADVENTURE && !playtesting) {
            level--;
            start_level();
        }
    } else if (game_level_done() && starter >= STARTER_END) {
        finish_level();
    }

    if (in->pause && !complete) {
        if (playtesting) {
            playtesting = false;
            editor_resume();
            go(EDITOR);
        } else {
            pause_intensity = save.intensity;
            pause_difficulty = floor(difficulty + 0.5);
            go(PAUSE);
        }
    }
}

static void open_home(void)
{
    home_open = true;
    ui_reset(1);        /* "No" starts highlighted */
}

static void close_home(void)
{
    home_open = false;
    wait_release = true;
    ui_reset(first_item(screen));
}

static bool home_button(float x, float y, const char *label)
{
    bool lit;
    bool chosen = ui_item(x, y, 72, 56, &lit);
    gfx_image(IMG_NUMBER, x, y, lit ? 1.15f : 1, lit ? 0xFFFFFF : 0xB8B8B8, 1);
    gfx_text(FONT_UI, x, y, 28, 0, lit ? 0x007000 : 0x222222, 1, label);
    return chosen;
}

static void home_screen(const input *in, float view_w)
{
    /* The tunnel stays visible, frozen, behind the question. */
    if (screen == PLAY || screen == PAUSE)
        game_draw(0, view_w);
    gfx_fade(0.7f);

    gfx_rect(-168, -118, 336, 210, 0x141428, 1);     /* fills the monitor's window */
    gfx_image(IMG_MONITOR, 0, -10, 1.25f, 0xFFFFFF, 1);
    gfx_text(FONT_UI, 0, -70, 28, 0, UI_LIT, 1, "Exit to the Wii Menu?");
    gfx_text(FONT_UI, 0, -36, 18, 0, UI_GREY, 1,
             save_available() ? "Your progress is saved." : "Progress cannot be saved.");

    if (home_button(-62, 34, "Yes"))
        exit_chosen = true;
    if (home_button(62, 34, "No") || in->back || in->quit)
        close_home();
}

/* The speed picker; (x, y) is its origin in the original movie. */
static void speed_radios(float x, float y)
{
    static const float row[3] = { -13.7f, 9.1f, 31.3f };
    int count = intense_unlocked() ? 3 : 2;
    gfx_art(IMG_SPEED_TITLE, x, y, 1, 0xFFFFFF, 1);
    gfx_art(IMG_SPEED_LABELS, x, y, 1, 0xFFFFFF, 1);
    if (count == 3)
        gfx_art(IMG_SPEED_INTENSE, x - 3.9f, y + 31.1f, 1, 0xFFFFFF, 1);
    for (int i = 0; i < count; i++) {
        float cx = x - 50, cy = y + row[i];
        bool lit;
        if (ui_item(cx + 40, cy, 100, 22, &lit))
            save.intensity = i;
        gfx_art(IMG_RADIO0, cx, cy, lit ? 0.26f : 0.208f, 0xFFFFFF, 1);
        if (save.intensity == i)
            gfx_art(IMG_CHECK, cx + 0.3f, cy - 0.4f, lit ? 0.26f : 0.208f, 0xFFFFFF, 1);
    }
}

/*
 * A big menu circle. As in the original, it turns into a cube while highlighted,
 * stays one, and turns back when the highlight leaves (30 frames a second).
 */
static bool mode_radio(int n, float x, float y, float width, bool checked)
{
    bool lit;
    bool chosen = ui_item(x + width / 2 - 20, y, width, 46, &lit);
    cube[n] = fminf(10, fmaxf(0, cube[n] + (lit ? 0.5f : -0.5f)));
    const float k = 0.413f;
    gfx_art(IMG_RADIO0 + (int)(cube[n] + 0.5f), x, y, k, 0xFFFFFF, 1);
    if (checked)
        gfx_art(IMG_CHECK, x + 1.3f * k, y - 1.8f * k, k, 0xFFFFFF, 1);
    return chosen;
}

static void menu_screen(void)
{
    const float side = side_shift();
    gfx_art(IMG_TITLE_RUN, 1.3f - side, -1.65f, 1, 0xFFFFFF, 1);
    gfx_art(IMG_MENU_LABELS, 1.3f - side, -1.65f, 1, 0xFFFFFF, 1);
    gfx_art(IMG_EDIT_LABEL, -141.4f - side, 39.05f, 1, 0xFFFFFF, 1);
    if (mode_radio(0, -238.1f - side, -107.35f, 230, best_level() > level_count)) {
        mode = ADVENTURE;
        if (best_level() <= 1) {
            level = 1;
            start_level();
        } else {
            level = best_level() > level_count ? 1 : best_level();
            game_load_adventure(level);
            go(SELECT);
        }
    }
    if (mode_radio(1, -237.5f - side, -34.25f, 200, best_difficulty() >= 100)) {
        mode = INFINITE;
        difficulty = fmin(99, best_difficulty());
        start_level();
    }
    if (mode_radio(2, -237.5f - side, 39.75f, 170, false)) {
        editor_open();
        go(EDITOR);
    }
    if (mode_radio(3, -237.5f - side, 155.75f, 130, false))
        go(CREDITS);

    speed_radios(174.4f + side, 136.65f);
    if (ui_button(0, 188, 17, "Wii Menu"))
        open_home();
    if (!save_available())
        gfx_text(FONT_UI, 270 + side, -188, 15, 1, 0xE0A040, 1, "No SD card or USB drive: progress will not be saved");
}

static void select_screen(const input *in)
{
    const float side = side_shift();
    int top = best_level() > level_count ? level_count : best_level();

    gfx_clip(-131, -112, 262, 162);
    gfx_set_transform(0.5f, 0, -40);
    game_draw_preview(gfx_view_width());
    gfx_set_transform(1, 0, 0);
    gfx_clip(0, 0, 0, 0);
    gfx_art(IMG_MONITOR, 0.1f, -28.45f, 1, 0xFFFFFF, 1);
    gfx_art(IMG_TITLE_SELECT, 1.3f - side, -1.65f, 1, 0xFFFFFF, 1);

    int change = 0;
    bool lit;
    if (ui_item(-144.5f, 136.25f, 66, 52, &lit))
        change = -1;
    gfx_art(lit ? IMG_ARROW_OVER : IMG_ARROW, -112.5f, 161.35f, -1, 0xFFFFFF, 1);
    bool start = ui_item(0, 137, 88, 68, &lit);
    gfx_art(lit ? IMG_PLATE_OVER : IMG_PLATE, -43.5f, 102.35f, 1, 0xFFFFFF, 1);
    char text[8];
    snprintf(text, sizeof(text), "%d", level);
    edged_text(FONT_UI, 0, 137, 44, lit ? UI_LIT : 0x9A9A9A, 0x1A1A1A, text);
    gfx_text(FONT_UI, 0.8f, 137, 44, 0, lit ? UI_LIT : 0x9A9A9A, 1, text);
    if (ui_item(145.7f, 136.25f, 66, 52, &lit))
        change = 1;
    gfx_art(lit ? IMG_ARROW_OVER : IMG_ARROW, 113.7f, 111.15f, 1, 0xFFFFFF, 1);
    bool back = ui_art(IMG_BACK, IMG_BACK_OVER, -231.6f - side, 196.75f);

    /* -/+ step through the levels without moving the highlight. */
    if (in->replay)
        change = -1;
    if (in->pause)
        change = 1;
    if (change) {
        level = (level - 1 + change + top) % top + 1;
        game_load_adventure(level);
    }
    if (start)
        start_level();
    else if (back || in->back)
        go(MENU);
}

static void leave_pause(void)
{
    if (mode == INFINITE && pause_difficulty != floor(difficulty + 0.5)) {
        difficulty = pause_difficulty;
        start_level();
    } else if (pause_intensity != save.intensity) {
        /* A different speed restarts the level. */
        if (mode == ADVENTURE && level > best_level())
            level = best_level();
        if (mode == INFINITE)
            difficulty = fmin(difficulty, best_difficulty());
        start_level();
    } else {
        go(PLAY);
    }
    save_write();
}

static void pause_screen(const input *in, float view_w)
{
    const float side = side_shift();
    gfx_rect(-view_w / 2, -VIEW_H / 2, view_w, VIEW_H, 0x000000, 1);

    if (ui_art(IMG_PAUSE_BACK, IMG_PAUSE_BACK_OVER, -229 - side, 193))
        leave_pause();
    if (ui_art(IMG_MAIN_MENU, IMG_MAIN_MENU_OVER, -164.2f - side, -188))
        to_menu();
    if (ui_art(IMG_SET_CONTROLS, IMG_SET_CONTROLS_OVER, 214 + side, -189))
        go(CONTROLS);

    if (mode == ADVENTURE) {
        if (ui_art(IMG_SELECT_LEVEL, IMG_SELECT_LEVEL_OVER, -140.3f - side, -160.5f)) {
            if (level > best_level())
                level = best_level();
            game_load_adventure(level);
            go(SELECT);
        }
    } else {
        char text[16];
        double most = fmin(99, best_difficulty());
        gfx_art(IMG_DIFFICULTY, -152.7f - side, -150.8f, 1, 0xFFFFFF, 1);
        gfx_rect(-127 - side, -159, 63, 38, 0xFFFFFF, 1);
        snprintf(text, sizeof(text), "%d%%", (int)pause_difficulty);
        gfx_text(FONT_UI, -95.5f - side, -140, 28, 0, 0x000000, 1, text);
        if (ui_button(-42 - side, -140, 30, " - "))
            pause_difficulty = fmax(5, pause_difficulty - 1);
        if (ui_button(-8 - side, -140, 30, " + "))
            pause_difficulty = fmin(most, pause_difficulty + 1);
        bool again = ui_button(-195 - side, -95, 28, "Randomize");
        gfx_text(FONT_UI, -194.2f - side, -95, 28, 0, UI_GREY, 1, "Randomize");
        if (again) {
            difficulty = pause_difficulty;
            start_level();
        }
    }

    speed_radios(-198.9f - side, 9.1f);
    if (ui_art(save.song_muted ? IMG_UNMUTE_MUSIC : IMG_MUTE_MUSIC,
               save.song_muted ? IMG_UNMUTE_MUSIC_OVER : IMG_MUTE_MUSIC_OVER, 171.2f + side, 132.8f))
        save.song_muted = !save.song_muted;
    if (ui_art(save.sound_muted ? IMG_UNMUTE_SOUND : IMG_MUTE_SOUND,
               save.sound_muted ? IMG_UNMUTE_SOUND_OVER : IMG_MUTE_SOUND_OVER, 165.9f + side, 167.8f))
        save.sound_muted = !save.sound_muted;

    if ((in->back || in->pause) && next_screen == PAUSE)
        leave_pause();
}

static void controls_screen(const input *in)
{
    static const char *const lines[] = {
        "Wii Remote (sideways): D-pad to run, 2 to jump, + to pause",
        "Classic or Pro: D-pad or stick to run, A or B to jump, + to pause",
        "GameCube: D-pad or stick to run, A to jump, Start to pause",
        "Menus: D-pad to select, 2 to choose, 1 to go back",
        "Level select: - and + change level",
        "HOME: exit to the Wii Menu",
    };
    for (int i = 0; i < 6; i++)
        gfx_text(FONT_UI, 0, -100 + i * 34, 19, 0, UI_GREY, 1, lines[i]);
    if (ui_button(0, 130, 24, "back") || in->back)
        go(PAUSE);
}

static void credits_screen(const input *in)
{
    const float side = side_shift();
    static const char *const lines[3] = {
        "Programming by Joseph Cloutier (player_03)",
        "Animation and art by Alex Ostroff (xelaO)",
        "Song - Space Theme (unknown author)",
    };
    static const float y[3] = { -36, 24, 85 };
    float size = 441 / gfx_text_width(FONT_UI, 1, lines[0]);

    gfx_art(IMG_TITLE_CREDITS, 1.3f - side, -1.65f, 1, 0xFFFFFF, 1);
    for (int i = 0; i < 3; i++)
        for (int pass = 0; pass < 2; pass++)     /* drawn twice to look bold */
            gfx_text(FONT_UI, -258 - side + pass * 0.7f, y[i], size, -1, UI_GREY, 1, lines[i]);
    gfx_text(FONT_UI, 265 + side, 160, 15, 1, UI_GREY, 1, "Wii port: giggles");
    gfx_text(FONT_UI, 265 + side, 182, 15, 1, UI_GREY, 1, "Gudea (A. Mingote) and Contrail One fonts, SIL OFL");
    if (ui_art(IMG_BACK, IMG_BACK_OVER, -231.6f - side, 196.75f) || in->back)
        go(MENU);
}

static void finished_screen(void)
{
    static const char *const adventure[] = { "You've reached the end of the tunnel.",
                                             "You may now choose to play in Intense mode." };
    static const char *const infinite[] = { "You've reached infinity!",
                                            "Infinite mode will no longer get harder, but you can still play it." };
    static const char *const intense[] = { "Congratulations - you've beaten the game on intense difficulty.",
                                           "I'm impressed." };
    const char *const *lines = mode == INFINITE ? infinite : save.intensity == 2 ? intense : adventure;

    gfx_text(FONT_UI, 0, -90, 20, 0, UI_LIT, 1, lines[0]);
    gfx_text(FONT_UI, 0, -60, 20, 0, UI_LIT, 1, lines[1]);
    if (ui_radio(-80, 10, "Adventure mode", best_level() > level_count)) {
        mode = ADVENTURE;
        level = 1;
        game_load_adventure(level);
        go(SELECT);
    }
    if (ui_radio(-80, 46, "Infinite mode", best_difficulty() >= 100)) {
        mode = INFINITE;
        difficulty = fmin(99, best_difficulty());
        start_level();
    }
    if (ui_button(0, 110, 24, "Main Menu"))
        to_menu();
}

void app_init(void)
{
    clean_save();
    /* The one character the game has outside Kongregate. */
    gfx_load_costume(0);
    game_set_costume(0, costume_defs[0].count);
    screen = next_screen = MENU;
    ui_reset(0);
}

bool app_frame(const input *in)
{
    float view_w = gfx_view_width();
    screen = next_screen;
    if (screen != MENU)
        memset(cube, 0, sizeof(cube));

    input local = *in;
    if (wait_release) {
        if (!local.confirm_held && !local.jump)
            wait_release = false;
        local.jump = local.confirm_held = false;
    }
    in = &local;
    if (in->quit && !home_open) {
        open_home();
        local.quit = local.confirm = false;
    }

    /* The song only plays while a tunnel is open. */
    bool in_tunnel = screen == PLAY || screen == PAUSE || screen == CONTROLS || screen == EDITOR;
    audio_music(in_tunnel && !save.song_muted);

    gfx_begin_frame();
    gfx_starfield();
    ui_begin(in);
    switch (home_open ? -1 : screen) {
    case -1:       home_screen(in, view_w);  break;
    case MENU:     menu_screen();            break;
    case SELECT:   select_screen(in);        break;
    case PLAY:     play_screen(in, view_w);  break;
    case PAUSE:    pause_screen(in, view_w); break;
    case CONTROLS: controls_screen(in);      break;
    case CREDITS:  credits_screen(in);       break;
    case FINISHED: finished_screen();        break;
    case EDITOR:
        switch (editor_frame(in)) {
        case EDITOR_PLAYTEST:
            playtesting = true;
            mode = ADVENTURE;
            reset_countdown();
            go(PLAY);
            break;
        case EDITOR_EXIT:
            to_menu();
            break;
        default:
            break;
        }
        break;
    }
    ui_end();
    /* A new screen starts with its own highlight. */
    if (next_screen != screen)
        ui_reset(first_item(next_screen));
    gfx_end_frame();

    return !exit_chosen;
}

void app_shutdown(void)
{
    save_write();
}
