#ifndef GFX_H
#define GFX_H

#include <stdint.h>

#include "assets.h"

enum { FONT_UI, FONT_BIG };

void gfx_init(void);
void gfx_begin_frame(void);
void gfx_end_frame(void);
float gfx_view_width(void);
int gfx_fb_width(void);

void gfx_load_costume(int index);
void gfx_set_transform(float scale, float x, float y);
void gfx_clip(float x, float y, float w, float h);

void gfx_starfield(void);
void gfx_fade(float alpha);
void gfx_rect(float x, float y, float w, float h, uint32_t rgb, float alpha);
void gfx_image_size(int id, float *w, float *h);
void gfx_image(int id, float x, float y, float scale, uint32_t tint, float alpha);
void gfx_art(int id, float x, float y, float scale, uint32_t tint, float alpha);
float gfx_text_width(int font, float size, const char *text);
void gfx_text(int font, float x, float y, float size, int align, uint32_t rgb, float alpha,
              const char *text);

#endif
