/* GX renderer. Coordinates are original stage pixels, centered on the screen. */
#include <gccore.h>
#include <malloc.h>
#include <math.h>
#include <string.h>
#include <zlib.h>

#include "assets.h"
#include "chars_bin.h"
#include "fonts_bin.h"
#include "game.h"
#include "gfx.h"
#include "images_bin.h"
#include "starfield_bin.h"

#define FIFO_SIZE (256 * 1024)
#define FRINGE 0.9f          /* about one screen pixel */
#define STAR_W 592           /* IA4 needs multiples of 8 x 4 */
#define STAR_H 552
#define MAX_FRAMES 96

static void *xfb[2];
static int back_buffer;
static GXRModeObj *mode;
static float view_w = VIEW_W_43;
static GXTexObj star_tex, sprite_tex[MAX_FRAMES], image_tex[IMG_COUNT], font_tex[2];
static u8 image_data[IMAGES_SIZE] ATTRIBUTE_ALIGN(32);
static u8 sprite_data[SPRITE_BUFFER] ATTRIBUTE_ALIGN(32);
static int sprite_frames;
static float sprite_px;
static float scale = 1, shift_x, shift_y;    /* used by the level preview */

static void use_color_only(void)
{
    GX_SetNumTexGens(0);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
}

static void use_texture(GXTexObj *tex)
{
    GX_LoadTexObj(tex, GX_TEXMAP0);
    GX_SetNumTexGens(1);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
}

void gfx_init(void)
{
    VIDEO_Init();
    mode = VIDEO_GetPreferredMode(NULL);

    /* The game runs at 60 Hz, so 50 Hz PAL consoles are switched to PAL60. */
    if (mode->viTVMode >> 2 == VI_PAL)
        mode = &TVEurgb60Hz480IntDf;

    if (CONF_GetAspectRatio() == CONF_ASPECT_16_9) {
        view_w = VIEW_W_169;
        mode->viWidth = 678;
        mode->viXOrigin = (VI_MAX_WIDTH_NTSC - 678) / 2;
    }

    xfb[0] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(mode));
    xfb[1] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(mode));
    VIDEO_Configure(mode);
    VIDEO_SetNextFramebuffer(xfb[0]);
    VIDEO_SetBlack(FALSE);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (mode->viTVMode & VI_NON_INTERLACE)
        VIDEO_WaitVSync();

    void *fifo = memalign(32, FIFO_SIZE);
    memset(fifo, 0, FIFO_SIZE);
    GX_Init(fifo, FIFO_SIZE);

    GXColor black = { 0, 0, 0, 255 };
    GX_SetCopyClear(black, GX_MAX_Z24);
    f32 yscale = GX_GetYScaleFactor(mode->efbHeight, mode->xfbHeight);
    u32 lines = GX_SetDispCopyYScale(yscale);
    GX_SetScissor(0, 0, mode->fbWidth, mode->efbHeight);
    GX_SetDispCopySrc(0, 0, mode->fbWidth, mode->efbHeight);
    GX_SetDispCopyDst(mode->fbWidth, lines);
    GX_SetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
    GX_SetFieldMode(mode->field_rendering,
                    mode->viHeight == 2 * mode->xfbHeight ? GX_ENABLE : GX_DISABLE);
    GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    GX_SetDispCopyGamma(GX_GM_1_0);
    GX_SetViewport(0, 0, mode->fbWidth, mode->efbHeight, 0, 1);

    Mtx44 projection;
    guOrtho(projection, -VIEW_H / 2, VIEW_H / 2, -view_w / 2, view_w / 2, 0, 100);
    GX_LoadProjectionMtx(projection, GX_ORTHOGRAPHIC);
    Mtx identity;
    guMtxIdentity(identity);
    GX_LoadPosMtxImm(identity, GX_PNMTX0);

    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GX_SetNumChans(1);
    GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL,
                   GX_DF_NONE, GX_AF_NONE);
    GX_SetCullMode(GX_CULL_NONE);
    GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GX_SetAlphaUpdate(GX_FALSE);
    GX_SetColorUpdate(GX_TRUE);

    uLongf size = sizeof(image_data);
    uncompress(image_data, &size, images_bin, images_bin_size);
    DCFlushRange(image_data, sizeof(image_data));
    for (int i = 0; i < IMG_COUNT; i++)
        GX_InitTexObj(&image_tex[i], image_data + image_defs[i].offset, image_defs[i].tex_w,
                      image_defs[i].tex_h, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    DCFlushRange((void *)fonts_bin, fonts_bin_size);
    for (int i = 0; i < 2; i++)
        GX_InitTexObj(&font_tex[i], (void *)(fonts_bin + font_defs[i].offset), font_defs[i].w,
                      font_defs[i].h, GX_TF_IA4, GX_CLAMP, GX_CLAMP, GX_FALSE);
    DCFlushRange((void *)starfield_bin, starfield_bin_size);
    GX_InitTexObj(&star_tex, (void *)starfield_bin, STAR_W, STAR_H, GX_TF_IA4,
                  GX_CLAMP, GX_CLAMP, GX_FALSE);
    GX_InvalidateTexAll();
}

float gfx_view_width(void)
{
    return view_w;
}

void gfx_begin_frame(void)
{
    GX_SetViewport(0, 0, mode->fbWidth, mode->efbHeight, 0, 1);
}

int gfx_fb_width(void)
{
    return mode->fbWidth;
}

void gfx_load_costume(int index)
{
    const costume_def *c = &costume_defs[index];
    int bytes = c->frame * c->frame * 4;
    uLongf size = sizeof(sprite_data);

    GX_DrawDone();      /* the old textures may still be in use */
    uncompress(sprite_data, &size, chars_bin + c->offset, c->packed);
    DCFlushRange(sprite_data, size);
    sprite_frames = (int)(size / bytes);
    if (sprite_frames > MAX_FRAMES)
        sprite_frames = MAX_FRAMES;
    sprite_px = c->frame;
    for (int i = 0; i < sprite_frames; i++)
        GX_InitTexObj(&sprite_tex[i], sprite_data + i * bytes, c->frame, c->frame,
                      GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GX_InvalidateTexAll();
}

void gfx_set_transform(float s, float x, float y)
{
    scale = s;
    shift_x = x;
    shift_y = y;
}

/* Limit drawing to a rectangle in stage coordinates; a zero width removes the limit. */
void gfx_clip(float x, float y, float w, float h)
{
    if (w <= 0) {
        GX_SetScissor(0, 0, mode->fbWidth, mode->efbHeight);
        return;
    }
    float kx = mode->fbWidth / view_w, ky = mode->efbHeight / VIEW_H;
    GX_SetScissor((x + view_w / 2) * kx, (y + VIEW_H / 2) * ky, w * kx, h * ky);
}

static void vertex(float x, float y, uint32_t rgb, uint8_t a)
{
    GX_Position2f32(x * scale + shift_x, y * scale + shift_y);
    GX_Color4u8(rgb >> 16, rgb >> 8, rgb, a);
}

/*
 * A filled quad with a one pixel soft edge, which smooths the tunnel the way
 * Flash's "high" quality setting does.
 */
void gfx_quad(const float *p, uint32_t rgb, float alpha)
{
    uint8_t a = (uint8_t)(alpha * 255);
    float area = 0;
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        area += p[i * 2] * p[j * 2 + 1] - p[j * 2] * p[i * 2 + 1];
    }
    float wind = area < 0 ? -1.0f : 1.0f;

    use_color_only();
    GX_Begin(GX_QUADS, GX_VTXFMT0, 20);
    for (int i = 0; i < 4; i++)
        vertex(p[i * 2], p[i * 2 + 1], rgb, a);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        float dx = p[j * 2] - p[i * 2], dy = p[j * 2 + 1] - p[i * 2 + 1];
        float len = sqrtf(dx * dx + dy * dy);
        float nx = 0, ny = 0;
        if (len > 0.001f) {
            nx = wind * dy / len * FRINGE;
            ny = -wind * dx / len * FRINGE;
        }
        vertex(p[i * 2], p[i * 2 + 1], rgb, a);
        vertex(p[j * 2], p[j * 2 + 1], rgb, a);
        vertex(p[j * 2] + nx, p[j * 2 + 1] + ny, rgb, 0);
        vertex(p[i * 2] + nx, p[i * 2 + 1] + ny, rgb, 0);
    }
    GX_End();
}

static void textured_rect(float x, float y, float w, float h, float s0, float s1,
                          float t0, float t1, uint32_t rgb, uint8_t a)
{
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    vertex(x, y, rgb, a);
    GX_TexCoord2f32(s0, t0);
    vertex(x + w, y, rgb, a);
    GX_TexCoord2f32(s1, t0);
    vertex(x + w, y + h, rgb, a);
    GX_TexCoord2f32(s1, t1);
    vertex(x, y + h, rgb, a);
    GX_TexCoord2f32(s0, t1);
    GX_End();
}

void gfx_sprite(int frame, float x, float y, bool mirrored)
{
    if (frame < 0 || frame >= sprite_frames)
        return;
    /* The sheets were rendered at 480 lines, so one texel is one screen line. */
    const float size = sprite_px * VIEW_H / 480.0f;
    use_texture(&sprite_tex[frame]);
    textured_rect(x - size / 2, y - size / 2, size, size,
                  mirrored ? 1 : 0, mirrored ? 0 : 1, 0, 1, 0xFFFFFF, 255);
}

void gfx_image_size(int id, float *w, float *h)
{
    *w = image_defs[id].w * VIEW_H / 480.0f;
    *h = image_defs[id].h * VIEW_H / 480.0f;
}

/* Draws an image centered on (x, y), at its own size times k. */
void gfx_image(int id, float x, float y, float k, uint32_t tint, float alpha)
{
    const image_def *d = &image_defs[id];
    float w, h;
    gfx_image_size(id, &w, &h);
    w *= k;
    h *= k;
    use_texture(&image_tex[id]);
    textured_rect(x - w / 2, y - h / 2, w, h, 0, (float)d->w / d->tex_w, 0,
                  (float)d->h / d->tex_h, tint, (uint8_t)(alpha * 255));
}

/* Draws art with its original registration point at (x, y). A negative k turns it half way round. */
void gfx_art(int id, float x, float y, float k, uint32_t tint, float alpha)
{
    const image_def *d = &image_defs[id];
    float unit = VIEW_H / 480.0f * k;
    use_texture(&image_tex[id]);
    textured_rect(x + d->ox * unit, y + d->oy * unit, d->w * unit, d->h * unit, 0,
                  (float)d->w / d->tex_w, 0, (float)d->h / d->tex_h, tint, (uint8_t)(alpha * 255));
}

void gfx_rect(float x, float y, float w, float h, uint32_t rgb, float alpha)
{
    uint8_t a = (uint8_t)(alpha * 255);
    use_color_only();
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    vertex(x, y, rgb, a);
    vertex(x + w, y, rgb, a);
    vertex(x + w, y + h, rgb, a);
    vertex(x, y + h, rgb, a);
    GX_End();
}

float gfx_text_width(int font, float size, const char *text)
{
    const font_def *f = &font_defs[font];
    float k = size / f->size, w = 0;
    for (; *text; text++) {
        int c = (unsigned char)*text - 32;
        if (c >= 0 && c < 95)
            w += f->glyph[c].advance16 / 16.0f * k;
    }
    return w;
}

/* (x, y) is the middle of the line; align is -1 left, 0 center, 1 right. */
void gfx_text(int font, float x, float y, float size, int align, uint32_t rgb, float alpha,
              const char *text)
{
    const font_def *f = &font_defs[font];
    float k = size / f->size;
    uint8_t a = (uint8_t)(alpha * 255);

    if (align >= 0)
        x -= gfx_text_width(font, size, text) * (align ? 1.0f : 0.5f);
    y -= f->line * k / 2;
    use_texture(&font_tex[font]);
    for (; *text; text++) {
        int c = (unsigned char)*text - 32;
        if (c < 0 || c >= 95)
            continue;
        const glyph_def *g = &f->glyph[c];
        if (c && x + g->w * k > -view_w / 2 && x < view_w / 2)
            textured_rect(x + g->left * k, y, g->w * k, f->line * k,
                          (float)g->x / f->w, (float)(g->x + g->w) / f->w,
                          (float)g->y / f->h, (float)(g->y + f->line) / f->h, rgb, a);
        x += g->advance16 / 16.0f * k;
    }
}

void gfx_starfield(void)
{
    /* The original image only covers 4:3, so it is scaled up for widescreen. */
    float k = view_w / VIEW_W_43;
    use_texture(&star_tex);
    textured_rect(-296 * k, -273 * k, STAR_W * k, STAR_H * k, 0, 1, 0, 1, 0xFFFFFF, 255);
}

void gfx_fade(float alpha)
{
    uint8_t a = (uint8_t)(alpha * 255);
    float x = view_w / 2, y = VIEW_H / 2;
    use_color_only();
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    vertex(-x, -y, 0, a);
    vertex(x, -y, 0, a);
    vertex(x, y, 0, a);
    vertex(-x, y, 0, a);
    GX_End();
}

void gfx_end_frame(void)
{
    GX_DrawDone();
    back_buffer ^= 1;
    GX_CopyDisp(xfb[back_buffer], GX_TRUE);
    GX_Flush();
    VIDEO_SetNextFramebuffer(xfb[back_buffer]);
    VIDEO_Flush();
    VIDEO_WaitVSync();
}
