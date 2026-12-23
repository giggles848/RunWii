/* Edit mode: the tunnel unrolled into four walls of four tiles each. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "editor.h"
#include "game.h"
#include "gfx.h"
#include "save.h"
#include "ui.h"

#define CELL 30.0f
#define GAP 8.0f
#define LEFT -252.0f
#define BOTTOM 140.0f
#define ROWS 9

enum { TILES, OPTIONS, KEYBOARD };

static int page;
static int column, row, scroll;          /* column 0 is at the left of the screen */
static bool painting;
static int paint_value;
static char message[64];
static int message_time;
static char typing[TITLE_MAX + 1];
static bool capitals;

static void show(const char *text)
{
    snprintf(message, sizeof(message), "%s", text);
    message_time = 150;
}

static void set_page(int next)
{
    page = next;
    painting = false;
    ui_reset(0);
}

static bool load_saved(void)
{
    static char text[LEVEL_STRING_MAX];
    return load_level(text, sizeof(text)) && game_load_string(text);
}

void editor_open(void)
{
    if (!load_saved())
        game_load_infinite(30 + rand() % 40);
    column = 7;
    row = scroll = 0;
    message_time = 0;
    set_page(TILES);
}

void editor_resume(void)
{
    set_page(TILES);
}

static float column_x(int c)
{
    return LEFT + c * CELL + (c / 4) * GAP;
}

static uint32_t shade(uint32_t c, float k)
{
    int r = (c >> 16 & 0xFF) * k, g = (c >> 8 & 0xFF) * k, b = (c & 0xFF) * k;
    return r << 16 | g << 8 | b;
}

static void draw_tiles(void)
{
    static const char *const walls[4] = { "Ceiling", "Left wall", "Floor", "Right wall" };
    int length = game_length();
    uint32_t color = game_color();

    for (int w = 0; w < 4; w++)
        gfx_text(FONT_UI, column_x(w * 4) + CELL * 2, BOTTOM - ROWS * CELL - 14, 17, 0, UI_GREY, 1,
                 walls[w]);
    for (int r = scroll; r < scroll + ROWS && r < length; r++) {
        float y = BOTTOM - (r - scroll + 1) * CELL;
        for (int c = 0; c < 16; c++) {
            int flat = 15 - c;
            float x = column_x(c);
            gfx_rect(x + 1, y + 1, CELL - 2, CELL - 2, 0x2A2A40, 0.9f);
            if (game_tile(flat, r))
                gfx_rect(x + 2, y + 2, CELL - 4, CELL - 4,
                         shade(color, game_tile_locked(flat, r) ? 0.6f : 1), 1);
        }
    }
    if (row >= scroll && row < scroll + ROWS) {
        float x = column_x(column), y = BOTTOM - (row - scroll + 1) * CELL;
        gfx_rect(x, y, CELL, 3, 0xFFFFFF, 1);
        gfx_rect(x, y + CELL - 3, CELL, 3, 0xFFFFFF, 1);
        gfx_rect(x, y, 3, CELL, 0xFFFFFF, 1);
        gfx_rect(x + CELL - 3, y, 3, CELL, 0xFFFFFF, 1);
    }
    char text[96];
    snprintf(text, sizeof(text), "Row %d of %d", row + 1, length);
    gfx_text(FONT_UI, 0, BOTTOM + 18, 17, 0, UI_GREY, 1, text);
    gfx_text(FONT_UI, 0, BOTTOM + 36, 15, 0, UI_GREY, 1,
             "2: place or remove (hold to paint)    +: options    1: options");
}

static void tiles_page(const input *in)
{
    int length = game_length();

    column = (column + in->move_right - in->move_left + 16) % 16;
    row += in->move_up - in->move_down;
    if (row < 0)
        row = 0;
    if (row >= length)
        row = length - 1;
    if (row < scroll)
        scroll = row;
    if (row >= scroll + ROWS)
        scroll = row - ROWS + 1;

    int flat = 15 - column;
    if (in->confirm) {
        painting = true;
        paint_value = !game_tile(flat, row);
    }
    if (!in->confirm_held)
        painting = false;
    if (painting)
        game_set_tile(flat, row, paint_value);
    if (in->pause || in->back)
        set_page(OPTIONS);
    draw_tiles();
}

static void color_row(float y, const char *name, int shift)
{
    uint32_t color = game_color();
    int value = color >> shift & 0xFF;
    char text[24];
    snprintf(text, sizeof(text), "%s %d", name, value);
    gfx_text(FONT_UI, 60, y, 20, -1, UI_GREY, 1, text);
    int change = 0;
    if (ui_button(170, y, 24, " - "))
        change = -16;
    if (ui_button(215, y, 24, " + "))
        change = 16;
    if (change) {
        value += change;
        value = value < 0 ? 0 : value > 255 ? 255 : value;
        game_set_color((color & ~(0xFFu << shift)) | (uint32_t)value << shift);
    }
}

static editor_result options_page(const input *in)
{
    static char text[LEVEL_STRING_MAX];
    editor_result result = EDITOR_STAY;

    ui_panel(0, 0, 500, 370);
    if (ui_button(-150, -150, 26, "Playtest")) {
        game_rebuild();
        game_start();
        result = EDITOR_PLAYTEST;
    }
    if (ui_button(-150, -110, 22, "Fill"))
        game_fill(1);
    if (ui_button(-150, -76, 22, "Empty"))
        game_fill(0);
    if (ui_button(-150, -42, 22, "Add random tiles"))
        game_randomize();
    if (ui_button(-150, 14, 22, "Save")) {
        game_to_string(text, sizeof(text));
        show(save_level(text) ? "Saved to level.txt" : "Could not save: no SD card or USB drive");
    }
    if (ui_button(-150, 48, 22, "Load")) {
        if (load_saved())
            show("Loaded level.txt");
        else
            show("There is no readable level.txt");
        row = scroll = 0;
    }
    if (ui_button(-150, 102, 22, "Back to tiles"))
        set_page(TILES);
    if (ui_button(-150, 140, 22, "Exit edit mode"))
        result = EDITOR_EXIT;

    char line[32];
    snprintf(line, sizeof(line), "Level length: %d", game_length());
    gfx_text(FONT_UI, 100, -150, 20, 0, UI_GREY, 1, line);
    static const int steps[4] = { -10, -1, 1, 10 };
    static const char *const names[4] = { "-10", "-1", "+1", "+10" };
    for (int i = 0; i < 4; i++)
        if (ui_button(25 + i * 50, -115, 22, names[i])) {
            game_set_length(game_length() + steps[i]);
            if (row >= game_length())
                row = game_length() - 1;
            scroll = 0;
        }

    gfx_text(FONT_UI, 100, -72, 20, 0, UI_GREY, 1, "Set color");
    color_row(-42, "Red", 16);
    color_row(-10, "Green", 8);
    color_row(22, "Blue", 0);
    gfx_rect(60, 40, 170, 18, game_color(), 1);

    if (ui_button(100, 95, 22, "Set level text")) {
        snprintf(typing, sizeof(typing), "%s", game_title());
        capitals = !typing[0];
        set_page(KEYBOARD);
    }
    snprintf(line, sizeof(line), "%.26s%s", game_title(), strlen(game_title()) > 26 ? "..." : "");
    gfx_text(FONT_UI, 100, 125, 17, 0, UI_GREEN, 1, line);

    if (in->back || in->pause)
        set_page(TILES);
    return result;
}

static void keyboard_page(const input *in)
{
    static const char *const keys[4] = { "1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.?" };

    ui_panel(0, 0, 500, 370);
    int n = (int)strlen(typing);
    gfx_text(FONT_UI, 0, -160, 18, 0, UI_GREY, 1, "Level text");
    /* Only the end of a long line fits. */
    char shown[64];
    snprintf(shown, sizeof(shown), "%s_", typing + (n > 40 ? n - 40 : 0));
    gfx_text(FONT_UI, 0, -125, 22, 0, UI_GREEN, 1, shown);

    char add = 0;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 10; c++) {
            char label[2] = { keys[r][c], 0 };
            if (capitals && label[0] >= 'a' && label[0] <= 'z')
                label[0] -= 32;
            if (ui_button(-193.5f + c * 43, -70 + r * 40, 26, label))
                add = label[0];
        }
    if (ui_button(-190, 100, 22, capitals ? "abc" : "ABC"))
        capitals = !capitals;
    if (ui_button(-100, 100, 22, "Space"))
        add = ' ';
    if (ui_button(-20, 100, 22, "!"))
        add = '!';
    if (ui_button(30, 100, 22, "-"))
        add = '-';
    if (ui_button(110, 100, 22, "Delete") && n)
        typing[n - 1] = 0;
    if (add && n < TITLE_MAX) {
        typing[n] = add;
        typing[n + 1] = 0;
        capitals = false;
    }
    if (ui_button(190, 100, 22, "Done")) {
        game_set_title(typing);
        set_page(OPTIONS);
    }
    gfx_text(FONT_UI, 0, 155, 15, 0, UI_GREY, 1, "1: delete    +: done");
    if (in->back && n)
        typing[strlen(typing) - 1] = 0;
    if (in->pause) {
        game_set_title(typing);
        set_page(OPTIONS);
    }
}

editor_result editor_frame(const input *in)
{
    editor_result result = EDITOR_STAY;
    if (page == TILES)
        tiles_page(in);
    else if (page == OPTIONS)
        result = options_page(in);
    else
        keyboard_page(in);
    if (message_time > 0) {
        message_time--;
        gfx_text(FONT_UI, 0, -172, 18, 0, UI_GREEN, 1, message);
    }
    return result;
}
