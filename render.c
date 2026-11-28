#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint32_t *pixels;
    int scroll;
} Canvas;

enum {
    BLACK = 0x070d1e,
    PANEL = 0x101b30,
    OUTLINE = 0x2d485e,
    STEEL = 0x264056,
    TEAL = 0x64efcf,
    AMBER = 0xffca75,
    RED = 0xff7e77,
    WHITE = 0xe1f5fa,
    MUTED = 0x95b1c6
};

static int minimum(int a, int b) { return a < b ? a : b; }
static int maximum(int a, int b) { return a > b ? a : b; }

static void pixel(Canvas c, int x, int y, uint32_t color)
{
    if ((unsigned)x < VIEW_WIDTH && (unsigned)y < VIEW_HEIGHT)
        c.pixels[y * VIEW_WIDTH + x] = color;
}

static void fill(Canvas c, int x, int y, int w, int h, uint32_t color)
{
    const int left = maximum(0, x);
    const int right = minimum(VIEW_WIDTH, x + w);
    const int bottom = minimum(VIEW_HEIGHT, y + h);
    for (int row = maximum(0, y); row < bottom; ++row)
        for (int col = left; col < right; ++col)
            c.pixels[row * VIEW_WIDTH + col] = color;
}

static void line(Canvas c, int x0, int y0, int x1, int y1, uint32_t color)
{
    const int dx = maximum(x1 - x0, x0 - x1);
    const int dy = -maximum(y1 - y0, y0 - y1);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;

    for (;;) {
        pixel(c, x0, y0, color);
        if (x0 == x1 && y0 == y1)
            return;
        const int doubled = 2 * error;
        if (doubled >= dy) {
            error += dy;
            x0 += sx;
        }
        if (doubled <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

static void disk(Canvas c, int x, int y, int radius, uint32_t color)
{
    for (int row = -radius; row <= radius; ++row) {
        const int edge = (int)sqrtf((float)(radius * radius - row * row));
        fill(c, x - edge, y + row, edge * 2 + 1, 1, color);
    }
}

static uint32_t blend(uint32_t low, uint32_t high, unsigned weight)
{
    uint32_t result = 0;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        const unsigned a = (low >> shift) & 255u;
        const unsigned b = (high >> shift) & 255u;
        result |= ((a * (255u - weight) + b * weight) / 255u) << shift;
    }
    return result;
}

static const char glyphs[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+/:.!<>";
static const unsigned char font[][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},
    {0,0,0,31,0,0,0}, {0,4,4,31,4,4,0}, {1,1,2,4,8,16,16},
    {0,4,4,0,4,4,0}, {0,0,0,0,0,4,4}, {4,4,4,4,4,0,4},
    {0,2,4,8,4,2,0}, {0,8,4,2,4,8,0}
};
_Static_assert(sizeof font / sizeof *font == sizeof glyphs - 1, "glyph coverage");

typedef struct {
    const unsigned char *shape, *mark;
    int mark_row;
} Glyph;

static const unsigned char *letter(unsigned char code)
{
    const char *glyph = code ? strchr(glyphs, code) : NULL;
    return glyph ? font[glyph - glyphs] : NULL;
}

/* Accented capitals keep the full letter. The two-row mark sits above it,
   after a blank row, or under it for the cedilla. */
static Glyph read_glyph(const char **text)
{
    static const unsigned char acute[] = {2, 4}, grave[] = {8, 4},
                               circumflex[] = {4, 10}, tilde[] = {13, 22},
                               cedilla[] = {4, 12};
    static const struct {
        unsigned char code;
        char base;
        const unsigned char *mark;
    } accented[] = {
        {0x80, 'A', grave}, {0x81, 'A', acute}, {0x82, 'A', circumflex},
        {0x83, 'A', tilde}, {0x87, 'C', cedilla}, {0x89, 'E', acute},
        {0x8a, 'E', circumflex}, {0x8d, 'I', acute}, {0x93, 'O', acute},
        {0x94, 'O', circumflex}, {0x95, 'O', tilde}, {0x9a, 'U', acute}
    };
    const unsigned char first = (unsigned char)*(*text)++;
    if (first < 0x80)
        return (Glyph){letter(first), NULL, 0};

    const unsigned char second = (unsigned char)**text;
    while (((unsigned char)**text & 0xc0) == 0x80)
        ++*text;
    for (size_t i = 0; first == 0xc3 && i < sizeof accented / sizeof *accented; ++i)
        if (accented[i].code == second)
            return (Glyph){letter((unsigned char)accented[i].base), accented[i].mark,
                           accented[i].mark == cedilla ? 7 : -3};
    return (Glyph){NULL, NULL, 0};
}

static void glyph_rows(Canvas c, int x, int y, unsigned scale, uint32_t color,
                       const unsigned char *rows, unsigned count)
{
    for (unsigned row = 0; row < count; ++row)
        for (unsigned col = 0; col < 5; ++col)
            if (rows[row] & (16u >> col))
                fill(c, x + (int)(col * scale), y + (int)(row * scale),
                     (int)scale, (int)scale, color);
}

static void label(Canvas c, int x, int y, unsigned scale, uint32_t color, const char *text)
{
    while (*text) {
        const Glyph glyph = read_glyph(&text);
        if (glyph.shape)
            glyph_rows(c, x, y, scale, color, glyph.shape, 7);
        if (glyph.mark)
            glyph_rows(c, x, y + glyph.mark_row * (int)scale, scale, color, glyph.mark, 2);
        x += (int)scale * 6;
    }
}

static int label_width(const char *text, unsigned scale)
{
    int count = 0;
    for (; *text; ++text)
        if (((unsigned char)*text & 0xc0) != 0x80)
            ++count;
    return (count * 6 - 1) * (int)scale;
}

static void centered(Canvas c, int y, unsigned scale, uint32_t color, const char *text)
{
    label(c, (VIEW_WIDTH - label_width(text, scale)) / 2, y, scale, color, text);
}

static void sky(Canvas c, unsigned tick)
{
    for (int y = 0; y < VIEW_HEIGHT; ++y) {
        const unsigned shade = (unsigned)(y * 255 / VIEW_HEIGHT);
        fill(c, 0, y, VIEW_WIDTH, 1, blend(0x070c1d, 0x203654, shade));
    }

    for (unsigned i = 0; i < 118; ++i) {
        const uint32_t seed = (i + 1) * UINT32_C(2246822519);
        const int x = (int)((seed ^ (seed >> 17)) % 512) - c.scroll / 8;
        const int y = 28 + (int)((seed >> 12) % 165);
        const unsigned weight = i % 13 == (tick / 35) % 13 ? 100 : 40;
        pixel(c, (x + 512) % 512, y, blend(0x142945, WHITE, weight));
    }

    const int planet_x = 363 - c.scroll / 10;
    const int planet_y = 103;
    for (int row = -57; row <= 57; ++row) {
        const int span = (int)sqrtf((float)(57 * 57 - row * row));
        const unsigned weight = (unsigned)((row + 57) * 2);
        const uint32_t tone = blend(0x17404f, 0x4fa795, weight);
        fill(c, planet_x - span, planet_y + row, span * 2 + 1, 1, tone);
        if (row % 7 <= 1 && row % 7 >= 0)
            fill(c, planet_x - span + 2, planet_y + row, maximum(span * 2 - 4, 0),
                 1, blend(tone, 0x0b2036, 75));
        pixel(c, planet_x - span, planet_y + row, 0x76d4bd);
    }
    for (int ring = 0; ring < 3; ++ring) {
        for (int t = 0; t < 300; ++t) {
            const float a = (float)t * (6.2831853f / 300);
            const int x = (int)(cosf(a) * (82 + ring * 5));
            const int y = (int)(sinf(a) * (17 + ring * 3));
            if (y > 0 || x * x + (y - x / 4) * (y - x / 4) > 57 * 57)
                pixel(c, planet_x + x, planet_y + y - x / 4,
                      blend(STEEL, 0x93e5ca, 80u + (unsigned)ring * 24u));
        }
    }

    const int mast = 212 - c.scroll / 2;
    line(c, mast, 136, mast + 140, 169, 0x1b3347);
    line(c, mast, 145, mast + 140, 170, 0x213d50);
    for (int truss = 0; truss < 124; truss += 15)
        line(c, mast + truss, 145 + truss / 6, mast + truss + 15, 140 + truss / 4,
             0x223b50);
    fill(c, mast, 130, 5, 105, 0x152941);
    fill(c, mast - 3, 129, 11, 3, 0x263f55);
    fill(c, mast + 2, 127, 3, 2, 0x816969);

    const int drift = c.scroll / 3;
    for (int k = 0; k < 13; ++k) {
        const int x = k * 89 - drift;
        const int top = 178 + (k * 31) % 38;
        fill(c, x, top, 61, 72, 0x16263c);
        fill(c, x + 7, top - 9, 31, 9, 0x16263c);
        fill(c, x + 33, top - 16, 2, 16, 0x284259);
        fill(c, x + 33, top - 17, 2, 1, 0x657086);
        for (int window = 12; window < 56; window += 13)
            fill(c, x + window, top + 11, 4, 2, 0x385467);
    }
}

static void interior(Canvas c, unsigned stage, unsigned tick)
{
    const bool workshop = stage == 0;
    const uint32_t ceiling = workshop ? 0x131322 : 0x101725;
    const uint32_t wall = workshop ? 0x372e36 : 0x25404e;
    const uint32_t ribs = workshop ? 0x59434b : 0x365e6d;
    const uint32_t lamp = workshop ? 0x94614b : 0x4b828a;

    for (int y = 0; y < VIEW_HEIGHT; ++y)
        fill(c, 0, y, VIEW_WIDTH, 1, blend(ceiling, wall, (unsigned)y * 255u / VIEW_HEIGHT));

    const int shift = c.scroll / 3 % 142;
    for (int x = -shift - 142; x < VIEW_WIDTH; x += 142) {
        fill(c, x, 42, 5, 176, ceiling);
        fill(c, x + 5, 42, 1, 176, ribs);
        fill(c, x + 28, 54, 82, 4, ribs);
        fill(c, x + 37, 58, 64, 2, lamp);
        if (workshop) {
            fill(c, x + 22, 118, 99, 64, ceiling);
            fill(c, x + 23, 119, 97, 1, ribs);
            for (int shelf = 141; shelf < 177; shelf += 17) {
                fill(c, x + 30, shelf, 82, 2, ribs);
                fill(c, x + 42, shelf - 6, 17, 6, wall);
                fill(c, x + 75, shelf - 4, 13, 4, wall);
            }
        } else {
            for (int tank = x + 22; tank < x + 102; tank += 53) {
                fill(c, tank + 8, 86, 26, 14, ribs);
                fill(c, tank, 99, 42, 103, ceiling);
                fill(c, tank + 2, 102, 38, 96, ribs);
                fill(c, tank + 6, 105, 30, 89, wall);
                const int surface = 130 + (int)((tick / 32u) % 5u);
                fill(c, tank + 9, surface, 24, 190 - surface, 0x2f515f);
                fill(c, tank + 9, surface, 24, 1, lamp);
                fill(c, tank + 7, 201, 3, 13, ribs);
                fill(c, tank + 32, 201, 3, 13, ribs);
            }
        }
    }
    fill(c, 0, 70, VIEW_WIDTH, 3, ceiling);
    fill(c, 0, 73, VIEW_WIDTH, 1, ribs);
    fill(c, 0, 218, VIEW_WIDTH, 2, ribs);
}

static uint32_t stage_color(unsigned stage)
{
    static const uint32_t colors[LEVEL_COUNT] = {AMBER, 0x8ad8ef, TEAL};
    return colors[stage];
}

static void deck(Canvas c, Rect bounds, uint32_t edge)
{
    const int x = (int)bounds.x - c.scroll;
    const int y = (int)bounds.y;
    const int w = (int)bounds.w;
    const int h = (int)bounds.h;
    if (x >= VIEW_WIDTH || x + w <= 0)
        return;

    fill(c, x, y + 2, w, h - 2, 0x142238);
    fill(c, x, y, w, 2, edge);
    fill(c, x, y + 2, w, 3, STEEL);
    for (int panel = 3; panel + 4 < w; panel += 12)
        fill(c, x + panel, y + 5, 4, 2, OUTLINE);
    if (h > 10) {
        fill(c, x, y + 11, w, 1, OUTLINE);
        for (int beam = 6; beam + 25 < w; beam += 37) {
            line(c, x + beam, y + 14, x + beam + 19, y + 29, OUTLINE);
            fill(c, x + beam + 21, y + 14, 2, 15, STEEL);
        }
    }
}

static void spark_cell(Canvas c, Rect bounds, unsigned tick)
{
    const int x = (int)bounds.x - c.scroll + 7;
    const int y = (int)bounds.y + 8 + (int)roundf(sinf((float)(tick % 180) * .035f) * 2);
    disk(c, x, y, 12, 0x354044);
    disk(c, x, y, 8, 0x8c603e);
    fill(c, x - 4, y - 7, 8, 14, AMBER);
    fill(c, x - 2, y - 5, 4, 10, 0xffe7ad);
    fill(c, x - 3, y - 9, 6, 2, AMBER);
    pixel(c, x - 10, y - 4, AMBER);
    pixel(c, x + 10, y + 5, AMBER);
}

static void energy_gap(Canvas c, unsigned tick)
{
    fill(c, 0, LIQUID_Y - 12, VIEW_WIDTH, 12, 0x202039);
    for (int y = LIQUID_Y; y < VIEW_HEIGHT; ++y)
        fill(c, 0, y, VIEW_WIDTH, 1, blend(0xa04361, 0x45243f,
             (unsigned)(y - LIQUID_Y) * 255u / (VIEW_HEIGHT - LIQUID_Y)));
    fill(c, 0, LIQUID_Y, VIEW_WIDTH, 1, 0xfb8b84);
    const int drift = (c.scroll + (int)((tick / 4) % 34)) % 34;
    for (int x = -drift; x < VIEW_WIDTH; x += 34) {
        fill(c, x, LIQUID_Y + 2, 12, 1, 0xf76b81);
        fill(c, x + 19, LIQUID_Y + 5, 5, 1, 0xcb4d79);
    }
}

static void draw_gate(Canvas c, const Gate *gate, unsigned tick)
{
    const Rect bounds = gate->bounds;
    const int x = (int)bounds.x - c.scroll;
    const int y = (int)bounds.y;
    const int w = (int)bounds.w;
    const int bottom = y + (int)bounds.h;
    const GateState state = gate_state(gate, tick);
    fill(c, x - 4, bottom - 4, w + 8, 4, STEEL);
    for (int stripe = -3; stripe < w + 4; stripe += 5)
        line(c, x + stripe, bottom - 1, x + stripe + 2, bottom - 3, 0x9d765b);
    /* The emitters stay visible while idle, so the hazard reads before it fires. */
    fill(c, x, y, 2, bottom - y - 4, 0x3d5a70);
    fill(c, x + w - 2, y, 2, bottom - y - 4, 0x3d5a70);
    fill(c, x - 1, y - 2, 4, 2, STEEL);
    fill(c, x + w - 3, y - 2, 4, 2, STEEL);
    if (state == GATE_LIVE) {
        fill(c, x, y, w, bottom - y - 4, 0x803d59);
        line(c, x, y, x, bottom - 5, 0xa84a69);
        line(c, x + w - 1, y, x + w - 1, bottom - 5, RED);
        const int bend = (int)(tick / 6u % 3u);
        line(c, x + 2, y + 1, x + w - 3 - bend, y + 8, WHITE);
        line(c, x + w - 3 - bend, y + 8, x + 3 + bend, y + 15, RED);
        line(c, x + 3 + bend, y + 15, x + w - 4, bottom - 5, WHITE);
    } else if (state == GATE_WARNING) {
        for (int bar = y; bar < bottom - 6; bar += 5) {
            fill(c, x, bar, 2, 3, AMBER);
            fill(c, x + w - 2, bar, 2, 3, AMBER);
        }
        label(c, x + (w - 5) / 2, y - 10, 1, AMBER, "!");
    } else {
        fill(c, x + (w - 4) / 2, bottom - 6, 4, 2, TEAL);
    }
}

static void draw_beacon(Canvas c, Rect bounds, bool active, unsigned tick)
{
    const int x = (int)bounds.x - c.scroll + (int)bounds.w / 2;
    const int y = (int)bounds.y + 6;
    fill(c, x - 2, y, 5, (int)bounds.h - 6, STEEL);
    fill(c, x - 7, y + (int)bounds.h - 10, 15, 4, OUTLINE);
    if (active) {
        disk(c, x, y, 8 + (int)(tick / 13u % 4u), 0x244851);
        fill(c, x, y - 22, 1, 15, 0x537f81);
    }
    disk(c, x, y, 7, OUTLINE);
    disk(c, x, y, 3, active ? TEAL : MUTED);
    label(c, x - 14, y - 33, 1, active ? TEAL : MUTED, "FAROL");
}

static void draw_antenna(Canvas c, const Game *g, const Level *level)
{
    const Rect antenna = level->antenna;
    const int x = (int)antenna.x - c.scroll;
    const int width = (int)antenna.w;
    const int bottom = (int)(antenna.y + antenna.h);
    const int panel_top = bottom - 29;
    const bool powered = game_cell_count(g) == level->cell_count;
    const uint32_t light = powered ? TEAL : MUTED;
    fill(c, x + 15, bottom - 74, 6, 74, STEEL);
    fill(c, x + 17, bottom - 72, 2, 67, OUTLINE);
    line(c, x + 18, bottom - 59, x + 41, bottom - 75, light);
    line(c, x + 30, bottom - 81, x + 49, bottom - 61, OUTLINE);
    line(c, x + 29, bottom - 81, x + 49, bottom - 62, light);
    disk(c, x + 42, bottom - 76, 5, OUTLINE);
    disk(c, x + 42, bottom - 76, 3, powered ? TEAL : AMBER);
    if (g->mode == LEVEL_CLEARED || g->mode == COMPLETE) {
        for (int r = 10; r < 32; r += 8) {
            const int source = bottom - 79;
            line(c, x + 45, source - r, x + 45 + r / 2, source - r / 2, TEAL);
            line(c, x + 45 + r / 2, source - r / 2, x + 45 + r, source, TEAL);
        }
    }
    label(c, x, bottom - 97, 1, light, "ANTENA");
    fill(c, x, panel_top, width, 29, 0x243950);
    fill(c, x, panel_top, width, 2, OUTLINE);
    fill(c, x + 5, panel_top + 5, width - 10, 14, BLACK);
    const int lamps = x + (width - (int)level->cell_count * 7 + 2) / 2;
    for (unsigned i = 0; i < level->cell_count; ++i)
        fill(c, lamps + (int)i * 7, panel_top + 9, 5, 5, g->cells & (1u << i) ? TEAL : OUTLINE);
}

static void station(Canvas c, const Game *g, const Level *level, uint32_t accent)
{
    energy_gap(c, g->level_tick);
    const uint32_t edge = blend(STEEL, accent, 168);
    for (unsigned i = 0; i < level->platform_count; ++i)
        deck(c, level->platforms[i], edge);
    for (unsigned i = 0; i < level->gate_count; ++i)
        draw_gate(c, &level->gates[i], g->level_tick);
    for (unsigned i = 0; i < level->beacon_count; ++i)
        draw_beacon(c, level->beacons[i], g->checkpoint == i + 1, g->level_tick);
    draw_antenna(c, g, level);

    for (unsigned i = 0; i < level->cell_count; ++i)
        if (!(g->cells & (1u << i)))
            spark_cell(c, level->cells[i], g->level_tick + i * 37);
}

static void astronaut(Canvas c, const Game *g, int world_x, int y)
{
    const Player p = g->player;
    const int x = world_x - c.scroll;
    const int step = p.grounded && fabsf(p.vx) > 35.0f ? (int)((g->tick / 8) % 3) - 1 : 0;
    if (p.boost_seconds > 0) {
        const int origin = x + (p.facing > 0 ? 0 : 14);
        for (int jet = 0; jet < 4; ++jet) {
            const int length = 11 + jet * 3 + (int)((g->tick + (unsigned)jet) % 6u);
            line(c, origin, y + 8 + jet * 2, origin - length * p.facing,
                 y + 6 + jet * 3, jet % 2 ? TEAL : 0x549bd2);
        }
    }
    if (g->notice_seconds > 0 && (g->notice == NOTICE_CELL || g->notice == NOTICE_FALL)) {
        const uint32_t sparkle = g->notice == NOTICE_CELL ? AMBER : TEAL;
        for (unsigned spark = 0; spark < 6; ++spark) {
            const float angle = (float)spark * 1.047198f + (float)(g->tick % 120u) * .05236f;
            const int x_offset = (int)(cosf(angle) * 16);
            const int y_offset = (int)(sinf(angle) * 14);
            fill(c, x + 6 + x_offset, y + 9 + y_offset, 2, 2, sparkle);
        }
    }
    fill(c, x + (p.facing > 0 ? 0 : 10), y + 7, 4, 9, STEEL);
    fill(c, x + 3, y + 7, 9, 10, 0x5ba6a5);
    fill(c, x + 2, y + 1, 11, 8, WHITE);
    fill(c, x + 4, y, 7, 2, TEAL);
    fill(c, x + (p.facing > 0 ? 6 : 2), y + 3, 7, 4, 0x254966);
    fill(c, x + (p.facing > 0 ? 10 : 3), y + 3, 2, 1, TEAL);
    fill(c, x + 5, y + 11, 4, 2, p.boost_available || p.boost_seconds > 0 ? TEAL : STEEL);
    fill(c, x + 3 + step, y + 16, 3, 6, MUTED);
    fill(c, x + 8 - step, y + 16, 4, 5, WHITE);
}

enum { ROUTE_LEFT = 215, ROUTE_RIGHT = 461, ROUTE_Y = 22 };

static int route_x(const Level *level, float world_x)
{
    return ROUTE_LEFT + (int)(world_x * (ROUTE_RIGHT - ROUTE_LEFT) / (float)level->width);
}

static void route(Canvas c, const Game *g, const Level *level, uint32_t accent)
{
    char stage[64];
    snprintf(stage, sizeof stage, "%u/%u %s", g->level_index + 1, (unsigned)LEVEL_COUNT,
             level->name);
    label(c, ROUTE_LEFT, 7, 1, accent, stage);
    line(c, ROUTE_LEFT, ROUTE_Y, ROUTE_RIGHT, ROUTE_Y, STEEL);
    const int player_x = route_x(level, g->player.x + PLAYER_WIDTH * .5f);
    line(c, ROUTE_LEFT, ROUTE_Y, player_x, ROUTE_Y, 0x557584);
    for (unsigned i = 0; i < level->cell_count; ++i) {
        const Rect cell = level->cells[i];
        const int x = route_x(level, cell.x + cell.w * .5f);
        const uint32_t color = g->cells & (1u << i) ? TEAL : AMBER;
        line(c, x - 2, ROUTE_Y, x, ROUTE_Y - 2, color);
        line(c, x, ROUTE_Y - 2, x + 2, ROUTE_Y, color);
        line(c, x + 2, ROUTE_Y, x, ROUTE_Y + 2, color);
        line(c, x, ROUTE_Y + 2, x - 2, ROUTE_Y, color);
        if (g->cells & (1u << i))
            pixel(c, x, ROUTE_Y, color);
    }
    for (unsigned i = 0; i < level->beacon_count; ++i) {
        const Rect beacon = level->beacons[i];
        const int x = route_x(level, beacon.x + beacon.w * .5f);
        fill(c, x - 1, ROUTE_Y - 3, 3, 7, g->checkpoint == i + 1 ? TEAL : MUTED);
    }
    const int goal = route_x(level, level->antenna.x + level->antenna.w * .5f);
    line(c, goal - 3, ROUTE_Y + 2, goal, ROUTE_Y - 2, WHITE);
    line(c, goal, ROUTE_Y - 2, goal + 3, ROUTE_Y + 2, WHITE);
    fill(c, player_x - 2, ROUTE_Y + 4, 5, 2, WHITE);
    pixel(c, player_x, ROUTE_Y + 3, WHITE);
}

enum { JUMP_HINT_END = 130, BOOST_HINT_START = 680, BOOST_HINT_END = 1320 };

static void format_time(char *text, size_t size, const char *prefix, unsigned ticks)
{
    const unsigned tenths = ticks * 10u / STEPS_PER_SECOND;
    snprintf(text, size, "%s%02u:%02u.%u", prefix, tenths / 600u, tenths / 10u % 60u,
             tenths % 10u);
}

static const char *play_hint(const Game *g, const Level *level, uint32_t *color)
{
    if (g->restart_steps > 0) {
        *color = AMBER;
        return "SEGURE R PARA REINICIAR";
    }
    if (g->notice_seconds > 0) {
        switch (g->notice) {
        case NOTICE_CELL:
            *color = AMBER;
            return "CÉLULA RECUPERADA";
        case NOTICE_CHECKPOINT:
            *color = TEAL;
            return "FAROL ATIVO";
        case NOTICE_FALL:
            *color = RED;
            return g->checkpoint ? "RETORNO AO FAROL" : "RETORNO À ENTRADA";
        case NOTICE_ANTENNA:
            *color = AMBER;
            return "A ANTENA PRECISA DE TODAS AS CÉLULAS";
        case NOTICE_NONE:
            break;
        }
    }
    const bool powered = game_cell_count(g) == level->cell_count;
    if (game_near_antenna(g)) {
        *color = powered ? TEAL : AMBER;
        return powered ? "E / ATIVAR ANTENA" : "FALTAM CÉLULAS PARA ATIVAR";
    }
    if (g->level_index == 0 && g->player.x < level->spawn_x + JUMP_HINT_END && !(g->cells & 1u))
        return "SEGURE ESPAÇO PARA SALTAR MAIS ALTO";
    if (g->level_index == LEVEL_COUNT - 1 && g->player.x > BOOST_HINT_START &&
        g->player.x < BOOST_HINT_END)
        return "PULE E USE SHIFT OU X NO AR";
    if (g->level_index == 1) {
        for (unsigned i = 0; i < level->gate_count; ++i) {
            if (fabsf(g->player.x - level->gates[i].bounds.x) < 90.0f)
                return "AMARELO AVISA. PULE OU ESPERE.";
        }
    }
    return powered ? "SIGA ATÉ A ANTENA" : "RECUPERE AS CÉLULAS";
}

static void interface(Canvas c, const Game *g, const Level *level, uint32_t accent)
{
    if (g->mode == TITLE)
        return;
    fill(c, 0, 0, VIEW_WIDTH, 33, BLACK);
    fill(c, 0, 32, VIEW_WIDTH, 1, OUTLINE);
    label(c, 12, 9, 2, accent, "TATE");

    char count[24];
    snprintf(count, sizeof count, "CÉLULAS %u/%u", game_cell_count(g), level->cell_count);
    label(c, 71, 7, 1, WHITE, count);
    const bool boosting = g->player.boost_seconds > 0;
    const bool charged = g->player.boost_available;
    if (g->level_index == LEVEL_COUNT - 1 || boosting || !charged) {
        const uint32_t boost_color = boosting ? AMBER : charged ? TEAL : MUTED;
        fill(c, 71, 21, 4, 5, boosting || charged ? boost_color : STEEL);
        label(c, 81, 20, 1, boost_color,
              boosting ? "IMPULSO ATIVO" : charged ? "IMPULSO PRONTO" : "IMPULSO VAZIO");
    }

    route(c, g, level, accent);
    fill(c, 0, 254, VIEW_WIDTH, 16, BLACK);
    fill(c, 0, 254, VIEW_WIDTH, 1, OUTLINE);
    if (g->mode != PLAYING)
        return;
    uint32_t color = WHITE;
    const char *message = play_hint(g, level, &color);
    label(c, 12, 258, 1, color, message);
    if (g->restart_steps > 0) {
        const int bar = 12 + label_width(message, 1) + 8;
        fill(c, bar, 259, 52, 5, OUTLINE);
        fill(c, bar + 1, 260, (int)(50 * g->restart_steps / RESTART_HOLD_STEPS), 3, AMBER);
    }
    const char *keys = "SEGURE R / REINICIAR   P / PAUSA";
    label(c, VIEW_WIDTH - 12 - label_width(keys, 1), 258, 1, MUTED, keys);
}

static void title_scene(Canvas c, const Game *g)
{
    const int left = 22;
    fill(c, 13, 31, 266, 173, 0x090f22);
    fill(c, 13, 31, 266, 1, OUTLINE);
    fill(c, 13, 32, 2, 169, TEAL);
    fill(c, 17, 201, 262, 3, OUTLINE);
    label(c, left + 2, 49, 6, 0x29546c, "TATE");
    label(c, left, 47, 6, WHITE, "TATE");
    label(c, left, 101, 2, TEAL, "ESTAÇÃO À DERIVA");
    label(c, left, 130, 1, MUTED, "ATRAVESSE TRÊS SETORES.");
    label(c, left, 143, 1, MUTED, "RECUPERE AS CÉLULAS E O SINAL.");
    fill(c, left, 168, 106, 23, OUTLINE);
    fill(c, left + 1, 169, 104, 21, PANEL);
    label(c, left + 9, 176, 1, AMBER, "ENTER / INICIAR");
    if (g->best_ticks) {
        char record[24];
        format_time(record, sizeof record, "RECORDE ", g->best_ticks);
        label(c, left + 118, 176, 1, MUTED, record);
    }
    fill(c, 0, 254, VIEW_WIDTH, 16, BLACK);
    fill(c, 0, 254, VIEW_WIDTH, 1, OUTLINE);
    centered(c, 258, 1, MUTED, "SETAS OU A/D / MOVER   ESPAÇO / PULAR");
}

static void overlay(Canvas c, const Game *g, const Level *level, uint32_t accent)
{
    if (g->mode == PLAYING)
        return;
    if (g->mode == TITLE) {
        title_scene(c, g);
        return;
    }

    const int x = 80, y = 68, w = 320, h = 133;
    fill(c, x, y, w, h, OUTLINE);
    fill(c, x + 1, y + 1, w - 2, h - 2, PANEL);
    fill(c, x, y, w, 2, accent);
    if (g->mode == PAUSED) {
        centered(c, 91, 3, WHITE, "PAUSA");
        centered(c, 143, 1, AMBER, "ENTER OU P / CONTINUAR");
        centered(c, 171, 1, MUTED, "R / REINICIAR   ESC / SAIR");
    } else if (g->mode == LEVEL_CLEARED) {
        centered(c, 91, 2, accent, "SETOR REATIVADO");
        centered(c, 130, 1, WHITE, level->name);
        centered(c, 171, 1, AMBER, "ENTER / PRÓXIMO SETOR");
    } else {
        centered(c, 86, 2, TEAL, "SINAL RESTABELECIDO");
        centered(c, 115, 1, WHITE, "A ESTAÇÃO VOLTOU A TRANSMITIR.");
        char buffer[24], stats[64];
        format_time(buffer, sizeof buffer, "TEMPO ", g->tick);
        snprintf(stats, sizeof stats, "%s   RETORNOS %u", buffer, g->falls);
        centered(c, 137, 1, MUTED, stats);
        if (g->new_record) {
            centered(c, 152, 1, AMBER, "NOVO RECORDE!");
        } else {
            format_time(buffer, sizeof buffer, "RECORDE ", g->best_ticks);
            centered(c, 152, 1, MUTED, buffer);
        }
        centered(c, 176, 1, AMBER, "ENTER / JOGAR DE NOVO");
    }
}

void draw_game(uint32_t frame[VIEW_WIDTH * VIEW_HEIGHT], const Game *g, float alpha)
{
    /* Draw between the last two steps so motion stays even at any frame rate.
       The scroll comes from the astronaut's pixel, so the astronaut keeps a
       steady place on screen while the camera follows. */
    const float x = g->previous_x + (g->player.x - g->previous_x) * alpha;
    const float y = g->previous_y + (g->player.y - g->previous_y) * alpha;
    const float camera = g->previous_camera + (g->camera - g->previous_camera) * alpha;
    const int player_x = (int)lroundf(x);
    Canvas c = {frame, player_x - (int)lroundf(x - camera)};
    const Level *level = game_level(g);
    const bool exterior = g->mode == TITLE || g->level_index == LEVEL_COUNT - 1;
    const uint32_t accent = exterior ? TEAL : stage_color(g->level_index);
    if (exterior)
        sky(c, g->level_tick);
    else
        interior(c, g->level_index, g->level_tick);
    station(c, g, level, accent);
    astronaut(c, g, player_x, (int)lroundf(y));
    interface(c, g, level, accent);
    overlay(c, g, level, accent);
}
