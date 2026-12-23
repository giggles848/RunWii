#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The original stage is 550x400. Coordinates here are relative to its center. */
#define VIEW_H 412.5f
#define VIEW_W_43 550.0f
#define VIEW_W_169 733.333f

#define MAX_SEGMENTS 202
#define TITLE_MAX 120
#define LEVEL_STRING_MAX (2 + MAX_SEGMENTS * 4 + TITLE_MAX + 16)
#define SKATER 7

typedef struct {
    const char *layout;
    const char *title;
    uint32_t color;
} level_def;

extern const level_def levels[];
extern const int level_count;

typedef struct {
    bool left, right, jump;
} game_input;

/* Loading a level also puts the runner at the start of the run-up. */
void game_load_adventure(int number);
void game_load_infinite(double difficulty);
bool game_load_string(const char *text);
void game_to_string(char *out, size_t size);
void game_rebuild(void);
void game_start(void);

void game_set_costume(int index, const uint8_t count[6]);
void game_step(float dt, const game_input *in);
void game_draw(float dt, float view_w);
void game_draw_preview(float view_w);
bool game_level_done(void);
bool game_past_start(void);
int game_deaths(void);

/* Level editor. */
int game_length(void);
void game_set_length(int length);
int game_tile(int column, int row);
bool game_tile_locked(int column, int row);
void game_set_tile(int column, int row, int solid_tile);
void game_fill(int solid_tile);
void game_randomize(void);
uint32_t game_color(void);
void game_set_color(uint32_t rgb);
const char *game_title(void);
void game_set_title(const char *text);

/* Provided by the platform layer. */
void gfx_quad(const float *xy, uint32_t rgb, float alpha);
void gfx_sprite(int frame, float x, float y, bool mirrored);

#endif
