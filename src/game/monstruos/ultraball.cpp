// monstruos/ultraball.pr-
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

fx::Task Ultraball::run() {
    int lao = 0;
    int grav = 0;
    int grav_org = 0;
    int ancho_bola = 0;
    int altura_bola = 0;
    int id_disp = 0;
    //	parpadea=60;
    int toques = 50;
    int x_inc = 0;
    [[maybe_unused]] int id_song = 0;

    parpadea = 15;
    jefe = 1;
    ready = 0;
    fpg_jefe = load_fpg("fpg/monstruos/ultraball.fpg");
    spawn<Readyando>();
    file = fpg_jefe;
    x = 400;
    y = -10;
    alpha = 0;
    z = -10;
    graph = 701;
    size = 180 - (toques * 3);
    contaor = toques - 20;
    for (y = -10; y <= 40; y++) {
        alpha += 10;
        co_await frame();
    }
    grav_org = 120;
    ancho_bola = graphic_info(0, graph, g_wide);
    altura_bola = graphic_info(0, graph, g_height);
    vidajefefuera = 0;
    spawn<Vidajefe>();
    while (toques > 20) {
        if (ops.op_sombras == 1 && grav_org > 0) spawn<Sombra>(graph, x, y, flags, 1);
        while (ready == 0) {
            co_await frame();
        }
        flags = 0;
        if (toques != 0) x_inc = 3 - toques / 10;
        if (lao == 0) x += 3 + x_inc;
        if (lao == 1) x -= 3 + x_inc;
        if (x >= 800 - 18 - (ancho_bola / 2)) lao = 1;
        if (x <= (((ancho_bola) / 2)) + 18) lao = 0;
        if (y > (500 - (altura_bola / 2))) {
            grav = grav_org;
            toques += 2;
        }
        grav -= 5;
        y -= 3 + (grav / 20);
        if (parpadea == 15) {
            if (collision<Muneco1>()) p1_muere = 1;
            if (collision<Muneco2>()) p2_muere = 1;
        }
        if (x < 20) x = 20;
        if (x > 780) x = 780;
        if (y < 20) {
            y = 20;
            grav = -200;
        }
        angle += 3000;
        size = 180 - (toques * 3);
        grav_org = 200 - toques * 2;

        ancho_bola = (graphic_info(file, graph, g_wide) * size) / 100;
        altura_bola = (graphic_info(file, graph, g_height) * size) / 100;
        contaor = toques - 20;
        if (parpadea < 15) {
            parpadea++;
            flags = 4;
        } else {
            flags = 0;
        }
        co_await frame(velocidad / 5 + toques * 3);

        // (original) Los paréntesis hacen que el último id_disp= se quede con el OR
        // bit a bit de los seis últimos collision(), no con uno de ellos.
        if (odd(AND({parpadea == 15,
                     OR({(id_disp = collision<Cachodisp>()), (id_disp = collision<Cachodisp2>()),
                         (id_disp = OR({collision<Dispcab>(), (id_disp = collision<Dispcab2>()),
                                        (id_disp = collision<Cachodisp3>()), (id_disp = collision<Cachodisp4>()),
                                        (id_disp = collision<Dispcab3>()), (id_disp = collision<Dispcab4>())}))})}))) {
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
            toques--;
            parpadea = 0;
            grav += 200 - toques * 2;
        }
    }

    file = 0;
    for (toques = 0; toques <= 5; toques++) {
        for (graph = 706; graph <= 710; graph++) {
            size += 30;
            angle += 15000;
            co_await frame(400);
        }
        co_await frame();
    }
    spawn<Suena>(s2);
    contaor = 0;
    jefe = 0;
}
