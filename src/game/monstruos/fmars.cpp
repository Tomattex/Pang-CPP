// monstruos/fmars.pr-
// Su bloque GLOBAL (fmars_ybajar, fmars_dire, fmars_timerbajar, fmars_xmoverse,
// fmars_bichos, fmars_song) está en globals.hpp.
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

fx::Task Fmars::run() {
    int id_fondo = 0;

    // (original) fmars_ybajar, fmars_dire y fmars_timerbajar no se reinician
    // nunca: una segunda partida contra este jefe empieza con lo que quedó.
    file = load_fpg("fpg/monstruos/fmars.fpg");
    id_fondo = spawn<Pon_fondo>(load_image("fondos/monstruos/fmars.jpg"));
    fmars_song = load_song("cd-ogg/monstruos/fmars.xm");
    play_song(fmars_song, 99);
    for (x = 1; x <= 8; x++) {
        spawn<Fmars_malo>(79 * x, 40 + 60, 0);
        spawn<Fmars_malo>(79 * x, 40 + 120, 1);
        spawn<Fmars_malo>(79 * x, 40 + 180, 2);
    }
    fmars_bichos = 24;
    spawn<Readyando>();
    while (bolas > 0) {
        co_await frame();
        if (fmars_dire == 0) {
            fmars_xmoverse = -2;
        }
        if (fmars_dire == 1) {
            fmars_xmoverse = 2;
        }
        if (fmars_ybajar > 0 && fmars_timerbajar >= fmars_bichos) {
            fmars_ybajar--;
        }
    }
    stop_song();
    unload_fpg(file);
    unload_song(fmars_song);
    jefe = 0;
    signal(id_fondo, s_kill);
    if (modo_juego == 1) spawn<Fondos_panic>();
    if (modo_juego == 2) spawn<Fondos_tour>();
}

fx::Task Fmars_malo::run() {
    [[maybe_unused]] int choque = 0;
    int graphbase = 0;
    int id_disp = 0;
    int vez = 0;

    file = P(father).file;
    bolas++;
    if (tipo == 0) {
        graphbase = 1;
    }
    if (tipo == 1) {
        graphbase = 101;
    }
    if (tipo == 2) {
        graphbase = 201;
    }
    graph = graphbase;
    z = -2;
    size = 130;
    do {
        while (ready == 0) co_await frame();
        if (fmars_ybajar > 0) {
            fmars_timerbajar++;
            y += 20;
        }
        co_await frame(20 + (fmars_bichos * 5));
        if (vez == 2) vez = 1;
        if (vez == 3) vez = 0;
        if (vez == 0) {
            if (animglobal < 15) {
                graph = graphbase;
            }
            if (animglobal < 30 && animglobal >= 15) {
                graph = graphbase + 1;
            }
            if (animglobal < 45 && animglobal >= 30) {
                graph = graphbase + 2;
            }
            if (animglobal < 60 && animglobal >= 45) {
                graph = graphbase + 3;
            }
            if (animglobal == 59) vez = 2;
        }
        if (vez == 1) {
            if (animglobal < 15) {
                graph = graphbase + 4;
            }
            if (animglobal < 30 && animglobal >= 15) {
                graph = graphbase + 3;
            }
            if (animglobal < 45 && animglobal >= 30) {
                graph = graphbase + 2;
            }
            if (animglobal < 60 && animglobal >= 45) {
                graph = graphbase + 1;
            }
            if (animglobal == 59) vez = 3;
        }
        if (ready == 1) {
            if (rand(0, 1000) == 5) {
                spawn<Fmars_lanzabola>();
            }
            x += fmars_xmoverse;
            if (x >= 740 && fmars_dire == 1) {
                fmars_dire = 0;
            }
            if (x < 60 && fmars_dire == 0) {
                fmars_ybajar = 1;
                fmars_dire = 1;
            }
        }
        if (collision<Muneco1>()) {
            p1_muere = 1;
            break;
        }
        if (collision<Muneco2>()) {
            p2_muere = 1;
            break;
        }
        // (original) Los paréntesis hacen que el último id_disp= se quede con el OR
        // bit a bit de los seis últimos collision(), no con uno de ellos.
    } while (!odd(OR({(id_disp = collision<Cachodisp>()), (id_disp = collision<Cachodisp2>()),
                      (id_disp = OR({collision<Dispcab>(), (id_disp = collision<Dispcab2>()),
                                     (id_disp = collision<Cachodisp3>()), (id_disp = collision<Cachodisp4>()),
                                     (id_disp = collision<Dispcab3>()), (id_disp = collision<Dispcab4>())}))})));
    if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                 OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
        signal(p1_disparos[1], s_kill);
        p1_disparos[1] = 0;
        signal(p1_disparos[2], s_kill);
        p1_disparos[2] = 0;
        if (players == 1 || players == 3) {
            p1_bonus += 500;
            p1_puntos += 1000;
        }
        p1_bolas++;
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
            p1_bonus += 500;
            p1_puntos += 1000;
        }
        p1_bolas++;
    }
    if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                 OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
        signal(p2_disparos[1], s_kill);
        p2_disparos[1] = 0;
        signal(p2_disparos[2], s_kill);
        p2_disparos[2] = 0;
        if (players == 2 || players == 3) {
            p2_bonus += 500;
            p2_puntos += 1000;
        }
        p2_bolas++;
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
            p2_bonus += 500;
            p2_puntos += 1000;
        }
        p2_bolas++;
    }
    spawn<Fmars_explosion>(x, y);
    bolas--;
    fmars_bichos--;
}

fx::Task Fmars_explosion::run() {
    z = P(father).z + 1;
    spawn<Suena>(s15);
    size = 120;
    file = P(father).file;
    for (alto = 0; alto < 12; alto++) {
        while (ready == 0) co_await frame();
        graph = 300 + alto;
        co_await frame();
    }
}

fx::Task Fmars_lanzabola::run() {
    alto = rand(1, 4);
    x = P(father).x;
    y = P(father).y + 20;
    if (alto == 1) {
        graph = 701;
    } else if (alto == 2) {
        graph = 711;
    } else if (alto == 3) {
        graph = 801;
        size = 30;
    } else if (alto == 4) {
        graph = 717;
    }
    alpha = 180;
    while (!collision<Grafico>()) {
        while (ready == 0) co_await frame();
        y += 4;
        angle += 20000;
        if (collision<Muneco1>()) p1_muere = 1;
        if (collision<Muneco2>()) p1_muere = 2;  // (original) debería ser p2_muere=1
        co_await frame();
    }
    if (alto == 1) {
        spawn<Bola>(x, y, 1, rand(0, 1));
    } else if (alto == 2) {
        spawn<Bola>(x, y, 6, rand(0, 1));
    } else if (alto == 3) {
        spawn<Bola>(x, y, 10, rand(0, 1));
    } else if (alto == 4) {
        spawn<Bola>(x, y, 13, rand(0, 1));
    }
}
