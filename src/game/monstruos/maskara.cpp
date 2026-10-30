// monstruos/maskara.pr-
// jefe +kara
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

fx::Task Maskara::run() {
    int id_disp = 0;  // (original) nunca se asigna: signal(id_disp,...) no hace nada
    int id_fondo = 0;

    int id_manod = 0;   // identificadores de la mano derecha
    int id_manoi = 0;   // identificadores de la mano izquierda
    int tiempo = 300;   // tiempo inbulnerable
    int angulo = 0;     // angulo de destino
    int a = 0;          // variable auxiliar
    int x1 = 0;
    int y1 = 0;
    int id_vidajefe = 0;

    contaor = 5;  // vida del jefe
    vidajefefuera = 0;
    ready = 0;
    x = 400;  // coordenadas iniciales
    y = 100;
    fpg_jefe = load_fpg("fpg/monstruos/maskara.fpg");
    id_fondo = spawn<Pon_fondo>(load_image("fondos/monstruos/fantasma.jpg"));
    file = fpg_jefe;
    spawn<Vidajefe>();

    id_vidajefe = get_id<Vidajefe2>();
    P(id_vidajefe).graph = graph;
    P(id_vidajefe).size = 60;
    alpha = 255;
    angulo = 90000;
    id_manoi = spawn<Mano>(0);
    id_manod = spawn<Mano>(1);
    spawn<Bola>(350, 200, 4, 0);
    spawn<Bola>(450, 200, 9, 1);
    co_await frame();

    a = spawn<Ondular>(x, y, z, 1, file, 256, 10000, 10000);

    for (tiempo = 0; tiempo <= 255; tiempo++) {
        P(a).alpha = tiempo;
        co_await frame();
    }

    signal(a, s_kill);

    // `a` sigue valiendo el id de ondular(); el bucle de invulnerabilidad lo
    // pone a 0 tras el primer impacto y a partir de ahí hace de contador.
    graph = 1;
    spawn<Readyando>();
    while (ready == 0) co_await frame();
    while (contaor > 0) {
        velocidad = 400;

        P(id_vidajefe).graph = graph;

        while (ready == 0) co_await frame();

        if (contaor < 5) {
            x = 400 + get_distx(angulo, 200);
            angulo += 1000;
            a++;
        }

        if (contaor == 4 && a > 400) {
            spawn<Crea_bola>();
            a = 2;
        }

        if (exists<Crea_bola>()) a = 2;

        if (contaor == 3 && a > 65) {
            spawn<Bola>(x, y + 30, 1, 1);
            a = 2;
        }

        if (contaor == 2 && a > 65) {
            spawn<Bola>(x - 20, y - 10, 6, 1);
            spawn<Bola>(x + 20, y - 10, 6, 1);
            a = 2;
        }

        if (alpha == 255) {  // colisones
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
                tiempo = 0;
                spawn<Trozo>(graph, x, y, rand(1, 4));  // quitamos vida, se hace invulnerable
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
                tiempo = 0;
                spawn<Trozo>(graph, x, y, rand(1, 4));  // quitamos vida, se hace invulnerable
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
                tiempo = 0;
                spawn<Trozo>(graph, x, y, rand(1, 4));  // quitamos vida, se hace invulnerable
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
                tiempo = 0;
                spawn<Trozo>(graph, x, y, rand(1, 4));  // quitamos vida, se hace invulnerable
            }
        }
        while (tiempo < 250 && contaor > 0) {
            if (contaor == 4) graph = 2;

            if (contaor == 3) graph = 3;

            if (contaor == 2) graph = 4;

            if (contaor == 1) graph = 5;

            if (a > 1) a = 0;
            alpha = 128;
            P(id_vidajefe).graph = graph;
            while (ready == 0) co_await frame();
            if (x < 400) x++;
            if (x > 400) x--;
            if (P(id_manod).x == 490 && P(id_manod).y == 250 && P(id_manoi).x == 310 && P(id_manoi).y == 250 &&
                x == 400) {
                if (a == 0) {
                    spawn<Crea_bola>();
                    a = 1;
                }
                if (tiempo < 250) {
                    tiempo++;
                }
            }
            co_await frame();
            angulo = 90000;
        }
        alpha = 255;
        co_await frame();
    }
    graph = 6;
    P(id_vidajefe).graph = graph;
    x1 = x;
    y1 = y;
    for (tiempo = 0; tiempo <= 120; tiempo++) {  // rompiendose
        P(id_vidajefe).graph = graph;
        x = x1 + rand(-10, +10);
        y = y1 + rand(-10, +10);
        spawn<Sombra2>(graph, x, y, flags);
        while (ready == 0 || reloj == 1) co_await frame();
        co_await frame();
    }
    graph = 0;
    vidajefefuera = 1;
    spawn<Trozo>(7, x1, y1, 1);
    spawn<Trozo>(8, x1, y1, 2);
    spawn<Trozo>(9, x1, y1, 3);
    spawn<Trozo>(10, x1, y1, 4);

    spawn<Bola>(x1 - 30, y1, 1, 0);
    spawn<Bola>(x1 - 20, y1 - 15, 6, 0);
    spawn<Bola>(x1 - 20, y1 + 15, 10, 0);
    spawn<Bola>(x1 - 10, y1 - 20, 13, 0);
    spawn<Bola>(x1 - 10, y1 - 10, 19, 0);
    spawn<Bola>(x1 - 10, y1, 20, 0);
    spawn<Bola>(x1 - 10, y1 + 10, 21, 0);
    spawn<Bola>(x1 - 10, y1 + 20, 22, 0);

    spawn<Bola>(x1 + 30, y1, 1, 1);
    spawn<Bola>(x1 + 20, y1 - 15, 6, 1);
    spawn<Bola>(x1 + 20, y1 + 15, 10, 1);
    spawn<Bola>(x1 + 10, y1 - 20, 13, 1);
    spawn<Bola>(x1 + 10, y1 - 10, 19, 1);
    spawn<Bola>(x1 + 10, y1, 20, 1);
    spawn<Bola>(x1 + 10, y1 + 10, 21, 1);
    spawn<Bola>(x1 + 10, y1 + 20, 22, 1);

    while (bolas > 0) co_await frame();  // espera hasta que no hayan bolas y sale
    jefe = 0;
    signal(id_fondo, s_kill);
    if (modo_juego == 1) spawn<Fondos_panic>();
    if (modo_juego == 2) spawn<Fondos_tour>();
}

fx::Task Mano::run() {
    int id_disp = 0;  // (original) nunca se asigna: signal(id_disp,...) no hace nada
    int angulo = 0;
    int tiempo = 120;
    int x1 = 0;
    int y1 = 0;
    int id_bloque = 0;

    file = fpg_jefe;
    graph = 11;
    y = 250;
    if (lao == 0) {
        x = 300;
        angle = 90000;
    } else {
        flags = 1;
        x = 500;
        angle = -90000;
    }
    for (;;) {

        if (id_bloque == 0) id_bloque = spawn<Bloques>(x, y, 0, 10);
        P(id_bloque).x = x;
        P(id_bloque).y = y;
        P(id_bloque).size_x = 80;
        P(id_bloque).alpha = 0;
        while (ready == 0) co_await frame();
        if (lao == 0) {
            P(id_bloque).angle = angle + 45000;
        } else {
            P(id_bloque).angle = angle - 45000;
        }

        if (contaor == 4) {
            if (lao == 0) {
                x = P(father).x - 100;
            } else {
                x = P(father).x + 100;
            }
        }
        if (contaor == 3) {
            if (lao == 0) {
                x = 400 + get_distx(angulo, 200);
                angulo += 1000;
                if (y < 450) y++;
                if (angle < 45000) angle += 1000;
            } else {
                x = 400 + get_distx(angulo, 200);
                angulo += 1000;
            }
        }
        if (contaor == 2) {
            if (lao == 0) {
                x = 400 + get_distx(angulo, 200);
                angulo += 1000;
            } else {
                x = 400 + get_distx(angulo, 200);
                angulo += 1000;
                if (y < 450) y++;
                if (angle > -45000) angle -= 1000;
            }
        }
        if (contaor == 1) {
            if (lao == 0) {
                x = 400 + get_distx(angulo, 200);
                angulo += 1000;
            } else {
                x = 400 + get_distx(angulo, 200);
                angulo += 1000;
                if (y < 350) y++;
            }
        }
        if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                     OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
            signal(p1_disparos[1], s_kill);
            p1_disparos[1] = 0;
            signal(p1_disparos[2], s_kill);
            p1_disparos[2] = 0;
            if (contaor < 4) tiempo = 0;  // paralizado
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
            if (contaor < 4) tiempo = 0;  // paralizado
        }
        if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                     OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
            signal(p2_disparos[1], s_kill);
            p2_disparos[1] = 0;
            signal(p2_disparos[2], s_kill);
            p2_disparos[2] = 0;
            if (contaor < 4) tiempo = 0;  // paralizado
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
            if (contaor < 4) tiempo = 0;  // paralizado
        }
        x1 = x;
        y1 = y;

        if (collision<Muneco1>()) {
            if (x > P(id_p1).x) P(id_p1).x -= 5;
            else P(id_p1).x += 5;
        }
        if (collision<Muneco2>()) {
            if (x > P(id_p2).x) P(id_p2).x -= 5;
            else P(id_p2).x += 5;
        }

        while (tiempo < 120) {
            while (ready == 0) co_await frame();
            tiempo++;
            x = x1 + rand(-5, +5);
            y = y1 + rand(-5, +5);
            if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                         OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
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
            }
            if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                         OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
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
            }
            if (P(father).alpha == 128) {
                tiempo = 120;
                break;
            }
            P(id_bloque).x = x;
            P(id_bloque).y = y;
            if (lao == 0) {
                P(id_bloque).angle = angle + 45000;
            } else {
                P(id_bloque).angle = angle - 45000;
            }
            co_await frame();
        }

        while (P(father).alpha == 128 && contaor > 0) {
            while (ready == 0) co_await frame();
            if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                         OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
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
            }
            if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                         OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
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
            }
            if (y < 250) y++;
            if (y > 250) y--;
            if (angle < 0) angle += 1000;
            if (angle > 0) angle -= 1000;
            if (lao == 0) {
                if (x < 310) x++;
                if (x > 310) x--;
            } else {
                if (x < 490) x++;
                if (x > 490) x--;
            }
            co_await frame();
            angulo = 90000;
            P(id_bloque).x = x;
            P(id_bloque).y = y;
            if (lao == 0) {
                P(id_bloque).angle = angle + 45000;
            } else {
                P(id_bloque).angle = angle - 45000;
            }
        }
        if (contaor == 0) {
            spawn<Trozo>(graph, x, y, lao + 2);
            signal(id_bloque, s_kill);
            break;
        }
        co_await frame();
    }
}

fx::Task Crea_bola::run() {
    int id_disp = 0;  // (original) nunca se asigna: signal(id_disp,...) no hace nada

    y = 250;
    x = 400;
    if (contaor == 4) {
        graph = 715;
        for (alpha = 0; alpha <= 255; alpha++) {
            while (ready == 0) co_await frame();
            if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                         OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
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
            }
            if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                         OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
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
            }
            x = P(father).x;
            if (contaor == 3) {
                signal(id(), s_kill);
            }
            co_await frame();
        }
        spawn<Bola>(P(father).x, 250, 8, 1);
    }
    if (contaor == 3) {
        graph = 801;
        for (alpha = 0; alpha <= 255; alpha++) {
            while (ready == 0) co_await frame();
            if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                         OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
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
            }
            if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                         OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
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
            }
            co_await frame();
        }
        spawn<Bola>(400, 250, 12, 1);
    }
    if (contaor == 2) {
        graph = 703;
        for (alpha = 0; alpha <= 255; alpha++) {
            while (ready == 0) co_await frame();
            if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                         OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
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
            }
            if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                         OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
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
            }
            co_await frame();
        }
        spawn<Bola>(400, 250, 3, 1);
    }
    if (contaor == 1) {
        graph = 704;
        for (alpha = 0; alpha <= 255; alpha++) {
            while (ready == 0) co_await frame();
            if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                         OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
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
            }
            if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                         OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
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
            }
            co_await frame();
        }
        spawn<Bola>(400, 250, 4, 1);
    }

    co_await frame();
}

fx::Task Trozo::run() {
    int velocidadtrozo = 0;

    file = fpg_jefe;
    if (direccion == 1 || direccion == 4) {
        velocidadtrozo = -20;
    }
    alpha = 128;
    while (y < 650) {
        if (direccion == 1) {
            x += 6;
            y += velocidadtrozo / 4;
        }
        if (direccion == 2) {
            x += 6;
            y += velocidadtrozo / 4;
        }
        if (direccion == 3) {
            x -= 6;
            y += velocidadtrozo / 4;
        }
        if (direccion == 4) {
            x -= 6;
            y += velocidadtrozo / 4;
        }
        if (direccion < 3) angle -= 20000;
        else angle += 20000;
        velocidadtrozo++;
        spawn<Sombra2>(graph, x, y, flags);
        while (ready == 0 || reloj == 1) co_await frame();
        co_await frame();
    }
}

fx::Task Ondular::run() {
    int angulo = 0;
    int altura = 0;
    int desfase = 0;

    // graph es un mapa de new_map() (librería del sistema, código >= 1000)
    // aunque `file` es el FPG del jefe, tanto para dibujar el proceso como en
    // map_block_copy(): Fénix busca los códigos >= 1000 en la librería del
    // sistema sea cual sea el file.
    // (original) El alto y el ancho del bucle se miran en el file 0, no en `file`.
    for (;;) {
        graph = new_map(radio * 2 + graphic_info(file, grafico, g_wide), graphic_info(file, grafico, g_height), 16);

        angulo = desfase;
        for (altura = 0; altura <= graphic_info(0, grafico, g_height); altura++) {
            map_block_copy(file, graph, radio + get_distx(angulo, radio), altura, grafico, 0, altura,
                           graphic_info(0, grafico, g_wide), 1, 128);
            angulo += omega;
        }
        desfase += delta;
        if (radio > 1) radio--;
        if (angulo > 360000) angulo = 0;
        if (desfase > 360000) desfase = 0;
        co_await frame();
        unload_map(0, graph);
    }
}
