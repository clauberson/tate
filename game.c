#include "game.h"

#include <math.h>

enum {
    PLAYER_WIDTH = 14,
    PLAYER_HEIGHT = 22,
    JUMP_IMPULSE = 396,
    GRAVITY = 1050,
    RUN_SPEED = 178,
    BOOST_SPEED = 510
};

const Rect platforms[] = {
    {0, 228, 213, 48}, {274, 228, 284, 48}, {626, 228, 251, 48},
    {1062, 228, 202, 48},
    {139, 185, 68, 10}, {230, 161, 45, 10}, {293, 183, 72, 10},
    {401, 192, 53, 10}, {474, 153, 64, 10}, {573, 188, 57, 10},
    {693, 181, 49, 10}, {767, 144, 59, 10}, {847, 181, 30, 10}
};
const unsigned platform_count = sizeof platforms / sizeof *platforms;

const Rect cells[CELL_COUNT] = {
    {245, 137, 14, 18}, {502, 129, 14, 18}, {791, 120, 14, 18}
};

const Gate gates[] = {
    {{653, 201, 14, 27}, 60},
    {{1146, 201, 14, 27}, 168}
};
const unsigned gate_count = sizeof gates / sizeof *gates;

const Rect beacons[BEACON_COUNT] = {
    {378, 199, 17, 29}, {1087, 199, 17, 29}
};
const Rect antenna = {1198, 182, 36, 46};

static Rect body(const Player *p)
{
    return (Rect){p->x, p->y, PLAYER_WIDTH, PLAYER_HEIGHT};
}

static bool overlap(Rect a, Rect b)
{
    return a.x < b.x + b.w && a.x + a.w > b.x &&
           a.y < b.y + b.h && a.y + a.h > b.y;
}

static void respawn(Game *g)
{
    const float x = g->checkpoint ? beacons[g->checkpoint - 1].x : 38.0f;
    g->player = (Player){.x = x, .y = 228 - PLAYER_HEIGHT, .facing = 1,
                         .grounded = true, .boost_available = true};
    g->camera = fminf(fmaxf(x - VIEW_WIDTH * .42f, 0), WORLD_WIDTH - VIEW_WIDTH);
}

void game_start(Game *g)
{
    *g = (Game){.mode = PLAYING};
    respawn(g);
}

static void notify(Game *g, Notice notice, float seconds)
{
    g->notice = notice;
    g->notice_seconds = seconds;
}

static void fall(Game *g)
{
    ++g->falls;
    respawn(g);
    notify(g, NOTICE_FALL, 1.2f);
}

static void move(Player *p)
{
    const float dx = p->vx * STEP_SECONDS;
    p->x += dx;
    for (unsigned i = 0; i < platform_count; ++i) {
        const Rect solid = platforms[i];
        if (!overlap(body(p), solid))
            continue;
        p->x = dx > 0 ? solid.x - PLAYER_WIDTH : solid.x + solid.w;
        p->vx = 0;
        p->boost_seconds = 0;
    }
    p->x = fminf(fmaxf(p->x, 0), WORLD_WIDTH - PLAYER_WIDTH);

    const float dy = p->vy * STEP_SECONDS;
    p->y += dy;
    p->grounded = false;
    for (unsigned i = 0; i < platform_count; ++i) {
        const Rect solid = platforms[i];
        if (!overlap(body(p), solid))
            continue;
        p->grounded = dy > 0;
        p->y = p->grounded ? solid.y - PLAYER_HEIGHT : solid.y + solid.h;
        p->vy = 0;
    }
}

unsigned game_cell_count(const Game *g)
{
    unsigned count = 0;
    for (unsigned i = 0; i < CELL_COUNT; ++i)
        count += (g->cells >> i) & 1u;
    return count;
}

GateState gate_state(const Gate *gate, unsigned tick)
{
    const unsigned position = (tick % 264u + gate->phase) % 264u;
    if (position >= 150u)
        return GATE_LIVE;
    return position >= 108u ? GATE_WARNING : GATE_IDLE;
}

bool game_near_antenna(const Game *g)
{
    Rect reach = antenna;
    reach.x -= 15;
    reach.w += 30;
    return overlap(body(&g->player), reach);
}

void game_step(Game *g, Input input)
{
    if (g->mode != PLAYING)
        return;

    Player *p = &g->player;
    ++g->tick;
    g->notice_seconds = fmaxf(0, g->notice_seconds - STEP_SECONDS);
    if (g->notice_seconds == 0)
        g->notice = NOTICE_NONE;

    const int direction = (int)input.right - (int)input.left;
    if (direction != 0 && p->boost_seconds == 0)
        p->facing = direction;

    p->coyote = p->grounded ? .08f : fmaxf(0, p->coyote - STEP_SECONDS);
    p->jump_buffer = input.jump_pressed ? .11f : fmaxf(0, p->jump_buffer - STEP_SECONDS);
    if (p->jump_buffer > 0 && p->coyote > 0 && p->boost_seconds == 0) {
        p->vy = -JUMP_IMPULSE;
        p->coyote = 0;
        p->jump_buffer = 0;
    }

    if (input.boost_pressed && p->boost_available && !p->grounded) {
        p->boost_available = false;
        p->boost_seconds = .20f;
        p->coyote = 0;
    }
    if (p->boost_seconds > 0) {
        p->vx = p->facing * BOOST_SPEED;
        p->vy = 0;
    } else {
        const float delta = direction * RUN_SPEED - p->vx;
        const float acceleration = (p->grounded ? 1900.0f : 1450.0f) * STEP_SECONDS;
        p->vx += fminf(fmaxf(delta, -acceleration), acceleration);
        if (!input.jump_held && p->vy < -235)
            p->vy = -235;
        p->vy = fminf(p->vy + GRAVITY * STEP_SECONDS, 510);
    }
    move(p);
    if (p->boost_seconds > 0) {
        p->boost_seconds = fmaxf(0, p->boost_seconds - STEP_SECONDS);
        if (p->boost_seconds == 0)
            p->vx = p->facing * RUN_SPEED;
    }
    if (p->grounded)
        p->boost_available = true;

    if (p->y + PLAYER_HEIGHT >= LIQUID_Y) {
        fall(g);
        return;
    }
    for (unsigned i = 0; i < gate_count; ++i) {
        if (gate_state(&gates[i], g->tick) == GATE_LIVE &&
            overlap(body(p), gates[i].bounds)) {
            fall(g);
            return;
        }
    }

    for (unsigned i = g->checkpoint; i < BEACON_COUNT; ++i) {
        const Rect beacon = beacons[i];
        if (p->x < beacon.x + beacon.w && p->x + PLAYER_WIDTH > beacon.x) {
            g->checkpoint = i + 1;
            notify(g, NOTICE_CHECKPOINT, 1.5f);
        }
    }
    for (unsigned i = 0; i < CELL_COUNT; ++i) {
        const unsigned bit = 1u << i;
        if (!(g->cells & bit) && overlap(body(p), cells[i])) {
            g->cells |= bit;
            notify(g, NOTICE_CELL, 1.15f);
        }
    }

    if (input.use_pressed && game_near_antenna(g)) {
        if (game_cell_count(g) == CELL_COUNT)
            g->mode = COMPLETE;
        else
            notify(g, NOTICE_ANTENNA, 2.4f);
    }

    const float look_ahead = p->vx * .22f;
    const float target = fminf(fmaxf(p->x + look_ahead - VIEW_WIDTH * .42f, 0),
                               WORLD_WIDTH - VIEW_WIDTH);
    g->camera += (target - g->camera) * (.085f);
}
