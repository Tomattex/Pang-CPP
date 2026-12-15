// PiX Pang 2.0: pixpang.prg, lines 259-1156 (info, the two players and their
// shots).
#include "game/game.hpp"

// pixpang.prg:259
fx::Task Info::run() {
    write(0, 0, 0, 0, textos[46]);
    write(0, 0, 10, 0, textos[47]);
    write(0, 0, 10, 0, textos[48]);  // (original) misma línea que textos[47]
    write(0, 0, 20, 0, textos[49]);
    write(0, 0, 30, 0, textos[50]);
    write(0, 0, 40, 0, textos[51]);
    write(0, 0, 50, 0, textos[52]);
    while (!key(_esc)) {
        co_await frame();
    }
}

// pixpang.prg:273
fx::Task Muneco1::run() {
    int anim = 0;
    int grav = 0;
    [[maybe_unused]] int if_id_disp = 0;
    [[maybe_unused]] int hexo = 0;
    [[maybe_unused]] int id_colisionado = 0;
    int toca = 0;
    int escaleras = 0;
    int subiendo = 0;
    int parpadeas = 120;
    int pulsando_control = 0;
    int controller = 0;
    int cont_1 = 0;
    int y_statico = 0;
    int l = 0;
    int snd_muere = 0;
    int inercia = 0;
    int saltando = 0;

    // (arreglo) ¿Toca algún bloque? / ¿Le cierra el paso hacia `lado` (1 derecha,
    // -1 izquierda)? Frena un bloque que esté adelante y con el centro más arriba
    // que el suyo: el primero que toca (la regla de la 2.0, con la que se suben las
    // escaleras de bloques) o una pared que baja hasta sus pies, aunque el primero
    // sea la plataforma donde está parado. Recorren todos los bloques que toca, así
    // el próximo collision() empieza de nuevo.
    const auto toca_bloque = [&] {
        int hay = 0;
        while (collision<Bloques>()) hay = 1;
        return hay;
    };
    const auto pared = [&](int lado) {
        int hay = 0, primero = 1;
        while (int b = collision<Bloques>()) {
            if (P(b).y < y && (P(b).x - x) * lado > 0 &&
                (primero || P(b).y + P(b).alto / 2 >= y + alto / 2 - 20)) hay = 1;
            primero = 0;
        }
        return hay;
    };
    // (arreglo) El bloque sobre el que se para: de los que toca con el centro más
    // abajo que el suyo, el que tiene el borde de arriba más alto; si no hay, el
    // primero (como la 2.0). Con el +1 de la 2.1 sigue tocando el escalón de abajo,
    // que es el primero, y sin esto no subía al siguiente. Deja el recorrido en el
    // primer bloque, como el collision() de la 2.0, para el que viene después.
    const auto suelo = [&] {
        int primero = 0, mejor = 0;
        while (int b = collision<Bloques>()) {
            if (!primero) primero = b;
            if (P(b).y >= y && (!mejor || P(b).y - P(b).alto / 2 < P(mejor).y - P(mejor).alto / 2)) mejor = b;
        }
        collision<Bloques>();
        return mejor ? mejor : primero;
    };

    if (p1_vidas < 0) co_return;
    botones.p1[0] = 0; botones.p1[1] = 0; botones.p1[2] = 0; botones.p1[3] = 0; botones.p1[4] = 0;
    controller = spawn<Controlador_player1>();
    if (classic == 0) file = file_muneco1;
    x = 370;
    graph = 501;
    alto = graphic_info(file, graph, g_height);
    y_statico = 500 - (alto / 2);
    y = y_statico;
    z = 0;
    co_await frame();
    for (;;) {
        ancho = graphic_info(file, graph, g_wide);
        alto = graphic_info(file, graph, g_height);
        if (cheto_borracho == 1) {
            if (rand(0, 2338) == 1) p1_muere = 1;
        }
        while (ready == 0 && ganando == 0 && p1_muere == 0) {
            graph = 501;
            co_await frame();
        }
        while (ganando == 1) {
            graph = 507;
            co_await frame();
        }
        if (!collision<Escaleras>()) {
            if ((toca = suelo())) {  // (arreglo) era collision(Type bloques)
                if (P(toca).y < y) {
                    grav++;
                    cont_1 = grav;
                    while (cont_1 > 0 && P(toca).y < y) {
                        y += 1;
                        cont_1--;
                    }
                } else {
                    // (arreglo, como la 2.1) +1: queda apoyado tocando el bloque. En la
                    // 2.0 quedaba 1 px arriba, caía y volvía a subir: temblaba.
                    y = P(toca).y - (P(toca).alto / 2) - (alto / 2) + 1;
                    if (saltando == 1) saltando = 0;
                    grav = 0;
                }
            } else {
                grav++;
                cont_1 = grav;
                while (cont_1 > 0) {
                    y += 1;
                    cont_1--;
                }
                while (cont_1 < 0) {
                    y -= 1;
                    cont_1++;
                }
            }
        } else {
            if (y > y_statico) y = y_statico;
            if (saltando == 1) saltando = 0;
            grav = 0;
        }
        if (!collision<Bloques>() && !key(_up)) {
            subiendo = 0;
        }
        if (y > y_statico) {
            if (saltando == 1) saltando = 0;
            y = y_statico;
            grav = 0;
        }
        if (saltando == 1) angle += 15000;
        else angle = 0;
        if (botones.p1[5] == 1 && saltando == 0 && cheto_salto == 1) {
            saltando = 1;
            grav = -20;
        }
        // (arreglo, como la 2.1) un solo collision(). La 2.0 hacía dos seguidas y la
        // segunda devolvía la siguiente escalera que tocaba: hacían falta dos tramos,
        // así que arriba de todo no se podía volver a bajar.
        if ((escaleras = collision<Escaleras>())) {
            if (P(escaleras).graph != 429) subiendo = 0;
            if (P(escaleras).graph == 429 && botones.p1[2] == 1 && botones.p1[0] == 0 && botones.p1[1] == 0) {
                x = P(escaleras).x;
                subiendo = 1; y -= 4;
                if (anim < 11) {
                    anim++;
                } else {
                    anim = 0;
                }
                if (graph < 510 || graph > 513) graph = 510;
                if (graph < 513 && anim > 10) {
                    graph++;
                }
                if (graph == 513) {
                    graph = 510;
                }
            }
            if (P(escaleras).graph == 429 && botones.p1[3] == 1 && botones.p1[0] == 0 && botones.p1[1] == 0) {
                x = P(escaleras).x;
                subiendo = 1; y += 4;
                if (anim < 11) {
                    anim++;
                } else {
                    anim = 0;
                }
                if (graph < 513 && anim > 10) {
                    graph++;
                }
                if (graph < 510 || graph > 513) graph = 510;
                if (graph == 513) {
                    graph = 510;
                }
            }
        } else {
            if (botones.p1[2] == 1 || botones.p1[3] == 1) {
                graph = 501;
            }
        }
        if (botones.p1[1] == 1 && (botones.p1[2] == 0 && botones.p1[3] == 0)) {
            if (graph == 501 || graph == 506 || graph > 510) {
                graph = 502;
            }
            if (x < 755) {
                if (collision<Col_hielo>()) {
                    inercia++;
                    if (inercia > 4 || inercia < -4) x += inercia / 5;
                }
                // (arreglo) la 2.0 miraba solo el primer bloque que tocaba, y antes de
                // moverse: parado en una plataforma, una pared encima de ella no lo
                // frenaba, y contra cualquier pared se metía 4 px. Ahora mira después
                // del paso y también las paredes (ver pared()).
                if (!toca_bloque()) subiendo = 0;
                x += 4;
                if (pared(1)) x -= 4;
            }
            if (anim < 11) {
                anim++;
            } else {
                anim = 0;
            }
            if (graph < 506 && anim > 10) {
                graph++;
            }
            if (graph == 506) {
                graph = 502;
            }
            flags = 0;
        }
        if (botones.p1[0] == 1 && (botones.p1[2] == 0 && botones.p1[3] == 0)) {
            if (graph == 501 || graph == 506 || graph > 510) {
                graph = 502;
            }
            if (x > 45) {
                if (collision<Col_hielo>()) {
                    inercia--;
                    if (inercia > 4 || inercia < -4) x += inercia / 5;
                }
                // (arreglo) como hacia la derecha.
                if (!toca_bloque()) subiendo = 0;
                x -= 4;
                if (pared(-1)) x += 4;
            }
            if (anim < 11) {
                anim++;
            } else {
                anim = 0;
            }
            if (graph < 506 && anim > 10) {
                graph++;
            }
            if (graph == 506) {
                graph = 502;
            }
            flags = 1;
        }
        if (botones.p1[4] == 0) pulsando_control = 0;
        if (pulsando_control == 0 && botones.p1[4] == 1 &&
            ((p1_arma == 1 && p1_disparos[1] < 1) || (p1_arma == 2 && (p1_disparos[1] < 1 || p1_disparos[2] < 1)) ||
             (p1_arma == 3 && p1_disparos[1] < 1) || (p1_arma == 4 && (p1_disparos[1] < 1 || p1_disparos[2] < 1)))) {
            graph = 506;
            angle = 0;
            if (parpadeas < 120) flags += 4;
            co_await frame();
            if (parpadeas < 120) {
                parpadeas++;
                flags -= 4;
            }
            if (parpadeas < 120) flags += 4;
            co_await frame();
            if (parpadeas < 120) {
                parpadeas++;
                flags -= 4;
            }
            if (parpadeas < 120) flags += 4;
            co_await frame();
            if (parpadeas < 120) {
                parpadeas++;
                flags -= 4;
            }
            if (cheto_borracho == 1) co_await frame(rand(100, 1000));
            pulsando_control = 1;
            // If(flags==1) If(p1_disparos[1]>0) If(p1_disparos[2]<1) p1_disparos[2]=dispcab2(p1_arma,x-3,y,2); End End If(p1_disparos[1]<1) p1_disparos[1]=dispcab(p1_arma,x-3,y,1); End End
            // If(flags==0) If(p1_disparos[1]>0) If(p1_disparos[2]<1) p1_disparos[2]=dispcab2(p1_arma,x+5,y,2); End End If(p1_disparos[1]<1) p1_disparos[1]=dispcab(p1_arma,x+5,y,1); End End

            if (flags == 1) {
                if (p1_disparos[1] > 0) {
                    if (p1_disparos[2] < 1) p1_disparos[2] = spawn<Dispcab2>(p1_arma, x - 3, y, 2);
                }
                if (p1_disparos[1] < 1) p1_disparos[1] = spawn<Dispcab>(p1_arma, x - 3, y, 1);
            }
            if (flags == 0) {
                if (p1_disparos[1] > 0) {
                    if (p1_disparos[2] < 1) p1_disparos[2] = spawn<Dispcab2>(p1_arma, x + 5, y, 2);
                }
                if (p1_disparos[1] < 1) p1_disparos[1] = spawn<Dispcab>(p1_arma, x + 5, y, 1);
            }
        }
        if (!collision<Col_hielo>() && inercia != 0) inercia = 0;
        if (botones.p1[0] == 0 && botones.p1[1] == 0 && botones.p1[2] == 0 && botones.p1[3] == 0) {
            graph = 501;
            if (inercia > 4 || inercia < -4) x += inercia / 3;
            if (subiendo == 1) graph = 511;
            else anim = 0;
        }
        if (botones.p1[1] == 1 && botones.p1[0] == 1) {
            graph = 501;
            if (inercia > 4 || inercia < -4) x += inercia / 3;
            if (subiendo == 1) graph = 511;
            else anim = 0;
        }
        if (p1_muere == 1) {
            if (p1_proteccion == 1) {
                p1_proteccion = 0;
                // suena(s12);
                l = (x * 255) / 800;
                snd_muere = play_wav(s12, 0);
                set_panning(snd_muere, 255 - l, l);
                parpadeas = 0;
            } else {
                if (parpadeas == 120) {
                    if ((cheto_diox == 1 || cheto_borracho == 1) && ((segundos > 0 && modo_juego == 2) || modo_juego == 1)) {
                        ready = 0;
                        spawn<Parpadeo>();
                        spawn<Suena>(s4);
                        grav = rand(50, 250);
                        while (y < 464) {
                            if (ops.op_sombras == 1) spawn<Sombra>(graph, x, y, flags, 1);
                            if (flags == 0) x += 12;
                            if (flags == 1) x -= 12;
                            if (x >= 755) flags = 1;
                            if (x <= 45) flags = 0;
                            if (grav > 0) graph = 508;
                            if (grav < 0) graph = 509;
                            grav -= 5;
                            y -= grav / 10;
                            l = (x * 255) / 800;
                            // (original) snd_muere es el canal de la última protección perdida (o 0)
                            set_panning(snd_muere, 255 - l, l);
                            co_await frame();
                        }
                        y = y_statico;
                        ready = 1;
                        grav = 0;
                        spawn<Itemreloj>(3);
                        p1_muere = 0;
                    } else {
                        break;
                    }
                } else {
                    p1_muere = 0;
                }
            }
        }
        hexo = 0;
        if (parpadeas < 120) flags += 4;
        if (x > 755) x = 755;
        if (x < 45) x = 45;
        if (cheto_epilepsia == 0) {
            co_await frame();
        } else {
            co_await frame(50);
            if (ops.op_sombras == 1) spawn<Sombra>(graph, x, y, flags, 1);
        }
        if (parpadeas < 120) {
            parpadeas++;
            flags -= 4;
        }
    }
    ready = 0;
    vidap1fuera = 1;
    spawn<Parpadeo>();
    timer[2] = 0;
    while (timer[2] < 50) co_await frame();
    spawn<Suena>(s4);
    grav = rand(50, 250);
    while (y < 480) {
        if (ops.op_sombras == 1) spawn<Sombra>(graph, x, y, flags, 1);
        if (flags == 0) x += 12;
        if (flags == 1) x -= 12;
        if (x >= 755) flags = 1;
        if (x <= 45) flags = 0;
        if (grav > 0) graph = 508;
        if (grav < 0) graph = 509;
        grav -= 5;
        y -= grav / 10;
        co_await frame();
    }
    spawn<Suena>(s5);
    p1_vidas--;
    p1_muere = 3;
    say("cacona");
    if (players == 3 && p2_muere == 0) {
        ready = 1;
        spawn<Itemreloj>(3);
    }
    signal(controller, s_kill_tree);
}

// pixpang.prg:548
fx::Task Muneco2::run() {
    int anim = 0;
    int grav = 0;
    [[maybe_unused]] int if_id_disp = 0;
    [[maybe_unused]] int hexo = 0;
    [[maybe_unused]] int id_colisionado = 0;
    int toca = 0;
    int escaleras = 0;
    int subiendo = 0;
    int parpadeas = 120;
    int pulsando_control = 0;
    int controller = 0;
    int cont_1 = 0;
    int y_statico = 0;
    int saltando = 0;
    int l = 0;
    int snd_muere = 0;
    int inercia = 0;

    // (arreglo) como en muneco1().
    const auto toca_bloque = [&] {
        int hay = 0;
        while (collision<Bloques>()) hay = 1;
        return hay;
    };
    const auto pared = [&](int lado) {
        int hay = 0, primero = 1;
        while (int b = collision<Bloques>()) {
            if (P(b).y < y && (P(b).x - x) * lado > 0 &&
                (primero || P(b).y + P(b).alto / 2 >= y + alto / 2 - 20)) hay = 1;
            primero = 0;
        }
        return hay;
    };
    const auto suelo = [&] {
        int primero = 0, mejor = 0;
        while (int b = collision<Bloques>()) {
            if (!primero) primero = b;
            if (P(b).y >= y && (!mejor || P(b).y - P(b).alto / 2 < P(mejor).y - P(mejor).alto / 2)) mejor = b;
        }
        collision<Bloques>();
        return mejor ? mejor : primero;
    };

    if (p2_vidas < 0) co_return;
    botones.p2[0] = 0; botones.p2[1] = 0; botones.p2[2] = 0; botones.p2[3] = 0; botones.p2[4] = 0;
    controller = spawn<Controlador_player2>();
    if (classic == 0) file = file_muneco2;
    graph = 551;
    x = 430;
    alto = graphic_info(file, graph, g_height);
    y_statico = 500 - (alto / 2);
    y = y_statico;
    z = 1;
    for (;;) {
        while (ready == 0 && ganando == 0 && p2_muere == 0) {
            graph = 551;
            co_await frame();
        }
        while (ganando == 1) {
            graph = 557;
            co_await frame();
        }
        if (!collision<Escaleras>()) {
            if ((toca = suelo())) {  // (arreglo) era collision(Type bloques)
                if (P(toca).y < y) {
                    grav++;
                    cont_1 = grav;
                    while (cont_1 > 0 && P(toca).y < y) {
                        y += 1;
                        cont_1--;
                    }
                } else {
                    y = P(toca).y - (P(toca).alto / 2) - (alto / 2) + 1;  // (arreglo, como la 2.1)
                    if (saltando == 1) saltando = 0;
                    grav = 0;
                }
            } else {
                grav++;
                cont_1 = grav;
                while (cont_1 > 0) {
                    y += 1;
                    cont_1--;
                }
                while (cont_1 < 0) {
                    y -= 1;
                    cont_1++;
                }
            }
        } else {
            if (y > y_statico) y = y_statico;
            if (saltando == 1) saltando = 0;
            grav = 0;
        }
        if (!collision<Bloques>() && !key(_up)) {
            subiendo = 0;
        }
        if (y > y_statico) {
            if (saltando == 1) saltando = 0;
            y = y_statico;
            grav = 0;
        }
        if (saltando == 1) angle += 15000;
        else angle = 0;
        if (botones.p2[5] == 1 && saltando == 0 && cheto_salto == 1) {
            saltando = 1;
            grav = -20;
        }
        // (arreglo, como la 2.1) un solo collision(), como en muneco1().
        if ((escaleras = collision<Escaleras>())) {
            if (P(escaleras).graph != 429) subiendo = 0;
            if (P(escaleras).graph == 429 && botones.p2[2] == 1 && botones.p2[0] == 0 && botones.p2[1] == 0) {
                x = P(escaleras).x;
                subiendo = 1; y -= 4;
                if (anim < 11) {
                    anim++;
                } else {
                    anim = 0;
                }
                if (graph < 560 || graph > 563) graph = 560;
                if (graph < 562 && anim > 10) {
                    graph++;
                }
                if (graph == 563) {
                    graph = 560;
                }
            }
            if (P(escaleras).graph == 429 && botones.p2[3] == 1 && botones.p2[0] == 0 && botones.p2[1] == 0) {
                x = P(escaleras).x;
                subiendo = 1; y += 4;
                if (anim < 11) {
                    anim++;
                } else {
                    anim = 0;
                }
                if (graph < 560 || graph > 563) graph = 560;
                if (graph < 562 && anim > 10) {
                    graph++;
                }
                if (graph == 563) {
                    graph = 560;
                }
            }
        } else {
            if (botones.p2[2] == 1 || botones.p2[3] == 1) {
                graph = 551;
            }
        }
        if (botones.p2[1] == 1 && (botones.p2[2] == 0 && botones.p2[3] == 0)) {
            if (graph == 551 || graph == 556 || graph > 560) {
                graph = 552;
            }
            if (x < 755) {
                if (collision<Col_hielo>()) {
                    inercia++;
                    if (inercia > 4 || inercia < -4) x += inercia / 5;
                }
                // (arreglo) como en muneco1().
                if (!toca_bloque()) subiendo = 0;
                x += 4;
                if (pared(1)) x -= 4;
            }
            if (anim < 11) {
                anim++;
            } else {
                anim = 0;
            }
            if (graph < 556 && anim > 10) {
                graph++;
            }
            if (graph == 556) {
                graph = 552;
            }
            flags = 0;
        }
        if (botones.p2[0] == 1 && (botones.p2[2] == 0 && botones.p2[3] == 0)) {
            if (graph == 551 || graph == 556 || graph > 560) {
                graph = 552;
            }
            if (x > 45) {
                if (collision<Col_hielo>()) {
                    inercia--;
                    if (inercia > 4 || inercia < -4) x += inercia / 5;
                }
                // (arreglo) como en muneco1().
                if (!toca_bloque()) subiendo = 0;
                x -= 4;
                if (pared(-1)) x += 4;
            }
            if (anim < 11) {
                anim++;
            } else {
                anim = 0;
            }
            if (graph < 556 && anim > 10) {
                graph++;
            }
            if (graph == 556) {
                graph = 552;
            }
            flags = 1;
        }
        if (botones.p2[4] == 0) pulsando_control = 0;
        if (pulsando_control == 0 && botones.p2[4] == 1 &&
            ((p2_arma == 1 && p2_disparos[1] < 1) || (p2_arma == 2 && (p2_disparos[1] < 1 || p2_disparos[2] < 1)) ||
             (p2_arma == 3 && p2_disparos[1] < 1) || (p2_arma == 4 && (p2_disparos[1] < 1 || p2_disparos[2] < 1)))) {
            graph = 556;
            co_await frame(300);
            pulsando_control = 1;
            if (flags == 1) {
                if (p2_disparos[1] > 0) {
                    if (p2_disparos[2] < 1) p2_disparos[2] = spawn<Dispcab4>(p2_arma, x - 3, y, 2);
                }
                if (p2_disparos[1] < 1) p2_disparos[1] = spawn<Dispcab3>(p2_arma, x - 3, y, 1);
            }
            if (flags == 0) {
                if (p2_disparos[1] > 0) {
                    if (p2_disparos[2] < 1) p2_disparos[2] = spawn<Dispcab4>(p2_arma, x + 5, y, 2);
                }
                if (p2_disparos[1] < 1) p2_disparos[1] = spawn<Dispcab3>(p2_arma, x + 5, y, 1);
            }
        }
        if (!collision<Col_hielo>() && inercia != 0) inercia = 0;
        if (botones.p2[0] == 0 && botones.p2[1] == 0 && botones.p2[2] == 0 && botones.p2[3] == 0) {
            graph = 551;
            if (inercia > 4 || inercia < -4) x += inercia / 3;
            if (subiendo == 1) graph = 551;
            anim = 0;
        }
        if (botones.p2[1] == 1 && botones.p2[0] == 1) {
            graph = 551;
            if (inercia > 4 || inercia < -4) x += inercia / 3;
            if (subiendo == 1) graph = 551;
            anim = 0;
        }
        if (p2_muere == 1) {
            if (p2_proteccion == 1) {
                p2_proteccion = 0;
                parpadeas = 0;
                // suena(s12);
                l = (x * 255) / 800;
                snd_muere = play_wav(s12, 0);
                set_panning(snd_muere, 255 - l, l);
            } else {
                if (parpadeas == 120) {
                    if (cheto_diox == 1 && segundos > 0) {
                        ready = 0;
                        spawn<Parpadeo>();
                        spawn<Suena>(s4);
                        grav = rand(50, 250);
                        while (y < 464) {
                            if (ops.op_sombras == 1) spawn<Sombra>(graph, x, y, flags, 1);
                            if (flags == 0) x += 12;
                            if (flags == 1) x -= 12;
                            if (x >= 755) flags = 1;
                            if (x <= 45) flags = 0;
                            if (grav > 0) graph = 558;
                            if (grav < 0) graph = 559;
                            grav -= 5;
                            y -= grav / 10;
                            l = (x * 255) / 800;
                            // (original) snd_muere es el canal de la última protección perdida (o 0)
                            set_panning(snd_muere, 255 - l, l);
                            co_await frame();
                        }
                        y = 462;
                        ready = 1;
                        grav = 0;
                        spawn<Itemreloj>(3);
                        p2_muere = 0;
                    } else {
                        break;
                    }
                } else {
                    p2_muere = 0;
                }
            }
        }
        hexo = 0;
        if (parpadeas < 120) flags += 4;
        if (x > 755) x = 755;
        if (x < 45) x = 45;
        if (cheto_epilepsia == 0) {
            co_await frame();
        } else {
            co_await frame(50);
            if (ops.op_sombras == 1) spawn<Sombra>(graph, x, y, flags, 1);
        }
        if (parpadeas < 120) {
            parpadeas++;
            flags -= 4;
        }
    }
    ready = 0;
    vidap2fuera = 1;
    spawn<Parpadeo>();
    timer[2] = 0;
    while (timer[2] < 50) co_await frame();
    spawn<Suena>(s4);
    grav = rand(50, 250);
    while (y < 480) {
        if (ops.op_sombras == 1) spawn<Sombra>(graph, x, y, flags, 1);
        if (flags == 0) x += 12;
        if (flags == 1) x -= 12;
        if (x >= 755) flags = 1;
        if (x <= 45) flags = 0;
        if (grav > 0) graph = 558;
        if (grav < 0) graph = 559;
        grav -= 5;
        y -= grav / 10;
        co_await frame();
    }
    spawn<Suena>(s5);
    p2_vidas--;
    p2_muere = 3;
    if (players == 3 && p1_muere == 0) {
        ready = 1;
        spawn<Itemreloj>(3);
    }
    signal(controller, s_kill_tree); raton = 0;
}

// pixpang.prg:812
// (original) mira p1_arma, no el parámetro arma.
fx::Task Dispcab::run() {
    int cachos = 0;
    int cachos_y = 0;
    int y_keko = 0;
    int disparo = 0;
    int metralleta_x = 0;
    int graphcacho = 0;
    [[maybe_unused]] int distancia = 0;
    int cont_ganxo = 0;
    [[maybe_unused]] int toca = 0;

    disparo = num_disp;
    z = 2;
    y_keko = y + (graphic_info(P(father).file, P(father).graph, g_height) / 2);
    y = y_keko - graphic_info(P(father).file, P(father).graph, g_height);
    graph = 601;
    define_region(2, 1, 1, 800, y_keko);
    if (p1_arma == 1) {
        spawn<Suena>(s1);
        while (!collision<Grafico>()) {
            if (ready == 1) {
                y -= 5;
                if (animglobal <= 15) graphcacho = 602;
                if (animglobal <= 30 && animglobal > 15) graphcacho = 603;
                if (animglobal < 45 && animglobal > 30) graphcacho = 607;
                if (animglobal >= 45) graphcacho = 603;
                if (y < 0) break;
            }
            cachos = ((y_keko - y) + 39) / 39;
            while (cachos > 0) {
                cachos_y = y + 39 * (cachos + 1);
                spawn<Cachodisp>(x, cachos_y - 50, graphcacho);
                cachos--;
            }
            co_await frame();
        }
    }
    if (p1_arma == 2) {
        spawn<Suena>(s1);
        while (!collision<Grafico>() && y > 0) {
            if (ready == 1) {
                y -= 5;
                if (animglobal <= 15) graphcacho = 602;
                if (animglobal <= 30 && animglobal > 15) graphcacho = 603;
                if (animglobal < 45 && animglobal > 30) graphcacho = 607;
                if (animglobal >= 45) graphcacho = 603;
                if (y < 0) break;
            }
            cachos = ((y_keko - y) + 39) / 39;
            while (cachos > 0) {
                cachos_y = y + 39 * (cachos + 1);
                if (disparo == 1) spawn<Cachodisp>(x, cachos_y - 50, graphcacho);
                if (disparo == 2) spawn<Cachodisp2>(x, cachos_y - 50, graphcacho);
                cachos--;
            }
            co_await frame();
        }
    }
    if (p1_arma == 3) {
        spawn<Suena>(s1);
        // Sin cortocircuito: en Fénix las dos collision() se evalúan siempre.
        while (!collision<Grafico>() & (!collision<Bloques>() & (y > 0))) {
            if (ready == 1) {
                y -= 5;
                if (y < 0) break;
            }
            cachos = (y_keko - y) / 5;
            while (cachos > 0) {
                cachos_y = y + 5 * (cachos + 1);
                spawn<Cachodisp>(x, cachos_y - 5, graphcacho);
                cachos--;
            }
            graphcacho = 608;
            co_await frame();
        }
        spawn<Suena>(s7);
        while (cont_ganxo < 3 * efepeese) {
            if (ready == 1) {
                if (botones.p1[4] == 0) cont_ganxo++;
                else cont_ganxo += 3;
            }
            graph = 609;
            cachos = (y_keko - y) / 5;
            while (cachos > 0) {
                cachos_y = y + 5 * (cachos + 1);
                spawn<Cachodisp>(x, cachos_y - 5, graphcacho);
                cachos--;
            }
            if (cont_ganxo < 2 * efepeese) {
                graphcacho = 608;
            } else {
                graph = 611;
                graphcacho = 610;
            }
            if (y < 0) break;
            co_await frame();
        }
    }
    if (p1_arma == 4) {
        graph = borrar;
        y += 50;
        while (y > 18) {
            if (ready == 1) {
                y -= 10;
                metralleta_x += 2;
            }
            cachos_y = y;
            spawn<Cachodisp>(x - (metralleta_x), cachos_y - 43, 604);
            spawn<Cachodisp>(x - (metralleta_x / 2), cachos_y - 43, 605);
            spawn<Cachodisp>(x + (metralleta_x / 2), cachos_y - 43, 605);
            spawn<Cachodisp>(x + (metralleta_x), cachos_y - 43, 606);
            co_await frame();
        }
    }
    p1_disparos[1] = 0;
}

// pixpang.prg:919
fx::Task Dispcab2::run() {
    int cachos = 0;
    int cachos_y = 0;
    int y_keko = 0;
    int disparo = 0;
    int metralleta_x = 0;
    int graphcacho = 0;

    disparo = num_disp;
    z = 2;
    y_keko = y + (graphic_info(P(father).file, P(father).graph, g_height) / 2);
    y = y_keko - graphic_info(P(father).file, P(father).graph, g_height);
    define_region(3, 1, 1, 800, y_keko);
    graph = 601;
    if (p1_arma == 2) {
        spawn<Suena>(s1);
        while (!collision<Grafico>() && y > 0) {
            if (ready == 1) {
                y -= 5;
                if (animglobal <= 15) graphcacho = 602;
                if (animglobal <= 30 && animglobal > 15) graphcacho = 603;
                if (animglobal < 45 && animglobal > 30) graphcacho = 607;
                if (animglobal >= 45) graphcacho = 603;
                if (y < 0) break;
            }
            cachos = ((y_keko - y) + 39) / 39;
            while (cachos > 0) {
                cachos_y = y + 39 * (cachos + 1);
                if (disparo == 1) spawn<Cachodisp>(x, cachos_y - 50, graphcacho);
                if (disparo == 2) spawn<Cachodisp2>(x, cachos_y - 50, graphcacho);
                cachos--;
            }
            co_await frame();
        }
    }
    if (p1_arma == 4) {
        graph = borrar;
        y += 50;
        while (y > 18) {
            if (ready == 1) {
                y -= 10;
                metralleta_x += 2;
            }
            cachos_y = y;
            spawn<Cachodisp2>(x - (metralleta_x), cachos_y - 43, 604);
            spawn<Cachodisp2>(x - (metralleta_x / 2), cachos_y - 43, 605);
            spawn<Cachodisp2>(x + (metralleta_x / 2), cachos_y - 43, 605);
            spawn<Cachodisp2>(x + (metralleta_x), cachos_y - 43, 606);
            co_await frame();
        }
    }
    p1_disparos[2] = 0;
}

// pixpang.prg:971
fx::Task Cachodisp::run() {
    z = 2;
    region = 2;
    co_await frame();
}

// pixpang.prg:978
fx::Task Cachodisp2::run() {
    z = 2;
    region = 3;
    co_await frame();
}

// pixpang.prg:985
// (original) mira p2_arma, no el parámetro arma.
fx::Task Dispcab3::run() {
    int cachos = 0;
    int cachos_y = 0;
    int y_keko = 0;
    int disparo = 0;
    int metralleta_x = 0;
    int graphcacho = 0;
    [[maybe_unused]] int distancia = 0;
    int cont_ganxo = 0;
    [[maybe_unused]] int toca = 0;

    disparo = num_disp;
    z = 2;
    y_keko = y + (graphic_info(P(father).file, P(father).graph, g_height) / 2);
    y = y_keko - graphic_info(P(father).file, P(father).graph, g_height);
    define_region(4, 1, 1, 800, y_keko);
    graph = 612;
    if (p2_arma == 1) {
        spawn<Suena>(s1);
        while (!collision<Grafico>() && y > 0) {
            if (ready == 1) {
                y -= 5;
                if (animglobal <= 15) graphcacho = 613;
                if (animglobal <= 30 && animglobal > 15) graphcacho = 614;
                if (animglobal < 45 && animglobal > 30) graphcacho = 618;
                if (animglobal >= 45) graphcacho = 614;
                if (y < 0) break;
            }
            cachos = ((y_keko - y) + 39) / 39;
            while (cachos > 0) {
                cachos_y = y + 39 * (cachos + 1);
                spawn<Cachodisp3>(x, cachos_y - 50, graphcacho);
                cachos--;
            }
            co_await frame();
        }
    }
    if (p2_arma == 2) {
        spawn<Suena>(s1);
        while (!collision<Grafico>() && y > 0) {
            if (ready == 1) {
                y -= 5;
                if (animglobal <= 15) graphcacho = 613;
                if (animglobal <= 30 && animglobal > 15) graphcacho = 614;
                if (animglobal < 45 && animglobal > 30) graphcacho = 618;
                if (animglobal >= 45) graphcacho = 614;
                if (y < 0) break;
            }
            cachos = ((y_keko - y) + 39) / 39;
            while (cachos > 0) {
                cachos_y = y + 39 * (cachos + 1);
                if (disparo == 1) spawn<Cachodisp3>(x, cachos_y - 50, graphcacho);
                if (disparo == 2) spawn<Cachodisp4>(x, cachos_y - 50, graphcacho);
                cachos--;
            }
            co_await frame();
        }
    }
    if (p2_arma == 3) {
        spawn<Suena>(s1);
        // Sin cortocircuito: en Fénix las dos collision() se evalúan siempre.
        while (!collision<Grafico>() & (!collision<Bloques>() & (y > 0))) {
            if (ready == 1) y -= 5;
            cachos = (y_keko - y) / 5;
            while (cachos > 0) {
                cachos_y = y + 5 * (cachos + 1);
                spawn<Cachodisp3>(x, cachos_y - 5, graphcacho);
                cachos--;
            }
            graphcacho = 619;
            co_await frame();
        }
        spawn<Suena>(s7);
        while (cont_ganxo < 3 * efepeese) {
            if (ready == 1) {
                if (botones.p2[4] == 0) cont_ganxo++;
                else cont_ganxo += 3;
            }
            graph = 620;
            if (cont_ganxo < 2 * efepeese) {
                graphcacho = 619;
            } else {
                graph = 622;
                graphcacho = 621;
            }
            cachos = (y_keko - y) / 5;
            while (cachos > 0) {
                cachos_y = y + 5 * (cachos + 1);
                // (original) cachodisp (región 2, la del jugador 1) en vez de cachodisp3
                spawn<Cachodisp>(x, cachos_y - 5, graphcacho);
                cachos--;
            }
            if (y < 0) break;
            co_await frame();
        }
    }
    if (p2_arma == 4) {
        graph = borrar;
        y += 50;
        while (y > 18) {
            if (ready == 1) {
                y -= 10;
                metralleta_x += 2;
            }
            cachos_y = y;
            spawn<Cachodisp3>(x - (metralleta_x), cachos_y - 43, 615);
            spawn<Cachodisp3>(x - (metralleta_x / 2), cachos_y - 43, 616);
            spawn<Cachodisp3>(x + (metralleta_x / 2), cachos_y - 43, 616);
            spawn<Cachodisp3>(x + (metralleta_x), cachos_y - 43, 617);
            co_await frame();
        }
    }
    p2_disparos[1] = 0;
}

// pixpang.prg:1090
fx::Task Dispcab4::run() {
    int cachos = 0;
    int cachos_y = 0;
    int y_keko = 0;
    int disparo = 0;
    int metralleta_x = 0;
    int graphcacho = 0;

    disparo = num_disp;
    z = 2;
    y_keko = y + (graphic_info(P(father).file, P(father).graph, g_height) / 2);
    y = y_keko - graphic_info(P(father).file, P(father).graph, g_height);
    define_region(5, 1, 1, 800, y_keko);
    graph = 612;
    if (p2_arma == 2) {
        spawn<Suena>(s1);
        while (!collision<Grafico>() && y > 0) {
            if (ready == 1) {
                y -= 5;
                if (animglobal <= 15) graphcacho = 613;
                if (animglobal <= 30 && animglobal > 15) graphcacho = 614;
                if (animglobal < 45 && animglobal > 30) graphcacho = 618;
                if (animglobal >= 45) graphcacho = 614;
                if (y < 0) break;
            }
            cachos = ((y_keko - y) + 39) / 39;
            while (cachos > 0) {
                cachos_y = y + 39 * (cachos + 1);
                if (disparo == 1) spawn<Cachodisp3>(x, cachos_y - 50, graphcacho);
                if (disparo == 2) spawn<Cachodisp4>(x, cachos_y - 50, graphcacho);
                cachos--;
            }
            co_await frame();
        }
    }
    if (p2_arma == 4) {
        graph = borrar;
        y += 50;
        while (y > 18 && y > 0) {
            if (ready == 1) {
                y -= 10;
                metralleta_x += 2;
            }
            cachos_y = y;
            spawn<Cachodisp4>(x - (metralleta_x), cachos_y - 43, 615);
            spawn<Cachodisp4>(x - (metralleta_x / 2), cachos_y - 43, 616);
            spawn<Cachodisp4>(x + (metralleta_x / 2), cachos_y - 43, 616);
            spawn<Cachodisp4>(x + (metralleta_x), cachos_y - 43, 617);
            co_await frame();
        }
    }
    p2_disparos[2] = 0;
}

// pixpang.prg:1142
fx::Task Cachodisp3::run() {
    z = 2;
    region = 4;
    co_await frame();
}

// pixpang.prg:1149
fx::Task Cachodisp4::run() {
    z = 2;
    region = 5;
    co_await frame();
}
