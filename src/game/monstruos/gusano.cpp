// monstruos/gusano.pr-
// Jefe gusano por Carles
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

fx::Task Jefe_gusano::run() {
    int id_disp = 0;  // (original) nunca se asigna: signal(id_disp,...) no hace nada
    int id_fondo = 0;

    int id_partes[10 + 1] = {};  // identificadores de las partes
    int a = 0;                   // variable auxiliar
    int tiempo = 0;              // tiempo invulnerable
    int v = 0;                   // velocidad de movimiento
    int patron = 0;              // IA
    int n = 0;                   // variable axiliar
    int angulo = 0;              // angulo de destino

    contaor = 10;  // vida del jefe
    vidajefefuera = 0;
    ready = 0;
    x = 400;  // coordenadas iniciales
    y = 80;
    alpha = 128;
    fpg_jefe = load_fpg("fpg/monstruos/gusano.fpg");
    id_fondo = spawn<Pon_fondo>(load_image("fondos/monstruos/fantasma.jpg"));
    file = fpg_jefe;
    spawn<Vidajefe>();
    for (a = 1; a <= 10; a++) id_partes[a] = spawn<Cola_gusano>(a);  // crea la cola
    a = 10;
    graph = 1;
    angle = 270000;  // mira hacia abajo
    patron = 1;      // iniciamos la ia
    spawn<Readyando>();
    while (ready == 0) co_await frame();
    while (contaor > 0) {
        velocidad = 400;  // no se que es
        while (ready == 0 || reloj == 1) co_await frame();
        if (patron == 1) {  // quieto
            n++;
            if (n > 300) {
                patron = 2;
                angle = 270000;
                angulo = 359000;
            }
        }
        if (patron == 2) {  // se mueve en circulo
            x = 250 + get_distx(angulo, 150);
            y = 80 + get_disty(angulo, 150);
            angulo -= 1000 + 100 * v;
            angle = angulo - 90000;
            if (angulo < 180000) {
                x = 100;
                y = 80;
                angle = 315000;
                patron = 3;
                n = 0;
            }
        }
        if (patron == 3) {  // quieto
            n++;
            if (n > 300) {
                patron = 4;
                angle = 270000;
                angulo = 180000;
            }
        }
        if (patron == 4) {  // se mueve en circulo
            x = 400 + get_distx(angulo, 300);
            y = 80 + get_disty(angulo, 300);
            angulo += 1000 + 100 * v;
            angle = angulo + 90000;
            if (angulo > 358500 && angulo < 361000) {
                x = 700;
                y = 80;
                angle = 255000;
                patron = 5;
                n = 0;
            }
        }
        if (patron == 5) {  // quieto
            n++;
            if (n > 300) {
                patron = 6;
                angle = 270000;
                angulo = 359900;
            }
        }
        if (patron == 6) {  // se mueve en circulo
            x = 550 + get_distx(angulo, 150);
            y = 80 + get_disty(angulo, 150);
            angulo -= 1000 + 100 * v;
            angle = angulo - 90000;
            if (angulo < 180000) {
                x = 400;
                y = 80;
                angle = 270000;
                patron = 1;
                n = 0;
            }
        }
        if (angulo > 270000) {  // dispara cuando esta quieto hacia la derecha
            if (n == 50) spawn<Bola>(x + 10, y + 10, 1, 0);
            if (n == 75) spawn<Bola>(x + 10, y + 10, 1, 0);
            if (n == 100) spawn<Bola>(x + 10, y + 10, 1, 0);
            if (n == 125 && v > 2) spawn<Bola>(x + 10, y + 10, 1, 0);
            if (n == 150 && v > 5) spawn<Bola>(x + 10, y + 10, 1, 0);
            if (n == 175 && v > 8) spawn<Bola>(x + 10, y + 10, 1, 0);
        }
        if (angulo < 270000) {  // dispara cuando esta quieto hacia la izquierda
            if (n == 50) spawn<Bola>(x + 10, y + 10, 1, 1);
            if (n == 75) spawn<Bola>(x + 10, y + 10, 1, 1);
            if (n == 100) spawn<Bola>(x + 10, y + 10, 1, 1);
            if (n == 125 && v > 2) spawn<Bola>(x + 10, y + 10, 1, 1);
            if (n == 150 && v > 5) spawn<Bola>(x + 10, y + 10, 1, 1);
            if (n == 175 && v > 8) spawn<Bola>(x + 10, y + 10, 1, 1);
        }
        if (angulo == 270000) {  // dispara cuando esta quieto
            if (n == 50) spawn<Bola>(x + 10, y + 10, 1, 1);
            if (n == 75) spawn<Bola>(x + 10, y + 10, 1, 0);
            if (n == 100) spawn<Bola>(x + 10, y + 10, 1, 1);
            if (n == 125 && v > 2) spawn<Bola>(x + 10, y + 10, 1, 0);
            if (n == 150 && v > 5) spawn<Bola>(x + 10, y + 10, 1, 1);
            if (n == 175 && v > 8) spawn<Bola>(x + 10, y + 10, 1, 0);
        }

        // es inbulnerable cuando es transparente
        if (tiempo < 300) {
            alpha = 128;
            tiempo++;
        } else {
            alpha = 255;
        }

        // (original) Si varios impactos llegan en el mismo frame con la última
        // vida, `a` baja de 1 a 0 y a -1: id_partes[0] vale 0 (la cola empieza en
        // 1) e id_partes[-1] se sale del array (en Fénix leía la privada anterior).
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
                // quitamos vida, se hace invulnerable, se hace mas rapido, quitamos la cola y creamos una
                // bola(mediana) en su lugar y pasamosal siguiente
                contaor--;
                tiempo = 0;
                v++;
                spawn<Bola>(P(id_partes[a]).x, P(id_partes[a]).y, 7, 1);
                signal(id_partes[a], s_kill);
                a--;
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
                // quitamos vida, se hace invulnerable, se hace mas rapido, quitamos la cola y creamos una
                // bola(mediana) en su lugar y pasamosal siguiente
                contaor--;
                tiempo = 0;
                v++;
                spawn<Bola>(P(id_partes[a]).x, P(id_partes[a]).y, 7, 1);
                signal(id_partes[a], s_kill);
                a--;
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
                // quitamos vida, se hace invulnerable, se hace mas rapido, quitamos la cola y creamos una
                // bola(mediana) en su lugar y pasamosal siguiente
                contaor--;
                tiempo = 0;
                v++;
                spawn<Bola>(P(id_partes[a]).x, P(id_partes[a]).y, 7, 1);
                signal(id_partes[a], s_kill);
                a--;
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
                // quitamos vida, se hace invulnerable, se hace mas rapido, quitamos la cola y creamos una
                // bola(mediana) en su lugar y pasamosal siguiente
                contaor--;
                tiempo = 0;
                v++;
                spawn<Bola>(P(id_partes[a]).x, P(id_partes[a]).y, 7, 1);
                signal(id_partes[a], s_kill);
                a--;
            }
        }
        co_await frame();
    }
    graph = 0;
    spawn<Bola>(x, y, 1, 0);              // cuando no tiene mas vida muere y aparece una bola (mediana)
    while (bolas > 0) co_await frame();  // espera hasta que no hayan bolas y sale
    jefe = 0;
    vidajefefuera = 1;
    signal(id_fondo, s_kill);
    if (modo_juego == 1) spawn<Fondos_panic>();
    if (modo_juego == 2) spawn<Fondos_tour>();
}

fx::Task Cola_gusano::run() {
    int id_disp = 0;  // (original) nunca se asigna: signal(id_disp,...) no hace nada

    int espera = 0;  // distancia entre los modulos de la cola
    int v = 0;       // velocidad de movimiento
    int patron = 0;  // IA
    int n = 0;       // variable auxiliar
    int angulo = 0;  // angulo de destino

    x = 400;  // coordenadas iniciales
    y = 80;
    z = P(father).z + a;
    file = fpg_jefe;
    graph = 2;
    angle = 270000;  // mira hacia abajo
    patron = 0;      // iniciamos la ia
    while (ready == 0) co_await frame();
    while (contaor > 0) {
        while (espera < a * 10) {
            espera++;
            patron = 0;  // deja espacio entre las partes
            while (ready == 0 || reloj == 1) co_await frame();
            if (espera == a * 10) patron = 1;
            co_await frame();
        }

        while (ready == 0 || reloj == 1) co_await frame();
        if (patron == 1) {  // quieto
            n++;
            if (n > 300) {
                patron = 2;
                angle = 270000;
                angulo = 359000;
            }
        }
        if (patron == 2) {  // se mueve en circulo
            x = 250 + get_distx(angulo, 150);
            y = 80 + get_disty(angulo, 150);
            angulo -= 1000 + 100 * v;
            angle = angulo - 90000;
            if (angulo < 180000) {
                x = 100;
                y = 80;
                angle = 315000;
                patron = 3;
                n = 0;
            }
        }
        if (patron == 3) {  // quieto
            n++;
            if (n > 300) {
                patron = 4;
                angle = 270000;
                angulo = 180000;
            }
        }
        if (patron == 4) {  // se mueve en circulo
            x = 400 + get_distx(angulo, 300);
            y = 80 + get_disty(angulo, 300);
            angulo += 1000 + 100 * v;
            angle = angulo + 90000;
            if (angulo > 358500 && angulo < 361000) {
                x = 700;
                y = 80;
                angle = 255000;
                patron = 5;
                n = 0;
            }
        }
        if (patron == 5) {  // quieto
            n++;
            if (n > 300) {
                patron = 6;
                angle = 270000;
                angulo = 359900;
            }
        }
        if (patron == 6) {  // se mueve en circulo
            x = 550 + get_distx(angulo, 150);
            y = 80 + get_disty(angulo, 150);
            angulo -= 1000 + 100 * v;
            angle = angulo - 90000;
            if (angulo < 180000) {
                x = 400;
                y = 80;
                angle = 270000;
                patron = 1;
                n = 0;
            }
        }

        // velocidad de monimiento

        if (contaor == 1) v = 9;
        if (contaor == 2) v = 8;
        if (contaor == 3) v = 7;
        if (contaor == 4) v = 6;
        if (contaor == 5) v = 5;
        if (contaor == 6) v = 4;
        if (contaor == 7) v = 3;
        if (contaor == 8) v = 2;
        if (contaor == 9) v = 1;
        if (contaor == 10) v = 0;

        // colisones no dan puntos

        if (odd(AND({OR({collision<Cachodisp>(), collision<Dispcab>()}),
                     OR({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
            signal(p1_disparos[1], s_kill);
            p1_disparos[1] = 0;
            signal(p1_disparos[2], s_kill);
            p1_disparos[2] = 0;
            if (players == 1 || players == 3) {
            }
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
            }
        }
        if (odd(AND({OR({collision<Cachodisp3>(), collision<Dispcab3>()}),
                     OR({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
            signal(p2_disparos[1], s_kill);
            p2_disparos[1] = 0;
            signal(p2_disparos[2], s_kill);
            p2_disparos[2] = 0;
            if (players == 2 || players == 3) {
            }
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
            }
        }

        co_await frame();
    }
    vidajefefuera = 1;
}
