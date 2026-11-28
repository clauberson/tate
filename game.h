#ifndef TATE_GAME_H
#define TATE_GAME_H

#include <stdbool.h>
#include <stdint.h>

enum {
    VIEW_WIDTH = 480,
    VIEW_HEIGHT = 270,
    WORLD_WIDTH = 1264,
    LIQUID_Y = 247,
    BEACON_COUNT = 2,
    CELL_COUNT = 3,
    STEPS_PER_SECOND = 120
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
    float x, y, vx, vy;
    float jump_buffer, coyote, boost_seconds;
    int facing;
    bool grounded, boost_available;
} Player;

typedef struct {
    bool left, right, jump_pressed, jump_held, boost_pressed, use_pressed;
} Input;

typedef enum { TITLE, PLAYING, PAUSED, COMPLETE } Mode;
typedef enum { GATE_IDLE, GATE_WARNING, GATE_LIVE } GateState;
typedef enum { NOTICE_NONE, NOTICE_CELL, NOTICE_CHECKPOINT, NOTICE_FALL, NOTICE_ANTENNA } Notice;

typedef struct {
    Player player;
    Mode mode;
    unsigned cells;
    unsigned tick;
    unsigned falls;
    unsigned checkpoint;
    Notice notice;
    float notice_seconds;
    float camera;
} Game;

extern const Rect platforms[];
extern const unsigned platform_count;
extern const Rect cells[CELL_COUNT];
extern const Gate gates[];
extern const unsigned gate_count;
extern const Rect antenna;
extern const Rect beacons[BEACON_COUNT];

void game_start(Game *game);
void game_step(Game *game, Input input);
unsigned game_cell_count(const Game *game);
bool game_near_antenna(const Game *game);
GateState gate_state(const Gate *gate, unsigned tick);

void draw_game(uint32_t frame[VIEW_WIDTH * VIEW_HEIGHT], const Game *game);

#endif
