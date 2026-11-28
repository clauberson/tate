#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void expect(bool condition, const char *message, const Game *g)
{
    if (condition)
        return;
    fprintf(stderr, "%s (x=%.1f, y=%.1f, cells=%u, falls=%u)\n",
            message, g->player.x, g->player.y, game_cell_count(g), g->falls);
    exit(EXIT_FAILURE);
}

static void navigate(Game *g, float target, bool jump, unsigned boost_step)
{
    for (unsigned step = 0; step < 150; ++step) {
        const Player *p = &g->player;
        const float estimate = p->x + p->vx * fabsf(p->vx) / (2 * 1450);
        game_step(g, (Input){.left = estimate > target + 1.2f,
                             .right = estimate < target - 1.2f,
                             .jump_pressed = step == 0 && jump,
                             .jump_held = jump,
                             .boost_pressed = step == boost_step});
    }
}

enum { NO_BOOST = 150, CROSSING_BOOST = 42 };

static void walk(Game *g, float x)
{
    navigate(g, x, false, NO_BOOST);
}

static void expect_landing(const Game *g, float x, float floor)
{
    expect(fabsf(g->player.x - x) < 4 && g->player.grounded &&
           fabsf(g->player.y + 22 - floor) < .1f,
           "Plataforma inacessivel pelo salto esperado", g);
}

static void land(Game *g, float x, float floor)
{
    navigate(g, x, true, NO_BOOST);
    expect_landing(g, x, floor);
}

static void check_boost(void)
{
    Game game;
    game_start(&game);
    game_step(&game, (Input){.boost_pressed = true});
    expect(game.player.grounded && game.player.boost_available &&
           game.player.boost_seconds == 0,
           "Impulso iniciado no chao sem salto", &game);

    walk(&game, 116);
    game_step(&game, (Input){.left = true, .jump_pressed = true, .jump_held = true});
    for (unsigned i = 0; i < 8; ++i)
        game_step(&game, (Input){.jump_held = true});
    const float height = game.player.y;
    const float start_x = game.player.x;
    game_step(&game, (Input){.left = true, .jump_held = true, .boost_pressed = true});
    expect(!game.player.boost_available && game.player.boost_seconds > 0 &&
           game.player.x < start_x && fabsf(game.player.y - height) < .1f,
           "Impulso aereo nao avancou mantendo a altura", &game);

    const float remaining = game.player.boost_seconds;
    game_step(&game, (Input){.left = true, .jump_held = true, .boost_pressed = true});
    expect(game.player.boost_seconds < remaining && fabsf(game.player.y - height) < .1f,
           "Segundo comando prolongou o impulso ativo", &game);

    for (unsigned i = 0; game.player.boost_seconds > 0 && i < STEPS_PER_SECOND; ++i)
        game_step(&game, (Input){.jump_held = true});
    expect(!game.player.grounded && !game.player.boost_available &&
           game.player.boost_seconds == 0,
           "Impulso nao encerrou no ar", &game);
    game_step(&game, (Input){.jump_held = true, .boost_pressed = true});
    expect(!game.player.boost_available && game.player.boost_seconds == 0,
           "Mais de um impulso no mesmo salto", &game);

    for (unsigned i = 0; !game.player.grounded && i < STEPS_PER_SECOND; ++i)
        game_step(&game, (Input){0});
    expect(game.player.grounded && game.player.boost_available,
           "Aterrissagem nao recarregou o impulso", &game);

    game_start(&game);
    game_step(&game, (Input){.right = true, .jump_pressed = true,
                             .jump_held = true, .boost_pressed = true});
    expect(!game.player.grounded && game.player.boost_available &&
           game.player.boost_seconds == 0,
           "Comando em solo consumiu o impulso do salto", &game);
}

static void check_gate(Game game)
{
    const Gate *gate = &gates[1];
    const unsigned cycle = 264;
    const unsigned warn = (cycle + 108 - gate->phase % cycle) % cycle;
    const unsigned live = (cycle + 150 - gate->phase % cycle) % cycle;
    expect(gate_state(gate, (warn + cycle - 1) % cycle) == GATE_IDLE &&
           gate_state(gate, warn) == GATE_WARNING &&
           gate_state(gate, (live + cycle - 1) % cycle) == GATE_WARNING &&
           gate_state(gate, live) == GATE_LIVE,
           "Janela de aviso da descarga incorreta", &game);

    game.player.x = gate->bounds.x;
    game.player.vx = 0;
    game.tick = (warn + cycle - 1) % cycle;
    const unsigned falls = game.falls;
    game_step(&game, (Input){0});
    expect(game.falls == falls, "Descarga em aviso causou retorno", &game);

    game.tick = (live + cycle - 1) % cycle;
    game_step(&game, (Input){0});
    expect(game.falls == falls + 1 && game.checkpoint == 2 &&
           fabsf(game.player.x - 1087) < .1f &&
           game_cell_count(&game) == CELL_COUNT &&
           game.notice == NOTICE_FALL && game.notice_seconds > 0,
           "Descarga ativa nao retornou ao farol mais recente", &game);
}

int main(void)
{
    check_boost();
    Game game;
    game_start(&game);

    walk(&game, 107);
    land(&game, 172, 185);
    land(&game, 247, 161);
    expect(game_cell_count(&game) == 1, "Primeira celula nao foi coletada", &game);
    land(&game, 324, 183);
    walk(&game, 382);
    expect(game.checkpoint == 1 && game.player.grounded, "Farol nao ativado", &game);

    Game fall = game;
    walk(&fall, 235);
    expect(fall.falls == 1 && fall.checkpoint == 1 && game_cell_count(&fall) == 1,
           "Queda nao preservou o farol e a celula coletada", &fall);

    land(&game, 425, 192);
    land(&game, 502, 153);
    expect(game_cell_count(&game) == 2, "Segunda celula nao foi coletada", &game);
    land(&game, 590, 188);
    land(&game, 674, 228);
    land(&game, 721, 181);
    land(&game, 791, 144);
    expect(game_cell_count(&game) == 3, "Terceira celula nao foi coletada", &game);
    land(&game, 864, 181);

    Game no_boost = game;
    navigate(&no_boost, 1090, true, NO_BOOST);
    expect(no_boost.falls > 0 && no_boost.checkpoint == 1,
           "Salto simples atravessou o vao reservado ao impulso", &no_boost);

    navigate(&game, 1090, true, CROSSING_BOOST);
    expect_landing(&game, 1090, 228);
    expect(game.checkpoint == 2 && game.falls == 0,
           "Travessia com impulso nao ativou o segundo farol", &game);
    check_gate(game);

    Game returning = game;
    walk(&returning, 1056);
    navigate(&returning, 865, true, CROSSING_BOOST);
    expect_landing(&returning, 865, 181);
    expect(returning.falls == 0 && returning.checkpoint == 2,
           "Travessia de volta com impulso falhou", &returning);

    walk(&game, 1123);
    land(&game, 1188, 228);
    walk(&game, 1195);
    expect(game_near_antenna(&game) && game.falls == 0, "Antena inacessivel", &game);

    Game missing = game;
    missing.cells &= ~1u;
    game_step(&missing, (Input){.use_pressed = true});
    expect(missing.mode == PLAYING && missing.notice == NOTICE_ANTENNA &&
           missing.notice_seconds > 0,
           "Antena aceitou menos de tres celulas", &missing);

    Game paused = game;
    paused.mode = PAUSED;
    game_step(&paused, (Input){.right = true, .use_pressed = true, .boost_pressed = true});
    expect(paused.mode == PAUSED && paused.tick == game.tick &&
           paused.player.x == game.player.x, "Pausa nao congelou a fase", &paused);

    game_step(&game, (Input){.use_pressed = true});
    expect(game.mode == COMPLETE, "Antena nao concluiu a fase", &game);
    static uint32_t pixels[VIEW_WIDTH * VIEW_HEIGHT];
    draw_game(pixels, &game);
    unsigned varied_pixels = 0;
    for (unsigned i = 1; i < VIEW_WIDTH * VIEW_HEIGHT; ++i)
        varied_pixels += pixels[i] != pixels[0];
    expect(varied_pixels > VIEW_WIDTH * VIEW_HEIGHT / 2, "Quadro final vazio", &game);

    game_start(&game);
    expect(game.mode == PLAYING && !game.checkpoint && game.falls == 0 &&
           game.player.boost_available && game_cell_count(&game) == 0,
           "Reinicio nao restaurou o estado inicial", &game);
    puts("TATE: percurso completo, impulso, dois farois, descargas e antena verificados.");
    return EXIT_SUCCESS;
}
