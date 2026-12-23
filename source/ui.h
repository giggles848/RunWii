/* A very small menu system: draw the items every frame, then move between them. */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>

#include "app.h"

#define UI_GREY 0x828282
#define UI_LIT  0xE8E8E8
#define UI_GREEN 0x00CC00
#define UI_START_GREEN 0x3AE401

void ui_begin(const input *in);
void ui_end(void);
void ui_reset(int item);                        /* call when the screen changes */
bool ui_item(float x, float y, float w, float h, bool *lit);
bool ui_button(float x, float y, float size, const char *label);
bool ui_radio(float x, float y, const char *label, bool checked);
bool ui_art(int image, int over, float x, float y);
void ui_panel(float x, float y, float w, float h);

#endif
