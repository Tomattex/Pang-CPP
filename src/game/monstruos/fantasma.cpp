// monstruos/fantasma.pr-
// Un fantasma creado por Carles
#include <initializer_list>

#include "game/game.hpp"

namespace {

// AND / OR de Fénix: operan bit a bit y evalúan todos los operandos, siempre de
// izquierda a derecha. Con `|` y `&` de C++ el orden de evaluación no está
// garantizado, y aquí importa: cada collision(Type x) continúa la búsqueda de la
// llamada anterior si es del mismo tipo. Los elementos de unas llaves sí se
// evalúan en orden. La verdad del resultado se mira con odd().
int OR(std::initializer_list<int> v) {
    int r = 0;
    for (int e : v) r |= e;
    return r;
}
int AND(std::initializer_list<int> v) {
    int r = ~0;
    for (int e : v) r &= e;
    return r;
}

}  // namespace

fx::Task Fantasma::run() {
    int lao = 0;
    int temporizador = -40;
    int bolasmax = 32;
    int id_sombra = 0;
    int id_disp = 0;  // (original) nunca se asigna: signal(id_disp,...) no hace nada
    int id_fondo = 0;

    contaor = 5;
    vidajefefuera = 0;
    ready = 0;
    x = 400;
    y = 20;
    fpg_jefe = load_fpg("fpg/monstruos/fantasma.fpg");
    id_fondo = spawn<Pon_fondo>(load_image("fondos/monstruos/fantasma.jpg"));
    file = fpg_jefe;
    spawn<Vidajefe>();
    graph = 1;
    flags = 1;
    size = 0;
    for (alpha = 0; alpha <= 100; alpha += 1) {
        y++;
        size++;
        co_await frame();
    }
    id_sombra = spawn<Fantasma_opaco>();
    spawn<Readyando>();
    while (ready == 0) co_await frame();
    while (contaor > 0) {
        velocidad = 400;
        while (ready == 0 || reloj == 1) co_await frame();
        if (lao == 0) {
            x += 2;
            flags = 1;
        } else {
            x -= 2;
            flags = 0;
        }
        if (x > 700) lao = 1;
        if (x < 100) lao = 0;
        if (temporizador < 41) temporizador++;
        if (bolasmax > 0 && temporizador > 30 && bolas < 12) {
            bolasmax--;
            temporizador = 0;
            spawn<Fantasma_bola>(rand(1, 16));
        }
        if (bolasmax == 0) {
            if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                         OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
                if (players == 1 || players == 3) {
                    p1_bonus += 100;
                    p1_puntos += 500;
                }
                contaor--;
                co_await frame(400);
            }
            if (odd(OR({collision<Cachodisp>(), collision<Dispcab>(), collision<Cachodisp2>(),
                        collision<Dispcab2>()}))) {
                if (p1_arma == 4) signal(id_disp, s_kill);
                if (odd(OR({collision<Cachodisp>(), collision<Dispcab>()}))) {
                    signal(p1_disparos[1], s_kill);
                    p1_disparos[1] = 0;
                }
                if (odd(OR({collision<Cachodisp2>(), collision<Dispcab2>()}))) {
                    signal(p1_disparos[2], s_kill);
                    p1_disparos[2] = 0;
                }
                if (players == 1 || players == 3) {
                    p1_bonus += 100;
                    p1_puntos += 500;
                }
                contaor--;
                co_await frame(400);
            }
            if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                         OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
                if (players == 2 || players == 3) {
                    p2_bonus += 100;
                    p2_puntos += 500;
                }
                contaor--;
                co_await frame(400);
            }
            if (odd(OR({collision<Cachodisp3>(), collision<Dispcab3>(), collision<Cachodisp4>(),
                        collision<Dispcab4>()}))) {
                if (p2_arma == 4) signal(id_disp, s_kill);
                if (odd(OR({collision<Cachodisp3>(), collision<Dispcab3>()}))) {
                    signal(p2_disparos[1], s_kill);
                    p2_disparos[1] = 0;
                }
                if (odd(OR({collision<Cachodisp4>(), collision<Dispcab4>()}))) {
                    signal(p2_disparos[2], s_kill);
                    p2_disparos[2] = 0;
                }
                if (players == 2 || players == 3) {
                    p2_bonus += 100;
                    p2_puntos += 500;
                }
                contaor--;
                co_await frame(400);
            }
        }
        co_await frame();
    }
    matabolas = 1;
    signal(id_sombra, s_kill);
    for (size = 100; size >= 0; size -= 5) {
        angle += 5000;
        co_await frame();
    }
    matabolas = 0;
    jefe = 0;
    vidajefefuera = 1;
    signal(id_fondo, s_kill);
    if (modo_juego == 1) spawn<Fondos_panic>();
    if (modo_juego == 2) spawn<Fondos_tour>();
}

fx::Task Fantasma_bola::run() {
    [[maybe_unused]] int id_clipbola = 0;
    int radio = 0;
    int temporizador = 0;
    int id_disp = 0;
    int rompida = 0;
    int lao = 0;
    int id_sombra = 0;

    z = -1;
    lao = rand(0, 1);
    angle = rand(0, 360) * 1000;
    if (tamano < 6) tamano = 1;
    if (tamano > 6 && tamano < 10) tamano = 6;
    if (tamano > 10 && tamano < 13) tamano = 10;
    if (tamano > 13 && tamano < 17) tamano = 13;
    bolas++;
    if (tamano == 1) graph = 701;
    if (tamano == 6) graph = 711;
    if (tamano == 10) {
        graph = 801;
        size = 33;
    }
    if (tamano == 13) graph = 717;
    alpha = 130;
    id_sombra = spawn<Fantasma_bola_sombra>();
    while (temporizador < 400) {
        while (ready == 0) co_await frame();
        // (original) Los paréntesis hacen que el último id_disp= se quede con el OR
        // bit a bit de los seis últimos collision() y de matabolas==1.
        if (odd(OR({(id_disp = collision<Cachodisp>()), (id_disp = collision<Cachodisp2>()),
                    (id_disp = OR({collision<Dispcab>(), (id_disp = collision<Dispcab2>()),
                                   (id_disp = collision<Cachodisp3>()), (id_disp = collision<Cachodisp4>()),
                                   (id_disp = collision<Dispcab3>()), (id_disp = collision<Dispcab4>()),
                                   matabolas == 1}))}))) {
            rompida = 1;
            break;
        }
        if (reloj == 0) {
            if (radio < 240) radio++;
            if (lao == 0) angle += 1000;
            else angle -= 1000;
            temporizador++;
        }
        x = P(father).x + get_distx(angle, radio / 2);
        y = P(father).y + get_disty(angle, radio / 2);
        co_await frame();
    }
    if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                 OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
        signal(p1_disparos[1], s_kill);
        p1_disparos[1] = 0;
        signal(p1_disparos[2], s_kill);
        p1_disparos[2] = 0;
        if (players == 1 || players == 3) {
            p1_bonus += 100;
            p1_puntos += 500;
        }
        p1_bolas++;
        if (tamano == 17) p1_bolas += 50;
    }
    if (odd(OR({collision<Cachodisp>(), collision<Dispcab>(), collision<Cachodisp2>(), collision<Dispcab2>()}))) {
        if (p1_arma == 4) signal(id_disp, s_kill);
        if (odd(OR({collision<Cachodisp>(), collision<Dispcab>()}))) {
            signal(p1_disparos[1], s_kill);
            p1_disparos[1] = 0;
        }
        if (odd(OR({collision<Cachodisp2>(), collision<Dispcab2>()}))) {
            signal(p1_disparos[2], s_kill);
            p1_disparos[2] = 0;
        }
        if (players == 1 || players == 3) {
            p1_bonus += 100;
            p1_puntos += 500;
        }
        p1_bolas++;
        if (tamano == 17) p1_bolas += 50;
    }
    if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                 OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
        signal(p2_disparos[1], s_kill);
        p2_disparos[1] = 0;
        signal(p2_disparos[2], s_kill);
        p2_disparos[2] = 0;
        if (players == 2 || players == 3) {
            p2_bonus += 100;
            p2_puntos += 500;
        }
        p2_bolas++;
        if (tamano == 17) p2_bolas += 50;
    }
    if (odd(OR({collision<Cachodisp3>(), collision<Dispcab3>(), collision<Cachodisp4>(), collision<Dispcab4>()}))) {
        if (p2_arma == 4) signal(id_disp, s_kill);
        if (odd(OR({collision<Cachodisp3>(), collision<Dispcab3>()}))) {
            signal(p2_disparos[1], s_kill);
            p2_disparos[1] = 0;
        }
        if (odd(OR({collision<Cachodisp4>(), collision<Dispcab4>()}))) {
            signal(p2_disparos[2], s_kill);
            p2_disparos[2] = 0;
        }
        if (players == 2 || players == 3) {
            p2_bonus += 100;
            p2_puntos += 500;
        }
        p2_bolas++;
        if (tamano == 17) p2_bolas += 50;
    }
    bolas--;
    if (rompida == 0) spawn<Bola>(x, y, tamano, lao);
    else spawn<Suena>(s2);
    signal(id_sombra, s_kill);
}

fx::Task Fantasma_bola_sombra::run() {
    int fuego_anim = 0;

    z = P(father).z + 1;
    file = fpg_jefe;
    graph = 2;
    alpha = 128;
    size = 130;
    for (;;) {
        if (fuego_anim < 40) fuego_anim++;
        else fuego_anim = 0;
        if (fuego_anim < 10) graph = 2;
        if (fuego_anim > 10 && fuego_anim <= 20) graph = 3;
        if (fuego_anim > 20 && fuego_anim <= 30) graph = 4;
        if (fuego_anim > 30 && fuego_anim <= 40) graph = 3;
        if (exists(father)) {
            x = P(father).x;
            y = P(father).y;
        } else {
            co_return;
        }
        co_await frame();
    }
}

fx::Task Fantasma_opaco::run() {
    z = P(father).z + 1;
    file = fpg_jefe;
    graph = 5;
    for (;;) {
        for (alpha = 0; alpha <= 200; alpha++) {
            if (exists(father)) {
                x = P(father).x;
                y = P(father).y;
                flags = P(father).flags;
            } else {
                co_return;
            }
            co_await frame();
        }
        for (alpha = 200; alpha >= 0; alpha--) {
            if (exists(father)) {
                x = P(father).x;
                y = P(father).y;
                flags = P(father).flags;
            } else {
                co_return;
            }
            co_await frame();
        }
        co_await frame(12000);
    }
}
