#ifndef TATE_GAME_H
#define TATE_GAME_H

#include <stdbool.h>
#include <stdint.h>

enum {
    VIEW_WIDTH = 480,
    VIEW_HEIGHT = 270,
    LIQUID_Y = 247,
    LEVEL_COUNT = 3,
    STEPS_PER_SECOND = 120,
    PLAYER_WIDTH = 14,
    PLAYER_HEIGHT = 22,
    AIR_ACCELERATION = 1450,
    GATE_CYCLE = 264,
    GATE_WARNING_AT = 108,
    GATE_LIVE_AT = 150,
    RESTART_HOLD_STEPS = STEPS_PER_SECOND / 2
};

#define STEP_SECONDS (1.0f / STEPS_PER_SECOND)

typedef struct {
    float x, y, w, h;
} Rect;

typedef struct {
    Rect bounds;
    unsigned phase;
} Gate;

typedef struct {
    const char *name;
    int width;
    float spawn_x, spawn_floor;
    const Rect *platforms;
    unsigned platform_count;
    const Rect *cells;
    unsigned cell_count;
    const Gate *gates;
    unsigned gate_count;
    const Rect *beacons;
    unsigned beacon_count;
    Rect antenna;
} Level;

typedef struct {
    float x, y, vx, vy;
    float jump_buffer, coyote, boost_seconds;
    int facing;
    bool grounded, boost_available;
} Player;

typedef struct {
    bool left, right, jump_pressed, jump_held, boost_pressed, use_pressed, restart_held;
} Input;

typedef enum { TITLE, PLAYING, PAUSED, LEVEL_CLEARED, COMPLETE } Mode;
typedef enum { GATE_IDLE, GATE_WARNING, GATE_LIVE } GateState;
typedef enum { NOTICE_NONE, NOTICE_CELL, NOTICE_CHECKPOINT, NOTICE_FALL, NOTICE_ANTENNA } Notice;

typedef struct {
    Player player;
    Mode mode;
    unsigned cells;
    unsigned level_index;
    unsigned tick, level_tick;
    unsigned falls;
    unsigned checkpoint;
    Notice notice;
    float notice_seconds;
    float camera;
    /* Position before the last step, so drawing can interpolate between steps. */
    float previous_x, previous_y, previous_camera;
    unsigned restart_steps;
    bool restart_ready;
    unsigned best_ticks;
    bool new_record;
} Game;

extern const Level levels[LEVEL_COUNT];

const Level *game_level(const Game *game);
void game_start(Game *game);
void game_new_run(Game *game);
void game_restart(Game *game);
void game_advance(Game *game);
void game_step(Game *game, Input input);
unsigned game_cell_count(const Game *game);
bool game_near_antenna(const Game *game);
GateState gate_state(const Gate *gate, unsigned tick);

void draw_game(uint32_t frame[VIEW_WIDTH * VIEW_HEIGHT], const Game *game, float alpha);

#endif
