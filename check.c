#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void expect(bool condition, const char *message, const Game *g)
{
    if (condition)
        return;
    fprintf(stderr, "%s (fase=%u, x=%.1f, y=%.1f, celulas=%u, quedas=%u)\n",
            message, g->level_index + 1, g->player.x, g->player.y,
            game_cell_count(g), g->falls);
    exit(EXIT_FAILURE);
}

static void navigate(Game *g, float target, bool jump, unsigned boost_step)
{
    for (unsigned step = 0; step < 150; ++step) {
        const Player *p = &g->player;
        const float estimate = p->x + p->vx * fabsf(p->vx) / (2 * AIR_ACCELERATION);
        game_step(g, (Input){.left = estimate > target + 1.2f,
                             .right = estimate < target - 1.2f,
                             .jump_pressed = step == 0 && jump,
                             .jump_held = jump,
                             .boost_pressed = step == boost_step});
    }
}

enum { NO_BOOST = 150, CROSSING_BOOST = 42, PRACTICE_BOOST = 32 };

static void walk(Game *g, float x)
{
    navigate(g, x, false, NO_BOOST);
}

static void expect_landing(const Game *g, float x, float floor)
{
    expect(fabsf(g->player.x - x) < 4 && g->player.grounded &&
           fabsf(g->player.y + PLAYER_HEIGHT - floor) < .1f,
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
    const Level *level = game_level(&game);
    const Gate *gate = &level->gates[1];
    const unsigned cycle = GATE_CYCLE;
    const unsigned warn = (cycle + GATE_WARNING_AT - gate->phase % cycle) % cycle;
    const unsigned live = (cycle + GATE_LIVE_AT - gate->phase % cycle) % cycle;
    expect(gate_state(gate, (warn + cycle - 1) % cycle) == GATE_IDLE &&
           gate_state(gate, warn) == GATE_WARNING &&
           gate_state(gate, (live + cycle - 1) % cycle) == GATE_WARNING &&
           gate_state(gate, live) == GATE_LIVE,
           "Janela de aviso da descarga incorreta", &game);

    game.player.x = gate->bounds.x;
    game.player.vx = 0;
    game.tick = (live + cycle - 1) % cycle;
    game.level_tick = (warn + cycle - 1) % cycle;
    const unsigned falls = game.falls;
    game_step(&game, (Input){0});
    expect(game.falls == falls, "Descarga em aviso causou retorno", &game);

    game.tick = (warn + cycle - 1) % cycle;
    game.level_tick = (live + cycle - 1) % cycle;
    game_step(&game, (Input){0});
    const Rect last = level->beacons[level->beacon_count - 1];
    expect(game.falls == falls + 1 && game.checkpoint == level->beacon_count &&
           fabsf(game.player.x - last.x) < .1f &&
           game.previous_x == game.player.x && game.previous_camera == game.camera &&
           game_cell_count(&game) == level->cell_count &&
           game.notice == NOTICE_FALL && game.notice_seconds > 0,
           "Descarga ativa nao retornou ao farol mais recente", &game);
}

static void check_restart(void)
{
    Game game;
    game_start(&game);
    game.best_ticks = 77;
    walk(&game, 116);
    for (unsigned i = 0; i < RESTART_HOLD_STEPS / 4; ++i)
        game_step(&game, (Input){.restart_held = true});
    game_step(&game, (Input){0});
    expect(game.player.x > 100 && game.restart_steps == 0,
           "Toque curto em R reiniciou a fase", &game);

    for (unsigned i = 0; i + 1 < RESTART_HOLD_STEPS; ++i)
        game_step(&game, (Input){.restart_held = true});
    expect(game.player.x > 100, "R reiniciou antes do tempo de espera", &game);
    const unsigned before_restart = game.tick;
    game_step(&game, (Input){.restart_held = true});
    expect(game.level_tick == 0 && game.tick == before_restart + 1 &&
           game.player.x < 100 && game.best_ticks == 77,
           "Segurar R nao reiniciou a fase ou perdeu tempo e recorde", &game);

    const unsigned restarted_at = game.tick;
    for (unsigned i = 0; i < 2 * RESTART_HOLD_STEPS; ++i)
        game_step(&game, (Input){.restart_held = true});
    expect(game.level_tick == 2 * RESTART_HOLD_STEPS &&
           game.tick == restarted_at + game.level_tick,
           "Manter R pressionado reiniciou a fase de novo", &game);
}

static void expect_local_reset(const Game *g)
{
    const Level *level = game_level(g);
    expect(g->mode == PLAYING && g->level_tick == 0 && g->cells == 0 &&
           g->checkpoint == 0 && g->notice == NOTICE_NONE &&
           g->notice_seconds == 0 && g->player.grounded && g->player.boost_available &&
           fabsf(g->player.x - level->spawn_x) < .1f &&
           fabsf(g->player.y + PLAYER_HEIGHT - level->spawn_floor) < .1f &&
           g->previous_x == g->player.x && g->previous_y == g->player.y &&
           g->previous_camera == g->camera,
           "Transicao nao limpou o estado local da fase", g);
}

static void advance_at_antenna(Game *g)
{
    const unsigned index = g->level_index;
    const unsigned best = g->best_ticks;
    const unsigned falls = g->falls;
    expect(game_near_antenna(g) && game_cell_count(g) == game_level(g)->cell_count,
           "Rota terminou longe da antena ou deixou celulas para tras", g);
    game_advance(g);
    expect(g->mode == PLAYING && g->level_index == index,
           "Fase avancou antes de acionar a antena", g);

    Game missing = *g;
    missing.cells &= ~1u;
    game_step(&missing, (Input){.use_pressed = true});
    game_advance(&missing);
    expect(missing.mode == PLAYING && missing.level_index == index &&
           missing.notice == NOTICE_ANTENNA, "Fase avancou com celula faltando", &missing);

    game_step(g, (Input){.use_pressed = true});
    expect(g->mode == LEVEL_CLEARED && g->level_index == index &&
           g->best_ticks == best && !g->new_record,
           "Antena intermediaria mudou de fase ou gravou recorde antes da hora", g);
    const unsigned completed_at = g->tick;
    const unsigned local_end = g->level_tick;
    game_step(g, (Input){.right = true, .use_pressed = true});
    expect(g->tick == completed_at && g->level_tick == local_end,
           "Tempo continuou passando na transicao", g);

    game_advance(g);
    expect(g->level_index == index + 1 && game_level(g) == &levels[index + 1] &&
           g->tick == completed_at && g->falls == falls && g->best_ticks == best,
           "Transicao perdeu estatisticas da sessao", g);
    expect_local_reset(g);
}

static void check_first_level(Game *g)
{
    expect(g->level_index == 0 && game_level(g) == &levels[0],
           "Sessao nao iniciou na primeira fase", g);
    expect_local_reset(g);

    walk(g, 84);
    land(g, 145, 192);
    land(g, 216, 169);
    expect(game_cell_count(g) == 1, "Primeira celula da primeira fase nao foi coletada", g);
    land(g, 285, 188);
    land(g, 358, 194);
    land(g, 435, 158);
    expect(game_cell_count(g) == 2, "Segunda celula da primeira fase nao foi coletada", g);
    Game far = *g;
    game_step(&far, (Input){.use_pressed = true});
    game_advance(&far);
    expect(far.mode == PLAYING && far.level_index == 0 && !game_near_antenna(&far),
           "Comando longe da antena avancou a fase", &far);

    walk(g, 568);
    advance_at_antenna(g);
}

static void check_second_level(Game *g)
{
    walk(g, 76);
    land(g, 141, 178);
    land(g, 231, 153);
    expect(game_cell_count(g) == 1, "Primeira celula da segunda fase nao foi coletada", g);
    land(g, 326, 228);
    walk(g, 337);
    land(g, 450, 228);
    land(g, 501, 197);
    expect(game_cell_count(g) == 2, "Segunda celula da segunda fase nao foi coletada", g);
    land(g, 577, 165);
    expect(game_cell_count(g) == 3, "Terceira celula da segunda fase nao foi coletada", g);

    walk(g, 629);
    Game restarted = *g;
    for (unsigned step = 0; restarted.falls == g->falls && step < 60; ++step)
        game_step(&restarted, (Input){.right = true});
    expect(restarted.falls == g->falls + 1 && restarted.checkpoint == 2 &&
           game_cell_count(&restarted) == 3, "Queda no reservatorio nao retornou ao farol", &restarted);
    restarted.best_ticks = 103;
    const unsigned before_restart = restarted.tick;
    game_restart(&restarted);
    expect(restarted.level_index == 1 && game_level(&restarted) == &levels[1] &&
           restarted.tick == before_restart && restarted.falls == g->falls + 1 &&
           restarted.best_ticks == 103 && !restarted.new_record,
           "Reinicio mudou a fase ou apagou estatisticas da sessao", &restarted);
    expect_local_reset(&restarted);

    land(g, 711, 228);
    land(g, 781, 228);
    advance_at_antenna(g);
}

int main(void)
{
    check_boost();
    check_restart();
    Game game;
    game_start(&game);
    check_first_level(&game);
    check_second_level(&game);
    expect(game.level_index == 2 && game_level(&game) == &levels[2],
           "Sequencia nao chegou a terceira fase", &game);
    const Level *level = game_level(&game);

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

    Game practice = game;
    navigate(&practice, 942, true, NO_BOOST);
    expect(practice.falls == 0 && practice.player.grounded &&
           fabsf(practice.player.y + PLAYER_HEIGHT - 228) < .1f &&
           game_cell_count(&practice) == 2,
           "Salto simples alcancou a plataforma de treino ou causou retorno", &practice);
    navigate(&game, 942, true, PRACTICE_BOOST);
    expect_landing(&game, 942, 150);
    expect(game_cell_count(&game) == 3, "Terceira celula nao foi coletada", &game);

    walk(&game, 1060);
    expect(game.checkpoint == 2 && game.falls == 0, "Farol antes do vao nao foi ativado", &game);

    Game no_boost = game;
    for (unsigned step = 0; no_boost.falls == 0 && step < 600; ++step)
        game_step(&no_boost, (Input){.right = true, .jump_pressed = step == 0,
                                     .jump_held = true});
    expect(no_boost.falls == 1 && no_boost.checkpoint == 2 &&
           fabsf(no_boost.player.x - level->beacons[1].x) < .1f,
           "Salto simples atravessou o vao ou o retorno nao foi ao farol anterior", &no_boost);

    navigate(&game, 1298, true, CROSSING_BOOST);
    expect_landing(&game, 1298, 228);
    expect(game.checkpoint == 3 && game.falls == 0,
           "Travessia com impulso nao ativou o ultimo farol", &game);
    check_gate(game);

    Game returning = game;
    walk(&returning, 1264);
    navigate(&returning, 1060, true, CROSSING_BOOST);
    expect_landing(&returning, 1060, 228);
    expect(returning.falls == 0 && returning.checkpoint == 3,
           "Travessia de volta com impulso falhou", &returning);

    walk(&game, 1331);
    land(&game, 1396, 228);
    walk(&game, 1403);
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

    Game slower = game;
    slower.best_ticks = slower.tick;
    game_step(&slower, (Input){.use_pressed = true});
    expect(slower.mode == COMPLETE && !slower.new_record && slower.best_ticks == game.tick,
           "Tempo pior substituiu o recorde", &slower);

    game_step(&game, (Input){.use_pressed = true});
    expect(game.mode == COMPLETE && game.new_record && game.best_ticks == game.tick,
           "Antena nao concluiu a fase ou nao registrou o recorde", &game);
    static uint32_t pixels[VIEW_WIDTH * VIEW_HEIGHT];
    draw_game(pixels, &game, 1);
    unsigned varied_pixels = 0;
    for (unsigned i = 1; i < VIEW_WIDTH * VIEW_HEIGHT; ++i)
        varied_pixels += pixels[i] != pixels[0];
    expect(varied_pixels > VIEW_WIDTH * VIEW_HEIGHT / 2, "Quadro final vazio", &game);

    const unsigned record = game.best_ticks;
    game_new_run(&game);
    expect(game.mode == PLAYING && game.level_index == 0 && game.tick == 0 &&
           game.level_tick == 0 && !game.checkpoint && game.falls == 0 &&
           game.player.boost_available && game_cell_count(&game) == 0 &&
           game.best_ticks == record && !game.new_record,
           "Nova sessao nao voltou ao inicio ou perdeu o recorde", &game);
    puts("TATE: tres setores completos, impulso, farois, descargas, reinicio, recorde e antenas verificados.");
    return EXIT_SUCCESS;
}
