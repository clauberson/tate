#include "game.h"

#define COUNT(array) (sizeof(array) / sizeof *(array))

static const Rect workshop_platforms[] = {
    {0, 228, 248, 48}, {307, 228, 333, 48},
    {117, 192, 60, 10}, {200, 169, 50, 10}, {267, 188, 40, 10},
    {341, 194, 49, 10}, {415, 158, 58, 10}
};
static const Rect workshop_cells[] = {
    {216, 145, 14, 18}, {433, 134, 14, 18}
};
static const Rect workshop_beacons[] = {
    {326, 199, 17, 29}
};

static const Rect reservoir_platforms[] = {
    {0, 228, 350, 48}, {434, 228, 207, 48}, {704, 228, 160, 48},
    {111, 178, 68, 10}, {213, 153, 64, 10},
    {479, 197, 76, 10}, {560, 165, 49, 10}
};
static const Rect reservoir_cells[] = {
    {232, 129, 14, 18}, {503, 173, 14, 18}, {578, 141, 14, 18}
};
static const Gate reservoir_gates[] = {
    {{297, 201, 14, 27}, 30}, {{748, 201, 14, 27}, 138}
};
static const Rect reservoir_beacons[] = {
    {262, 199, 17, 29}, {453, 199, 17, 29}
};

/* The wide deck makes the first boost landing safe to practice. */
static const Rect outer_ring_platforms[] = {
    {0, 228, 213, 48}, {274, 228, 284, 48}, {626, 228, 459, 48},
    {1270, 228, 202, 48},
    {139, 185, 68, 10}, {230, 161, 45, 10}, {293, 183, 72, 10},
    {401, 192, 53, 10}, {474, 153, 64, 10}, {573, 188, 57, 10},
    {693, 181, 49, 10}, {917, 150, 50, 10}
};
static const Rect outer_ring_cells[] = {
    {245, 137, 14, 18}, {502, 129, 14, 18}, {935, 126, 14, 18}
};
static const Gate outer_ring_gates[] = {
    {{653, 201, 14, 27}, 60}, {{1354, 201, 14, 27}, 168}
};
static const Rect outer_ring_beacons[] = {
    {378, 199, 17, 29}, {1020, 199, 17, 29}, {1295, 199, 17, 29}
};

const Level levels[LEVEL_COUNT] = {
    {
        .name = "OFICINA", .width = 640, .spawn_x = 38, .spawn_floor = 228,
        .platforms = workshop_platforms, .platform_count = COUNT(workshop_platforms),
        .cells = workshop_cells, .cell_count = COUNT(workshop_cells),
        .beacons = workshop_beacons, .beacon_count = COUNT(workshop_beacons),
        .antenna = {570, 182, 36, 46}
    },
    {
        .name = "RESERVATÓRIO", .width = 864, .spawn_x = 38, .spawn_floor = 228,
        .platforms = reservoir_platforms, .platform_count = COUNT(reservoir_platforms),
        .cells = reservoir_cells, .cell_count = COUNT(reservoir_cells),
        .gates = reservoir_gates, .gate_count = COUNT(reservoir_gates),
        .beacons = reservoir_beacons, .beacon_count = COUNT(reservoir_beacons),
        .antenna = {782, 182, 36, 46}
    },
    {
        .name = "ANEL EXTERNO", .width = 1472, .spawn_x = 38, .spawn_floor = 228,
        .platforms = outer_ring_platforms, .platform_count = COUNT(outer_ring_platforms),
        .cells = outer_ring_cells, .cell_count = COUNT(outer_ring_cells),
        .gates = outer_ring_gates, .gate_count = COUNT(outer_ring_gates),
        .beacons = outer_ring_beacons, .beacon_count = COUNT(outer_ring_beacons),
        .antenna = {1406, 182, 36, 46}
    }
};
