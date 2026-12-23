/* A very small menu system: draw the items every frame, then move between them. */
#include <math.h>

#include "game.h"
#include "gfx.h"
#include "ui.h"

#define MAX_ITEMS 96

static struct { float x, y, w, h; } items[MAX_ITEMS];
static int count, focus;
static const input *current;

void ui_reset(int item)
{
    focus = item;
}

void ui_begin(const input *in)
{
    current = in;
    count = 0;
}

/* (x, y) is the center. Returns true when the item is chosen. */
bool ui_item(float x, float y, float w, float h, bool *lit)
{
    if (lit)
        *lit = false;
    if (count >= MAX_ITEMS)
        return false;
    int id = count++;
    items[id].x = x;
    items[id].y = y;
    items[id].w = w;
    items[id].h = h;

    bool focused = focus == id;
    if (lit)
        *lit = focused;
    return focused && current->confirm;
}

/* Moves the highlight to the nearest item in the pressed direction. */
void ui_end(void)
{
    if (focus >= count)
        focus = count - 1;
    if (focus < 0)
        focus = 0;
    int dx = current->move_right - current->move_left;
    int dy = current->move_down - current->move_up;
    if ((!dx && !dy) || !count)
        return;

    int best = -1;
    float best_score = 1e9f;
    for (int i = 0; i < count; i++) {
        float ox = items[i].x - items[focus].x, oy = items[i].y - items[focus].y;
        float along = dx ? ox * dx : oy * dy;
        float across = dx ? fabsf(oy) : fabsf(ox);
        if (along <= 1)
            continue;
        float score = along + across * 2.5f;
        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }
    if (best >= 0)
        focus = best;
}

bool ui_button(float x, float y, float size, const char *label)
{
    bool lit;
    float w = gfx_text_width(FONT_UI, size, label) + 14;
    bool chosen = ui_item(x, y, w, size + 8, &lit);
    gfx_text(FONT_UI, x, y, size, 0, lit ? UI_LIT : UI_GREY, 1, label);
    if (lit)
        gfx_rect(x - w / 2 + 6, y + size / 2 + 1, w - 12, 2, UI_LIT, 1);
    return chosen;
}

/* A button made of original art: the hover picture shows while it is highlighted. */
bool ui_art(int image, int over, float x, float y)
{
    const image_def *d = &image_defs[image];
    float unit = VIEW_H / 480.0f;
    float w = d->w * unit, h = d->h * unit;
    bool lit;
    bool chosen = ui_item(x + d->ox * unit + w / 2, y + d->oy * unit + h / 2, w, h, &lit);
    gfx_art(lit ? over : image, x, y, 1, 0xFFFFFF, 1);
    if (lit)
        gfx_rect(x + d->ox * unit, y + d->oy * unit + h, w, 2, UI_LIT, 1);
    return chosen;
}

/* A round check box with its label to the right; (x, y) is the middle of the circle. */
bool ui_radio(float x, float y, const char *label, bool checked)
{
    bool lit;
    float w = gfx_text_width(FONT_UI, 20, label);
    bool chosen = ui_item(x + (w + 24) / 2 - 10, y, w + 34, 26, &lit);
    gfx_art(IMG_RADIO0, x, y, 0.208f, 0xFFFFFF, 1);
    if (checked)
        gfx_art(IMG_CHECK, x + 0.3f, y - 0.4f, 0.208f, 0xFFFFFF, 1);
    gfx_text(FONT_UI, x + 15, y, 20, -1, lit ? UI_LIT : UI_GREY, 1, label);
    return chosen;
}

void ui_panel(float x, float y, float w, float h)
{
    gfx_rect(x - w / 2 - 3, y - h / 2 - 3, w + 6, h + 6, 0x333333, 1);
    gfx_rect(x - w / 2, y - h / 2, w, h, 0x15152A, 0.97f);
}
