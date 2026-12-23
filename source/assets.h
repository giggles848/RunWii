/* Generated tables for the packed artwork. */
#ifndef ASSETS_H
#define ASSETS_H

#include <stdint.h>

#define COSTUME_COUNT 8

enum {
    IMG_TITLE_RUN,
    IMG_MENU_LABELS,
    IMG_TITLE_SELECT,
    IMG_TITLE_CREDITS,
    IMG_RADIO0,
    IMG_RADIO1,
    IMG_RADIO2,
    IMG_RADIO3,
    IMG_RADIO4,
    IMG_RADIO5,
    IMG_RADIO6,
    IMG_RADIO7,
    IMG_RADIO8,
    IMG_RADIO9,
    IMG_RADIO10,
    IMG_CHECK,
    IMG_EDIT_LABEL,
    IMG_SPEED_LABELS,
    IMG_SPEED_INTENSE,
    IMG_SPEED_TITLE,
    IMG_BACK,
    IMG_BACK_OVER,
    IMG_MONITOR,
    IMG_ARROW,
    IMG_ARROW_OVER,
    IMG_PLATE,
    IMG_PLATE_OVER,
    IMG_COMPLETE,
    IMG_OPTIONS,
    IMG_OPTIONS_OVER,
    IMG_MAIN_MENU,
    IMG_MAIN_MENU_OVER,
    IMG_SET_CONTROLS,
    IMG_SET_CONTROLS_OVER,
    IMG_PAUSE_BACK,
    IMG_PAUSE_BACK_OVER,
    IMG_DIFFICULTY,
    IMG_SELECT_LEVEL,
    IMG_SELECT_LEVEL_OVER,
    IMG_MUTE_MUSIC,
    IMG_MUTE_MUSIC_OVER,
    IMG_MUTE_SOUND,
    IMG_MUTE_SOUND_OVER,
    IMG_UNMUTE_MUSIC,
    IMG_UNMUTE_MUSIC_OVER,
    IMG_UNMUTE_SOUND,
    IMG_UNMUTE_SOUND_OVER,
    IMG_NUMBER,
    IMG_START0,
    IMG_START1,
    IMG_START2,
    IMG_START3,
    IMG_THUMB0,
    IMG_THUMB1,
    IMG_THUMB2,
    IMG_THUMB3,
    IMG_THUMB4,
    IMG_THUMB5,
    IMG_THUMB6,
    IMG_THUMB7,
    IMG_COUNT
};

typedef struct { uint32_t offset; uint16_t tex_w, tex_h, w, h; int16_t ox, oy; } image_def;
typedef struct { uint32_t offset, packed, size; uint16_t frame; uint8_t count[6]; } costume_def;
typedef struct { uint16_t x, y, w; int16_t left; uint16_t advance16; } glyph_def;
typedef struct { uint32_t offset; uint16_t w, h, line, size; glyph_def glyph[95]; } font_def;

extern const image_def image_defs[IMG_COUNT];
extern const costume_def costume_defs[COSTUME_COUNT];
extern const font_def font_defs[2];

#define IMAGES_SIZE 3638272
#define SPRITE_BUFFER 3801600

#endif
