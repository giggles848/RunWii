/*
 * Game rules, translated from the ActionScript in "Run" by player_03.
 * The constants are the original ones; positions are in Flash stage pixels.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

#define CUBE 85.0
#define HALF (CUBE * 3)
#define MAX_QUADS 24

/* The Skater runs faster and steers differently, so these depend on the costume. */
static double run_speed = 410, side_speed_max = 240, side_accel = 600;
#define RUN_SPEED run_speed
#define SIDE_SPEED side_speed_max
#define SIDE_ACCEL side_accel
#define JUMP_SPEED -445.0
#define GRAVITY 890.0

#define SPIN_TIME 0.4
#define COYOTE_TIME 0.1
#define JUMP_HOLD_TIME 0.5

#define CAMERA_UP 50.0
#define CAMERA_BACK 280.0

#define PI 3.14159265358979323846

typedef struct {
    double x, y, z;
} vec3;

typedef struct {
    float x[4], y[4];   /* corners across the tunnel; z runs one cube deep */
    int side;
    uint32_t color;
} face;

typedef struct {
    int count;
    double z;
    face faces[MAX_QUADS];
} segment;

static uint8_t grid[MAX_SEGMENTS][6][6];
static segment segments[MAX_SEGMENTS];
static int seg_count;
static uint32_t level_color;
static char level_title[TITLE_MAX + 1];

static vec3 pos = { CUBE * 0.5, CUBE * 1.5, -CUBE * 0.5 }, vel, camera;
static double coyote, jump_timer, stand;
static bool jump_was_down;
static int turn, turn_from, turn_to, turn_raw, pending_turn;
static double spin = SPIN_TIME, rotation, pivot_x, pivot_y, land_x, land_y;
static int deaths;

static int costume;
static int anim_frames[6] = { 18, 15, 18, 15, 0, 0 };
static double anim_time = 1, last_anim_time = 1, push_wait;
static bool airborne;
static int shown_anim, shown_frame = 1;
static bool shown_mirrored;

void game_set_costume(int index, const uint8_t count[6])
{
    costume = index;
    for (int i = 0; i < 6; i++)
        anim_frames[i] = count[i];
    run_speed = index == SKATER ? 630 : 410;
    side_speed_max = index == SKATER ? 330 : 240;
    side_accel = index == SKATER ? 500 : 600;
    anim_time = last_anim_time = 1;
    shown_anim = 0;
    shown_frame = 1;
    shown_mirrored = false;
    airborne = false;
}

static uint32_t scale_color(uint32_t c, double k)
{
    if (k <= 0)
        return 0;
    double r = (double)(c & 0xFF0000) * k;
    double g = (double)(c & 0x00FF00) * k;
    double b = (double)(c & 0x0000FF) * k;
    uint32_t ri = (uint32_t)fmin(r, 0xFF0000) & 0xFF0000;
    uint32_t gi = (uint32_t)fmin(g, 0x00FF00) & 0x00FF00;
    uint32_t bi = (uint32_t)fmin(b, 0x0000FF);
    return ri | gi | bi;
}

/* Very dark level colors are brightened so the walls stay visible. */
static uint32_t visible_color(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    double sum = r * r + g * g + b * b;
    if (sum >= 17424)
        return c;
    if (!r && !g && !b)
        return 0x4C4C4C;
    double k = 132 / fmax(1, sqrt(sum));
    return ((uint32_t)(k * r) << 16 & 0xFF0000) | ((uint32_t)(k * g) << 8 & 0x00FF00) |
           ((uint32_t)(k * b) & 0xFF);
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

static void ring(uint8_t cell[6][6])
{
    memset(cell, 0, 36);
    for (int i = 1; i <= 4; i++)
        cell[0][i] = cell[5][i] = cell[i][0] = cell[i][5] = 1;
}

/* The four tiles under the start are always solid. */
static void keep_start_floor(void)
{
    for (int k = 1; k <= 4; k++)
        grid[k][5][3] = 1;
}

static void parse_layout(const char *s, int len)
{
    int n = len / 4;
    if (n < 20)
        n = 20;
    n += 2;
    if (n > MAX_SEGMENTS)
        n = MAX_SEGMENTS;
    seg_count = n;

    int i = 1, p = 0;
    for (; i < n - 1 && p < len - 3; i++) {
        int bits;
        memset(grid[i], 0, 36);
        bits = hex_digit(s[p++]);
        for (int k = 4; k >= 1; k--, bits >>= 1)
            grid[i][k][5] = bits & 1;
        bits = hex_digit(s[p++]);
        for (int k = 1; k <= 4; k++, bits >>= 1)
            grid[i][5][k] = bits & 1;
        bits = hex_digit(s[p++]);
        for (int k = 1; k <= 4; k++, bits >>= 1)
            grid[i][k][0] = bits & 1;
        bits = hex_digit(s[p++]);
        for (int k = 4; k >= 1; k--, bits >>= 1)
            grid[i][0][k] = bits & 1;
    }
    for (; i < n; i++)
        ring(grid[i]);
    ring(grid[0]);
    keep_start_floor();
}

static void add_face(segment *s, double x1, double y1, double x2, double y2, int side, uint32_t color)
{
    static const double shade[5] = { 1.0, 0.97, 1.06, 1.03, 0.94 };
    if (s->count >= MAX_QUADS)
        return;
    face *f = &s->faces[s->count++];
    f->x[0] = f->x[3] = (float)x1;
    f->y[0] = f->y[3] = (float)y1;
    f->x[1] = f->x[2] = (float)x2;
    f->y[1] = f->y[2] = (float)y2;
    f->side = side;
    f->color = scale_color(color, shade[side]);
}

/* Merge each run of exposed cube faces into one long quad. */
static void build_segment(int index, uint32_t color)
{
    segment *s = &segments[index];
    s->count = 0;
    s->z = index * CUBE;

    for (int vertical = 0; vertical < 2; vertical++) {
        for (int line = 1; line <= 6; line += 4) {
            int type = 0, k;
            double start = 0;
            for (k = 1; k < 5; k++) {
                int a = vertical ? grid[index][k][line - 1] : grid[index][line - 1][k];
                int b = 0;
                if (line < 6)
                    b = vertical ? grid[index][k][line] : grid[index][line][k];
                int now = (!a == !b) ? 0 : a ? 1 : 2;
                if (now == type)
                    continue;
                double at = -HALF + k * CUBE, fixed = -HALF + line * CUBE;
                if (type) {
                    if (vertical)
                        add_face(s, fixed, start, fixed, at, type == 1 ? 4 : 2, color);
                    else
                        add_face(s, start, fixed, at, fixed, type == 1 ? 1 : 3, color);
                }
                start = at;
                type = now;
            }
            if (type) {
                double at = -HALF + k * CUBE, fixed = -HALF + line * CUBE;
                if (vertical)
                    add_face(s, fixed, start, fixed, at, type == 1 ? 4 : 2, color);
                else
                    add_face(s, start, fixed, at, fixed, type == 1 ? 1 : 3, color);
            }
        }
    }
}

void game_rebuild(void)
{
    for (int i = 0; i < seg_count; i++)
        build_segment(i, level_color);
}

void game_start(void)
{
    turn = turn_from = turn_to = turn_raw = pending_turn = 0;
    rotation = 0;
    spin = SPIN_TIME;
    coyote = 0;
    jump_timer = -1;
    jump_was_down = true;
    stand = 0;
    deaths = 0;

    /* Each level starts with a run-up. */
    pos.x = fmax(-CUBE * 2 + 16, fmin(CUBE * 2 - 16, pos.x));
    pos.y = fmin(CUBE * 2 - 15, pos.y);
    pos.z = -4.756 * RUN_SPEED + (pos.z - (int)pos.z);
}

static void set_title(const char *text, int len)
{
    if (len > TITLE_MAX)
        len = TITLE_MAX;
    memcpy(level_title, text, len);
    level_title[len] = 0;
}

void game_load_adventure(int number)
{
    const level_def *def = &levels[number - 1];
    parse_layout(def->layout, (int)strlen(def->layout));
    set_title(def->title, (int)strlen(def->title));
    level_color = visible_color(def->color);
    game_rebuild();
    game_start();
}

/* Level strings look like "0x<tiles>|<hint text>|0xRRGGBB", as in the original editor. */
bool game_load_string(const char *s)
{
    if (s[0] != '0' || (s[1] != 'x' && s[1] != 'X'))
        return false;
    s += 2;
    int len = 0;
    while (hex_digit(s[len]) >= 0)
        len++;
    const char *title = s + len;
    if (*title != '|')
        return false;
    title++;
    const char *end = strrchr(title, '|');
    if (!end || end[1] != '0' || (end[2] != 'x' && end[2] != 'X'))
        return false;
    uint32_t color = 0;
    for (int i = 3; i < 9 && hex_digit(end[i]) >= 0; i++)
        color = color * 16 + hex_digit(end[i]);

    parse_layout(s, len);
    set_title(title, (int)(end - title));
    level_color = visible_color(color);
    game_rebuild();
    game_start();
    return true;
}

void game_to_string(char *out, size_t size)
{
    static const char digits[] = "0123456789ABCDEF";
    size_t n = 0;
    n += snprintf(out, size, "0x");
    for (int z = 1; z < seg_count - 1 && n + 5 < size; z++) {
        int v = 0;
        for (int k = 1; k <= 4; k++)
            v = v << 1 | grid[z][k][5];
        out[n++] = digits[v];
        v = 0;
        for (int k = 4; k >= 1; k--)
            v = v << 1 | grid[z][5][k];
        out[n++] = digits[v];
        v = 0;
        for (int k = 4; k >= 1; k--)
            v = v << 1 | grid[z][k][0];
        out[n++] = digits[v];
        v = 0;
        for (int k = 1; k <= 4; k++)
            v = v << 1 | grid[z][0][k];
        out[n++] = digits[v];
    }
    snprintf(out + n, size - n, "|%s|0x%06X", level_title, (unsigned)level_color);
}

static double rnd(void)
{
    return rand() / (RAND_MAX + 1.0);
}

static double as_round(double v)
{
    return floor(v + 0.5);
}

static uint32_t hsl(int h, double s, double l)
{
    h %= 360;
    s = fmax(0, fmin(1, s));
    l = fmax(0, fmin(1, l));
    double c = l <= 0.5 ? 2 * l * s : 2 * (1 - l) * s;
    double m = l - 0.5 * c, k = h / 60.0;
    double x = c * (1 - fabs(fmod(k, 2) - 1));
    double r = m, g = m, b = m;
    if (k < 1)      { r += c; g += x; }
    else if (k < 2) { r += x; g += c; }
    else if (k < 3) { g += c; b += x; }
    else if (k < 4) { g += x; b += c; }
    else if (k < 5) { r += x; b += c; }
    else            { r += c; b += x; }
    int ri = r <= 0 ? 0 : r >= 1 ? 255 : (int)(r * 255);
    int gi = g <= 0 ? 0 : g >= 1 ? 255 : (int)(g * 255);
    int bi = b <= 0 ? 0 : b >= 1 ? 255 : (int)(b * 255);
    return (uint32_t)(ri << 16 | gi << 8 | bi);
}

static int lane_distance(int column, double lane)
{
    int d = (int)fabs(column - lane);
    return d > 8 ? 16 - d : d;
}

static double drift(double v)
{
    return fmax(-0.4, fmin(0.4, rnd() - 0.5 + v));
}

static double wrap16(double v)
{
    return v >= 16 ? v - 16 : v < 0 ? v + 16 : v;
}

/* Random tunnel with two winding paths of safer tiles. */
static void generate(double difficulty)
{
    double hard = pow(difficulty / 100, 1.3) * 90 + 10;
    double lane_a = 5, drift_a = 0;
    double lane_b = 11 + as_round(4 * (rnd() - 0.5)), drift_b = 0;
    double noise = 60 / pow(hard, 1.18);

    int n = 2 + (int)as_round(30 + difficulty * 0.5);
    if (n > MAX_SEGMENTS)
        n = MAX_SEGMENTS;
    seg_count = n;
    ring(grid[0]);
    ring(grid[n - 1]);

    for (int z = 1; z < n - 1; z++) {
        memset(grid[z], 0, 36);
        for (int c = 0; c < 16; c++) {
            double v = noise * rnd() +
                       as_round(rnd() / (lane_distance(c, lane_a) * 0.2 + 1.3) + 0.15 - hard * 0.0005) +
                       as_round(rnd() / (lane_distance(c, lane_b) * 0.3 + 1.5) + 0.12 - hard * 0.0005);
            int bit = v > 0.5;
            if (c < 4)
                grid[z][c + 1][5] = bit;
            else if (c < 8)
                grid[z][5][8 - c] = bit;
            else if (c < 12)
                grid[z][12 - c][0] = bit;
            else
                grid[z][0][c - 11] = bit;
        }
        if (z > 9 - hard * 0.0667) {
            drift_a = drift(drift_a);
            lane_a = wrap16(lane_a + (rnd() < hard / 150 ? drift_a : 0));
            drift_b = drift(drift_b);
            lane_b = wrap16(lane_b + (rnd() < hard / 150 ? drift_b : 0));
        }
    }
    keep_start_floor();
}

void game_load_infinite(double difficulty)
{
    static const struct { int hue; double sat_drop, light, range; } tint[6] = {
        { 200, 0.1, 0.35, 0.35 }, { 160, 0.1, 0.35, 0.35 }, { 120, 0.1, 0.3, 0.4 },
        { 70, 0.1, 0.3, 0.4 },    { 30, 0.1, 0.25, 0.4 },   { 2, 0.05, 0.25, 0.3 },
    };
    generate(difficulty);
    int band = (int)(difficulty / 20);
    if (band > 5 || band < 0)
        band = 5;
    int hue = (int)as_round(tint[band].hue + rnd() * 10);
    double sat = 1 - rnd() * tint[band].sat_drop;
    double light = tint[band].light + rnd() * tint[band].range;
    if (difficulty >= 99) {
        hue = (int)as_round(rnd() * 5);
        sat = 1;
        light = 0.45 + rnd() * 0.1;
    }
    level_color = visible_color(hsl(hue, sat, light));
    level_title[0] = 0;
    game_rebuild();
    game_start();
}

int game_length(void)
{
    return seg_count - 2;
}

void game_set_length(int length)
{
    if (length < 20)
        length = 20;
    if (length > MAX_SEGMENTS - 2)
        length = MAX_SEGMENTS - 2;
    for (int z = seg_count - 1; z < length + 1; z++)
        memset(grid[z], 0, 36);
    seg_count = length + 2;
    ring(grid[seg_count - 1]);
}

/* Columns 0-3 are the right wall, 4-7 the floor, 8-11 the left wall, 12-15 the ceiling. */
static uint8_t *flat_cell(int column, int row)
{
    if (column < 0 || column > 15 || row < 0 || row >= seg_count - 2)
        return NULL;
    int z = row + 1;
    if (column < 4)
        return &grid[z][column + 1][5];
    if (column < 8)
        return &grid[z][5][8 - column];
    if (column < 12)
        return &grid[z][12 - column][0];
    return &grid[z][0][column - 11];
}

int game_tile(int column, int row)
{
    uint8_t *c = flat_cell(column, row);
    return c ? *c : 0;
}

bool game_tile_locked(int column, int row)
{
    return column == 5 && row < 4;
}

void game_set_tile(int column, int row, int solid_tile)
{
    uint8_t *c = flat_cell(column, row);
    if (c && !game_tile_locked(column, row))
        *c = solid_tile != 0;
}

void game_fill(int solid_tile)
{
    for (int row = 0; row < seg_count - 2; row++)
        for (int column = 0; column < 16; column++)
            game_set_tile(column, row, solid_tile);
}

void game_randomize(void)
{
    for (int row = 0; row < seg_count - 2; row++)
        for (int column = 0; column < 16; column++)
            if (!game_tile(column, row) && rnd() > 0.9)
                game_set_tile(column, row, 1);
}

uint32_t game_color(void)
{
    return level_color;
}

void game_set_color(uint32_t rgb)
{
    level_color = visible_color(rgb & 0xFFFFFF);
}

const char *game_title(void)
{
    return level_title;
}

void game_set_title(const char *text)
{
    set_title(text, (int)strlen(text));
}

static void respawn(void)
{
    turn = 0;
    rotation = 0;
    spin = SPIN_TIME;
    pending_turn = 0;
    pos = (vec3){ CUBE * 0.5, CUBE * 1.5, -CUBE * 0.5 };
    vel = (vec3){ 0, 0, 0 };
    deaths++;
}

static vec3 to_cell(vec3 p)
{
    return (vec3){ floor((p.x + HALF) / CUBE), floor((p.y + HALF) / CUBE), floor(p.z / CUBE) };
}

static vec3 from_cell(vec3 c)
{
    return (vec3){ c.x * CUBE - HALF, c.y * CUBE - HALF, c.z * CUBE };
}

static int solid(int x, int y, int z)
{
    if (z < 0)
        z = 0;
    if (z > seg_count - 1)
        z = seg_count - 1;

    int t = (spin > 0 && spin < SPIN_TIME) ? turn_to : turn;
    int row, col;
    switch (t) {
    case 0:  row = y;     col = x;     break;
    case 1:  row = 5 - x; col = y;     break;
    case 2:  row = 5 - y; col = 5 - x; break;
    default: row = x;     col = 5 - y; break;
    }
    if (row < 0 || row > 5 || col < 0 || col > 5)
        return 0;
    return grid[z][row][col];
}

static int solid_at(vec3 c)
{
    return solid((int)c.x, (int)c.y, (int)c.z);
}

/* Push the player 15 units out of a cube edge or corner. */
static bool push_out(vec3 corner, int axes, const vec3 *before, double dt)
{
    enum { X = 1, Y = 2, Z = 4 };
    double dx = (axes & X) ? corner.x - pos.x : 0;
    double dy = (axes & Y) ? corner.y - pos.y : 0;
    double dz = (axes & Z) ? corner.z - pos.z : 0;
    double d = dx * dx + dy * dy + dz * dz;
    if (d >= 225)
        return false;
    d = sqrt(d);
    if (d <= 0)
        return false;
    if (axes & X) {
        pos.x -= 15 / d * dx - dx;
        vel.x = (pos.x - before->x) / dt;
    }
    if (axes & Y) {
        pos.y -= 15 / d * dy - dy;
        vel.y = (pos.y - before->y) / dt;
    }
    if (axes & Z) {
        pos.z -= 15 / d * dz - dz;
        vel.z = (pos.z - before->z) / dt;
    }
    return true;
}

static void start_turn(int dir)
{
    while (dir < -1)
        dir += 4;
    while (dir > 2)
        dir -= 4;
    if (!dir)
        return;
    turn_raw = turn_to = turn + dir;
    turn_to = ((turn_to % 4) + 4) % 4;
    vel.x = stand != 0 ? (dir == -1 ? -30 : 30) : 0;
    vel.y = 0;
    vel.z /= 3;
    switch (dir) {
    case -1: land_x = pos.y;  land_y = -pos.x;    break;
    case 1:  land_x = -pos.y; land_y = pos.x;     break;
    default: land_x = -pos.x; land_y = -pos.y + 1; break;
    }
    switch (turn) {
    case 0:  pivot_x = pos.x;  pivot_y = pos.y;  break;
    case 1:  pivot_x = pos.y;  pivot_y = -pos.x; break;
    case 2:  pivot_x = -pos.x; pivot_y = -pos.y; break;
    default: pivot_x = -pos.y; pivot_y = pos.x;  break;
    }
    turn_from = turn;
    spin = 0;
}

static void finish_turn(void)
{
    pos.x = fmin(CUBE * 2 - 16.1, fmax(-CUBE * 2 + 16.1, land_x));
    pos.y = land_y;
    turn = turn_to;
    rotation = turn * 90;
    vec3 p = pos;
    p.y += 15;
    p = to_cell(p);
    if (solid_at(p) > 0)
        pos.y = -HALF + p.y * CUBE - 15;
    coyote = COYOTE_TIME / 2;
}

static double ease_spin(double t, double from, double delta, double length)
{
    delta /= 2;
    t /= length / 2;
    if (t < 1)
        return from + delta * t * t * t;
    t -= 2;
    return from + delta * t * t * t + delta * 2;
}

static double approach(double target, double value, double dt, double half_life)
{
    return target - (target - value) * pow(0.5, dt / half_life);
}

void game_step(float step, const game_input *in)
{
    double dt = step;
    if (dt <= 0)
        return;
    if (pending_turn) {
        start_turn(pending_turn);
        pending_turn = 0;
    }
    if (spin < SPIN_TIME) {
        spin += dt;
        if (spin >= SPIN_TIME) {
            finish_turn();
            return;
        }
        if (!in->jump && spin > SPIN_TIME * 0.5)
            jump_was_down = false;
        rotation = ease_spin(spin, turn * 90, (turn_raw - turn) * 90, SPIN_TIME);
        camera.x = pivot_x - sin(rotation * PI / 180) * CAMERA_UP;
        camera.y = pivot_y - cos(rotation * PI / 180) * CAMERA_UP;
        return;
    }

    const vec3 before = pos;
    stand = 0;
    bool grounded_long = coyote > COYOTE_TIME;
    double old = vel.x;

    if (in->right && !in->left)
        vel.x = approach(SIDE_SPEED, vel.x, dt, grounded_long ? 0.24 : 0.28);
    if (in->left && !in->right)
        vel.x = approach(-SIDE_SPEED, vel.x, dt, grounded_long ? 0.24 : 0.28);
    if ((!(in->left && vel.x < 0) && !(in->right && vel.x > 0)) || (in->left && in->right)) {
        vel.x *= pow(0.5, dt / (grounded_long ? 0.23 : 0.27));
        if (pos.x + 15 > CUBE * 2)
            vel.x = approach(-SIDE_SPEED * 0.3, vel.x, dt, grounded_long ? 0.24 : 0.28);
        else if (pos.x - 15 < -CUBE * 2)
            vel.x = approach(SIDE_SPEED * 0.3, vel.x, dt, grounded_long ? 0.24 : 0.28);
        if ((vel.x < 0 && vel.x > -0.07 * SIDE_SPEED) || (vel.x > 0 && vel.x < 0.07 * SIDE_SPEED))
            vel.x = 0;
    }
    double boost = ((old > vel.x) == (vel.x > 0)) ? 2 : 1;
    if (fabs(old - vel.x) > SIDE_ACCEL * dt * boost)
        vel.x = old - SIDE_ACCEL * (old > vel.x ? 1 : -1) * dt * boost;
    pos.x += (old + vel.x) / 2 * dt;

    vec3 c;
    if (vel.x >= 0) {
        c = pos;
        c.x += 15;
        c = to_cell(c);
        if ((c.x == 5 && solid_at(c) > 0) || (pos.x > CUBE * 2 && pos.y < CUBE * 2))
            pending_turn = 1;
    }
    if (vel.x <= 0) {
        c = pos;
        c.x -= 15;
        c = to_cell(c);
        if ((c.x == 0 && solid_at(c) > 0) || (pos.x < -CUBE * 2 && pos.y < CUBE * 2))
            pending_turn = -1;
    }

    old = vel.y;
    vel.y += GRAVITY * dt;
    if (!pending_turn)
        pos.y += (vel.y + old) / 2 * dt;
    if (vel.y > 0) {
        c = pos;
        c.y += 15;
        c = to_cell(c);
        if (before.y <= CUBE * 2 && solid_at(c) > 0) {
            pos.y = -HALF + c.y * CUBE - 15;
            vel.y = 0;
            jump_timer = -1;
            vec3 ahead = pos;
            ahead.y += 15;
            ahead.z += CUBE * 0.2;
            stand = solid_at(to_cell(ahead)) == 0 ? 0.97 : 1;
        }
    } else if (pos.y - 15 < -2 * CUBE) {
        pos.y = -2 * CUBE + 15;
        vel.y = 0;
        pending_turn = 2;
    }
    if (pos.y > HALF * 1.5)
        respawn();

    old = vel.z;
    vel.z = approach(RUN_SPEED, vel.z, dt, coyote > COYOTE_TIME ? 0.22 : 0.26);
    if (!pending_turn)
        pos.z += (vel.z + old) / 2 * dt;
    if (pos.z > (seg_count + 40) * CUBE)
        pos.z -= 20 * CUBE;

    double side_speed = vel.x;

    /* Edge below, in front and behind. */
    c = to_cell(pos);
    c.y += 1;
    c.z += 1;
    if (solid_at(c) > 0 && push_out(from_cell(c), 2 | 4, &before, dt))
        stand = 0.95;
    c = to_cell(pos);
    c.y += 1;
    c.z -= 1;
    if (solid_at(c) > 0) {
        c.z += 1;
        if (push_out(from_cell(c), 2 | 4, &before, dt))
            stand = 0.95;
    }

    /* Floor edges to the right and left. */
    c = to_cell(pos);
    c.x += 1;
    c.y += 1;
    if (solid_at(c) > 0 && solid((int)c.x - 1, (int)c.y, (int)c.z) == 0 &&
        push_out(from_cell(c), 1 | 2, &before, dt))
        stand = 0.95;
    c = to_cell(pos);
    c.x -= 1;
    c.y += 1;
    if (solid_at(c) > 0 && solid((int)c.x + 1, (int)c.y, (int)c.z) == 0) {
        c.x += 1;
        if (push_out(from_cell(c), 1 | 2, &before, dt))
            stand = 0.95;
    }

    /* Ceiling edges against the side walls. */
    c = to_cell(pos);
    c.x += 1;
    c.y -= 1;
    if (c.x == 5 && solid_at(c) > 0) {
        c.y += 1;
        push_out(from_cell(c), 1 | 2, &before, dt);
    }
    c = to_cell(pos);
    c.x -= 1;
    c.y -= 1;
    if (c.x == 0 && solid_at(c) > 0) {
        c.x += 1;
        c.y += 1;
        push_out(from_cell(c), 1 | 2, &before, dt);
    }

    /* Wall edges ahead. */
    c = to_cell(pos);
    c.x += 1;
    c.z += 1;
    if (c.x == 5 && solid_at(c) > 0 && push_out(from_cell(c), 1 | 4, &before, dt)) {
        if (in->right && !in->left)
            pending_turn = 1;
    }
    c = to_cell(pos);
    c.x -= 1;
    c.z += 1;
    if (c.x == 0 && solid_at(c) > 0) {
        c.x += 1;
        if (push_out(from_cell(c), 1 | 4, &before, dt) && in->left && !in->right)
            pending_turn = -1;
    }

    /* Corners ahead. */
    c = to_cell(pos);
    c.x -= 1;
    c.y += 1;
    c.z += 1;
    if (solid_at(c) > 0) {
        c.x += 1;
        push_out(from_cell(c), 7, &before, dt);
    }
    c = to_cell(pos);
    c.x += 1;
    c.y += 1;
    c.z += 1;
    if (solid_at(c) > 0)
        push_out(from_cell(c), 7, &before, dt);
    c = to_cell(pos);
    c.x -= 1;
    c.y -= 1;
    c.z += 1;
    if (c.x == 0 && solid_at(c) > 0) {
        c.x += 1;
        c.y += 1;
        push_out(from_cell(c), 7, &before, dt);
    }
    c = to_cell(pos);
    c.x += 1;
    c.y -= 1;
    c.z += 1;
    if (c.x == 5 && solid_at(c) > 0) {
        c.y += 1;
        push_out(from_cell(c), 7, &before, dt);
    }

    vel.x = side_speed * 0.7 + vel.x * 0.3;

    if (stand < 0.2)
        coyote = 0;
    else
        coyote += dt;

    if (in->jump) {
        if (coyote > 0 && (coyote > COYOTE_TIME || !jump_was_down)) {
            vel.y += JUMP_SPEED * stand;
            coyote = 0;
            jump_timer = 0;
        }
        jump_was_down = true;
    } else {
        /* Releasing early cuts the jump short. */
        if (jump_timer >= 0.05 && jump_timer < JUMP_HOLD_TIME) {
            vel.y += GRAVITY * dt * 0.4;
            if (jump_timer < JUMP_HOLD_TIME * 0.2)
                vel.y += GRAVITY * dt * 0.4;
        }
        jump_was_down = false;
    }
    if (jump_timer >= 0)
        jump_timer += dt;
}

static double fade_at(const segment *s, double cam_z)
{
    double d = s->z + CUBE / 2 - cam_z;
    return 1 - (d + 2 * fmax(0, d - 1200)) * 0.0004;
}

static void project(double x, double y, double z, const vec3 *cam, float *out)
{
    double d = z - cam->z;
    if (d < 0)
        d = 0;
    double k = 650 / (d + 20) - 0.35;
    out[0] = (float)((x - cam->x) * k);
    out[1] = (float)((y - cam->y) * k);
}

static float view_half;

static void draw_face(const segment *s, const face *f, const vec3 *cam, double fade)
{
    uint32_t color = scale_color(f->color, fade);
    if (!color)
        return;
    float p[8];
    project(f->x[0], f->y[0], s->z, cam, &p[0]);
    project(f->x[1], f->y[1], s->z, cam, &p[2]);
    project(f->x[2], f->y[2], s->z + CUBE, cam, &p[4]);
    project(f->x[3], f->y[3], s->z + CUBE, cam, &p[6]);

    float a = (float)(rotation * PI / 180);
    float cs = cosf(a), sn = sinf(a);
    float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
    for (int i = 0; i < 4; i++) {
        float x = p[i * 2], y = p[i * 2 + 1];
        p[i * 2] = x * cs - y * sn;
        p[i * 2 + 1] = x * sn + y * cs;
        min_x = fminf(min_x, p[i * 2]);
        max_x = fmaxf(max_x, p[i * 2]);
        min_y = fminf(min_y, p[i * 2 + 1]);
        max_y = fmaxf(max_y, p[i * 2 + 1]);
    }
    if (max_x < -view_half || min_x > view_half || max_y < -VIEW_H / 2 || min_y > VIEW_H / 2)
        return;
    gfx_quad(p, color, fade >= 0.1 ? 1.0f : (float)(fade / 0.1));
}

static void draw_faces(const segment *s, const vec3 *cam)
{
    double fade = fade_at(s, cam->z);
    for (int i = s->count - 1; i >= 0; i--)
        draw_face(s, &s->faces[i], cam, fade);
}

/* extend: 1 continues the far end into the distance, -1 continues the near end. */
static void draw_segment(const segment *s, int extend)
{
    double end = s->z + CUBE;
    if (camera.z >= end && extend <= 0)
        return;

    vec3 cam = camera;
    if (extend > 0 && s->count && (camera.z >= end || fade_at(s, camera.z) > 0)) {
        while (fade_at(s, cam.z) > 0)
            cam.z -= CUBE;
        for (cam.z += CUBE; cam.z < camera.z; cam.z += CUBE)
            draw_faces(s, &cam);
    }
    if (extend < 0 && s->count && camera.z < end) {
        while (end > cam.z)
            cam.z += CUBE;
        for (cam.z -= CUBE; cam.z > camera.z; cam.z -= CUBE)
            draw_faces(s, &cam);
    }
    draw_faces(s, &camera);
}

/* The Skater pushes off, glides briefly and pushes again. */
static void push_pause(double speed)
{
    push_wait = speed < 400 ? 0.02 : speed < 625 ? 0.02 + 0.013 : 0.15;
}

static void advance_ground(double dt, int total)
{
    if (costume != SKATER) {
        anim_time += 0.06 * vel.z * dt;
    } else {
        if (push_wait > 0) {
            push_wait -= dt;
            return;
        }
        if (vel.z > 20) {
            anim_time += 0.06 * vel.z * dt;
        } else if (fabs(vel.x) > 40) {
            anim_time += 0.1 * fabs(vel.x) * dt;
            while (anim_time > total / 2.0) {
                anim_time -= total / 2.0;
                push_pause(vel.z);
            }
            while (anim_time < 1)
                anim_time += total;
        } else {
            anim_time = 1;
        }
        if (anim_time > total + 1) {
            anim_time -= total;
            push_pause(vel.z);
        }
        if ((int)anim_time >= total / 2 && last_anim_time <= total / 2)
            push_pause(vel.z);
    }
    if (anim_time > total + 1)
        anim_time -= total;
}

static void animate(double dt)
{
    enum { RUN, JUMP, SIDE, SIDE_JUMP, SIDE_RIGHT, SIDE_JUMP_RIGHT };
    int lean = vel.x < -70 ? -1 : vel.x > 70 ? 1 : 0;
    bool in_air = stand == 0;
    int anim;
    bool mirrored = false;

    if (in_air || airborne) {
        airborne = true;
        anim = lean ? SIDE_JUMP : JUMP;
        if (lean > 0) {
            if (anim_frames[SIDE_JUMP_RIGHT])
                anim = SIDE_JUMP_RIGHT;
            else
                mirrored = true;
        }
    } else {
        anim = lean ? SIDE : RUN;
        if (lean > 0) {
            if (anim_frames[SIDE_RIGHT])
                anim = SIDE_RIGHT;
            else
                mirrored = true;
        }
    }

    if (airborne) {
        if (vel.y > 250) {
            anim_time = 10;
        } else if (vel.y > -100) {
            anim_time += 30 * dt;
            if (in_air && anim_time > 10)
                anim_time = 10;
        } else {
            anim_time = 2;
        }
        if (!in_air && (shown_frame < 10 || anim_time > 14))
            airborne = false;
    } else {
        advance_ground(dt, anim_frames[anim]);
    }

    int f = (int)anim_time;
    if (anim == SIDE && mirrored)
        f = (f + 8) % 18 + 1;
    if (f < 1)
        f = 1;
    if (f > anim_frames[anim])
        f = anim_frames[anim];
    shown_anim = anim;
    shown_frame = f;
    shown_mirrored = mirrored;
    last_anim_time = anim_time;
}

static void draw_player(float dt)
{
    if (spin >= SPIN_TIME && dt > 0)
        animate(dt);

    int index = shown_frame - 1;
    for (int i = 0; i < shown_anim; i++)
        index += anim_frames[i];

    float p[2];
    vec3 cam = { pos.x, pos.y - CAMERA_UP, pos.z - CAMERA_BACK };
    project(pos.x, pos.y, pos.z, &cam, p);
    gfx_sprite(index, 0, p[1], shown_mirrored);
}

static void draw_tunnel(float dt, double player_z, bool with_player)
{
    int near = (int)(fmax(0, player_z / CUBE) - 1);
    draw_segment(&segments[seg_count - 1], 1);
    int i = seg_count - 2;
    for (; i > near && i > 0; i--)
        draw_segment(&segments[i], 0);
    if (i == near && near > 0)
        draw_segment(&segments[near], 0);

    int front = near - ((int)(CAMERA_BACK / CUBE) + 1);
    /* During the run-up the first segment stays behind the character. */
    if (front < 0)
        draw_segment(&segments[0], -1);
    if (with_player)
        draw_player(dt);
    for (; i >= front && i > 0; i--)
        draw_segment(&segments[i], 0);
    if (front >= 0)
        draw_segment(&segments[0], -1);
}

void game_draw(float dt, float view_w)
{
    view_half = view_w / 2;

    if (spin >= SPIN_TIME) {
        double y = pos.y - CAMERA_UP, x = pos.x;
        switch (turn) {
        case 0:  camera.x = x;  camera.y = y;  break;
        case 1:  camera.x = y;  camera.y = -x; break;
        case 2:  camera.x = -x; camera.y = -y; break;
        default: camera.x = -y; camera.y = x;  break;
        }
        camera.z = pos.z - CAMERA_BACK;
    }
    draw_tunnel(dt, pos.z, true);
}

/* A still view down the tunnel, for level select. */
void game_draw_preview(float view_w)
{
    const vec3 saved_camera = camera;
    const double saved_rotation = rotation;
    view_half = view_w / 2;
    camera = (vec3){ 0, 0, 80 };
    rotation = 0;
    draw_tunnel(0, 0, false);
    camera = saved_camera;
    rotation = saved_rotation;
}

bool game_level_done(void)
{
    return pos.z > seg_count * CUBE && pos.y + 15 <= CUBE * 2;
}

int game_deaths(void)
{
    return deaths;
}

bool game_past_start(void)
{
    return pos.z > 0;
}
