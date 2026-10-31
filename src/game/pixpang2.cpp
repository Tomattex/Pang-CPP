// pixpang.prg, lines 1157-2308: bola (ball physics, splitting and
// collisions), scoreboards, lives, music, timers, items and backgrounds.
#include "game/game.hpp"

// Process bola(x,y,tamano,lao); //tamano 1:pekeña 2:medio-pekeña 3:medio-grande 4:grande
fx::Task Bola::run() {
    int grav = 0;
    int grav_org = 0;
    int ancho_bola = 0;
    int altura_bola = 0;
    int ancho_bloque = 0;
    int alto_bloque = 0;
    int id_disp = 0;
    int rota = 0;
    int toca = 0;
    int peq_izq = 0;
    int contator = 0;
    int asdrugol = 0;
    int varibiliosa = 0;
    int mutante = 0;
    int viejunidad = 0;
    int matando = 0;

    while (exists(id_bolas[contator])) {
        contator++;
    }
    id_bolas[contator] = id();
    zbolas--;
    z = zbolas;
    bolas++;
    if (tamano == 1) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 701; grav_org = 100; }  // normal
    if (tamano == 2) { graph = 702; grav_org = 120; }
    if (tamano == 3) { graph = 703; grav_org = 140; }
    if (tamano == 4) { graph = 704; grav_org = 160; }
    if (tamano == 5) { graph = 705; grav_org = 180; }
    if (tamano == 6) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 711; grav_org = 160; }  // verde
    if (tamano == 7) { graph = 713; grav_org = 180; }
    if (tamano == 8) { graph = 715; grav_org = 200; }
    if (tamano == 9) { graph = 716; grav_org = 220; }
    if (tamano == 10) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 801; size = 33; grav_org = 0; grav = 1; }  // rotativa
    if (tamano == 11) { graph = 801; size = 66; grav_org = 0; grav = 1; }
    if (tamano == 12) { graph = 801; size = 100; grav_org = 0; grav = 1; }
    if (tamano == 13) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 717; grav_org = 255; }  // bota al revés
    if (tamano == 14) { graph = 718; grav_org = 220; }
    if (tamano == 15) { graph = 719; grav_org = 210; }
    if (tamano == 16) { graph = 720; grav_org = 200; }
    if (tamano == 17) { graph = 721; bola_estrella = 1; grav_org = 180; }  // bola estrella
    // tamano 18 reservado para bola estrella!
    if (tamano == 19) { graph = 723; grav_org = 180; }  // bola perseguidora
    if (tamano == 20) { graph = 724; grav_org = 120; }  // bola estática verticalmente
    if (tamano == 21) { graph = 725; grav_org = 120; }  // bota estática y bota normal...
    if (tamano == 22) { mutante = 1; tamano = 1; if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 701; grav_org = 100; }
    if (cheto_borracho == 1) size = rand(20, 200);
    ancho_bola = graphic_info(0, graph, g_wide);
    altura_bola = graphic_info(0, graph, g_height);
    // (original) modo_juego es byte: modo_juego==-1 nunca se cumple.
    if ((tamano == 5 || tamano == 9 || tamano == 12 || tamano == 16 || tamano == 17 || tamano == 19 || tamano == 20 ||
         tamano == 21) &&
        (modo_juego == 1 || modo_juego == -1)) {
        y = (0 - altura_bola);
        while (y < 0 + (altura_bola / 2) && matabolas == 0) {
            if (odd(ready)) y += 1;
            co_await frame();
        }
    }
    if (modo_juego == 2 && ops.op_sombras == 1 && ready == 0) {
        for (alpha = 0; alpha <= 255; alpha += 2) co_await frame();
    }
    alpha = 255;
    for (;;) {  // Repeat
        if (odd(cheto_viejuno) && modo_juego == 1) {
            if (viejunidad < 200) {
                viejunidad++;
            } else {
                viejunidad = 0;
                if (tamano != 5 && tamano != 9 && tamano != 12 && tamano != 16 && tamano != 18 && tamano != 21 &&
                    tamano != 22) {
                    tamano++;
                    spawn<Suena>(s3);
                    if (tamano == 1) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 701; grav_org = 100; }  // normal
                    if (tamano == 2) { graph = 702; grav_org = 120; }
                    if (tamano == 3) { graph = 703; grav_org = 140; }
                    if (tamano == 4) { graph = 704; grav_org = 160; }
                    if (tamano == 5) { graph = 705; grav_org = 180; }
                    if (tamano == 6) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 711; grav_org = 160; }  // verde
                    if (tamano == 7) { graph = 713; grav_org = 180; }
                    if (tamano == 8) { graph = 715; grav_org = 200; }
                    if (tamano == 9) { graph = 716; grav_org = 220; }
                    if (tamano == 10) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 801; size = 33; grav_org = 0; grav = 1; }  // rotativa
                    if (tamano == 11) { graph = 801; size = 66; grav_org = 0; grav = 1; }
                    if (tamano == 12) { graph = 801; size = 100; grav_org = 0; grav = 1; }
                    if (tamano == 13) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 717; grav_org = 255; }  // bota al revés
                    if (tamano == 14) { graph = 718; grav_org = 220; }
                    if (tamano == 15) { graph = 719; grav_org = 210; }
                    if (tamano == 16) { graph = 720; grav_org = 200; }
                    if (tamano == 17) { graph = 721; bola_estrella = 1; grav_org = 180; }  // bola estrella
                    // tamano 18 reservado para bola estrella!
                    if (tamano == 19) { graph = 723; grav_org = 180; }  // bola perseguidora
                    if (tamano == 20) { graph = 724; grav_org = 120; }  // bola estática verticalmente
                    if (tamano == 21) { graph = 725; grav_org = 120; }  // bota estática y bota normal...
                    if (tamano == 22) { mutante = 1; tamano = 1; if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 701; grav_org = 100; }
                }
            }
        }
        if (ops.op_sombras == 1 && grav_org > 0) spawn<Sombra>(graph, x, y, flags, 1);
        while (ready == 0) {
            co_await frame();
        }
        if (parpadea == 1) {
            if (flags == 0) flags = 4;
            else flags = 0;
        }
        if (dinamita == 1 && tamano > 1 && tamano != 6 && tamano != 10 && tamano != 13 && tamano != 17 && tamano != 18 &&
            tamano != 19 && tamano != 20 && tamano != 21) {
            co_await frame(velocidad);
            break;
        }
        if (reloj == 0 && grav_org == 0) {
            flags = 0;
            angle += 1000;
            if ((toca = collision<Bloques>())) {
                if (P(toca).graph != 429) {
                    ancho_bloque = graphic_info(0, P(toca).graph, g_wide);
                    alto_bloque = graphic_info(0, P(toca).graph, g_height);
                    if ((P(toca).x + (ancho_bloque / 100 * size / 2)) < x) lao = 0;
                    if ((P(toca).x - (ancho_bloque / 100 * size / 2)) > x) lao = 1;
                    if ((P(toca).y - (alto_bloque / 100 * size / 2)) > y) grav = 1;
                    if ((P(toca).y + alto_bloque / 100 * size / 2) < y) grav = 0;
                    if (mutante == 1) mutante = 2;
                }
            }
            if (lao == 0) x += 3;
            if (lao == 1) x -= 3;
            if (grav == 1) y -= 3;
            if (grav == 0) y += 3;
            if (animglobal < 60) graph = 802;
            if (animglobal < 45) graph = 801;
            if (animglobal < 30) graph = 802;
            if (animglobal < 15) graph = 801;
            if (x >= 800 - 18 - (ancho_bola / 2)) lao = 1;
            if (x <= (((ancho_bola) / 2)) + 18) lao = 0;
            if (y > (500 - (altura_bola / 2))) {
                grav = 1;
                if (mutante == 1) mutante = 2;
            }
            if (y < (18 + (altura_bola / 2))) grav = 0;
            // Los collision() de cada condición se evalúan todos y en orden (sin cortocircuito).
            {
                const int c1 = collision<Muneco1>();
                const int c2 = collision<Personaje_demo1>();
                if ((c1 != 0 || c2 != 0) && p1_estrella == 0) {
                    if (matando == 5) {
                        p1_muere = 1;
                        if (p1_proteccion == 1) break;
                        matando = 0;
                    } else {
                        matando++;
                    }
                }
            }
            {
                const int c1 = collision<Muneco2>();
                const int c2 = collision<Personaje_demo2>();
                if ((c1 != 0 || c2 != 0) && p2_estrella == 0) {
                    if (matando == 5) {
                        p2_muere = 1;
                        if (p2_proteccion == 1) break;
                        matando = 0;
                    } else {
                        matando++;
                    }
                }
            }
            {
                const int c1 = collision<Muneco1>();
                const int c2 = collision<Personaje_demo1>();
                const int c3 = collision<Muneco2>();
                const int c4 = collision<Personaje_demo2>();
                if (!c1 && !c2 && !c3 && !c4) matando = 0;
            }
            if (odd(collision<Muneco1>() & p1_estrella)) {
                p1_bolas++;
                break;
            }
            if (odd(collision<Muneco2>() & p2_estrella)) {
                p2_bolas++;
                break;
            }
            {
                const int c1 = collision<Cocodrilo>();
                const int c2 = collision<Volador>();
                if (c1 != 0 || c2 != 0) break;
            }
            if (peq_izq == 1 && jefe == 0) {
                if (flags == 4) flags = 0;
                else flags = 4;
            }
        }
        // AND y OR asocian a la derecha en Fénix:
        // reloj==0 AND (grav_org>0 AND (tamano<13 OR tamano==17 OR ... OR tamano==21))
        if (reloj == 0 && (grav_org > 0 && (tamano < 13 || tamano == 17 || tamano == 18 || tamano == 19 ||
                                            tamano == 20 || tamano == 21))) {
            flags = 0;
            if ((toca = collision<Bloques>())) {
                if (P(toca).graph != 429) {
                    if (mutante == 1) mutante = 2;
                    ancho_bloque = graphic_info(0, P(toca).graph, g_wide);
                    alto_bloque = graphic_info(0, P(toca).graph, g_height);
                    if ((P(toca).x + (ancho_bloque / 2)) < x) lao = 0;
                    if ((P(toca).x - (ancho_bloque / 2)) > x) lao = 1;
                    if ((P(toca).y - (alto_bloque / 2)) > y) {
                        if (((500 - y) / 80) != 0) {
                            grav = grav_org / ((500 - y) / 80);
                        } else {
                            grav = grav_org;
                        }
                    }
                    if ((P(toca).y + alto_bloque / 2) < y) {
                        grav = 0 - grav_org;
                        if (tamano == 21) {
                            if (varibiliosa == 0) varibiliosa = 1;
                            else varibiliosa = 0;
                        }
                        if (tamano == 19) {
                            // (original) persigue al jugador que está más lejos
                            if (exists(id_p1) && exists(id_p2)) {
                                if (get_dist(id_p1) > get_dist(id_p2)) {
                                    if (P(id_p1).x < x) lao = 1;
                                    else lao = 0;
                                } else {
                                    if (P(id_p2).x < x) lao = 1;
                                    else lao = 0;
                                }
                            }
                            if (exists(id_p1) && !exists(id_p2)) {
                                if (P(id_p1).x < x) lao = 1;
                                else lao = 0;
                            }
                            if (exists(id_p2) && !exists(id_p1)) {
                                if (P(id_p2).x < x) lao = 1;
                                else lao = 0;
                            }
                        }
                    }
                }
            }
            if (odd(cheto_choca)) {
                if ((toca = collision<Bola>())) {
                    ancho_bloque = graphic_info(0, P(toca).graph, g_wide);
                    alto_bloque = graphic_info(0, P(toca).graph, g_height);
                    if ((P(toca).x + (ancho_bloque / 2)) < x) lao = 0;
                    if ((P(toca).x - (ancho_bloque / 2)) > x) lao = 1;
                    if ((P(toca).y - (alto_bloque / 2)) > y) {
                        if (((500 - y) / 80) != 0) {
                            grav = grav_org / ((500 - y) / 80);
                        } else {
                            grav = grav_org;
                        }
                    }
                    if ((P(toca).y + alto_bloque / 2) < y) {
                        grav = 0 - grav_org;
                        if (tamano == 21) {
                            if (varibiliosa == 0) varibiliosa = 1;
                            else varibiliosa = 0;
                        }
                    }
                }
            }  // cheto choca

            if (lao == 0 && tamano != 20 && varibiliosa == 0) x += 3;
            if (lao == 1 && tamano != 20 && varibiliosa == 0) x -= 3;
            if (x >= 800 - 18 - (ancho_bola / 2)) {
                x = 800 - 18 - (ancho_bola / 2);
                lao = 1;
            }
            if (x <= (((ancho_bola) / 2)) + 18) {
                x = (((ancho_bola) / 2)) + 18;
                lao = 0;
            }
            if (asdrugol < 10) asdrugol++;
            if (y > (500 - (altura_bola / 2)) && asdrugol == 10) {
                if (mutante == 1) mutante = 2;
                asdrugol = 0;
                if (tamano == 17) {
                    tamano = 18;
                    graph = 722;
                } else {
                    if (tamano == 18) {
                        tamano = 17;
                        graph = 721;
                    }
                }
                grav = grav_org;
                if (tamano == 19) {
                    if (exists(id_p1) && exists(id_p2)) {
                        if (get_dist(id_p1) > get_dist(id_p2)) {
                            if (P(id_p1).x < x) lao = 1;
                            else lao = 0;
                        } else {
                            if (P(id_p2).x < x) lao = 1;
                            else lao = 0;
                        }
                    }
                    if (exists(id_p1) && !exists(id_p2)) {
                        if (P(id_p1).x < x) lao = 1;
                        else lao = 0;
                    }
                    if (exists(id_p2) && !exists(id_p1)) {
                        if (P(id_p2).x < x) lao = 1;
                        else lao = 0;
                    }
                }
                if (tamano == 21) {
                    if (varibiliosa == 0) varibiliosa = 1;
                    else varibiliosa = 0;
                }
            }
            grav -= 5;
            y -= 3 + (grav / 20);
            {
                const int c1 = collision<Muneco1>();
                const int c2 = collision<Personaje_demo1>();
                if ((c1 != 0 || c2 != 0) && p1_estrella == 0) {
                    if (matando == 5) {
                        p1_muere = 1;
                        if (p1_proteccion == 1) break;
                        matando = 0;
                    } else {
                        matando++;
                    }
                }
            }
            {
                const int c1 = collision<Muneco2>();
                const int c2 = collision<Personaje_demo2>();
                if ((c1 != 0 || c2 != 0) && p2_estrella == 0) {
                    if (matando == 5) {
                        p2_muere = 1;
                        if (p2_proteccion == 1) break;
                        matando = 0;
                    } else {
                        matando++;
                    }
                }
            }
            {
                const int c1 = collision<Muneco1>();
                const int c2 = collision<Personaje_demo1>();
                const int c3 = collision<Muneco2>();
                const int c4 = collision<Personaje_demo2>();
                if (!c1 && !c2 && !c3 && !c4) matando = 0;
            }
            if (odd(collision<Muneco1>() & p1_estrella)) {
                p1_bolas++;
                break;
            }
            if (odd(collision<Muneco2>() & p2_estrella)) {
                p2_bolas++;
                break;
            }
            {
                const int c1 = collision<Cocodrilo>();
                const int c2 = collision<Volador>();
                if (c1 != 0 || c2 != 0) break;
            }
            if (peq_izq == 1 && jefe == 0) {
                if (flags == 4) flags = 0;
                else flags = 4;
            }
        }
        if (reloj == 0 && grav_org > 0 && tamano > 12 && tamano < 17) {
            flags = 0;
            if ((toca = collision<Bloques>())) {
                if (P(toca).graph != 429) {
                    if (mutante == 1) mutante = 2;
                    ancho_bloque = graphic_info(0, P(toca).graph, g_wide);
                    alto_bloque = graphic_info(0, P(toca).graph, g_height);
                    if ((P(toca).x + (ancho_bloque / 2)) < x) lao = 0;
                    if ((P(toca).x - (ancho_bloque / 2)) > x) lao = 1;
                    if ((P(toca).y - (alto_bloque / 2)) > y) {
                        if (((16 + y) / 80) != 0) grav = grav_org / ((16 + y) / 80);
                        else grav = grav_org;
                    }
                    if ((P(toca).y + alto_bloque / 2) < y) grav = 0 - grav_org;
                }
            }
            if (lao == 0) x += 3;
            if (lao == 1) x -= 3;
            if (x >= 800 - 18 - (ancho_bola / 2)) lao = 1;
            if (x <= (((ancho_bola) / 2)) + 18) lao = 0;
            if (y < (16 + (altura_bola / 2))) {
                grav = grav_org;
                if (mutante == 1) mutante = 2;
            }
            grav -= 5;
            y += 3 + (grav / 20);
            angle += 6000;
            {
                const int c1 = collision<Muneco1>();
                const int c2 = collision<Personaje_demo1>();
                if ((c1 != 0 || c2 != 0) && p1_estrella == 0) {
                    if (matando == 5) {
                        p1_muere = 1;
                        if (p1_proteccion == 1) break;
                        matando = 0;
                    } else {
                        matando++;
                    }
                }
            }
            {
                const int c1 = collision<Muneco2>();
                const int c2 = collision<Personaje_demo2>();
                if ((c1 != 0 || c2 != 0) && p2_estrella == 0) {
                    if (matando == 5) {
                        p2_muere = 1;
                        if (p2_proteccion == 1) break;
                        matando = 0;
                    } else {
                        matando++;
                    }
                }
            }
            {
                const int c1 = collision<Muneco1>();
                const int c2 = collision<Personaje_demo1>();
                const int c3 = collision<Muneco2>();
                const int c4 = collision<Personaje_demo2>();
                if (!c1 && !c2 && !c3 && !c4) matando = 0;
            }
            if (odd(collision<Muneco1>() & p1_estrella)) {
                p1_bolas++;
                break;
            }
            if (odd(collision<Muneco2>() & p2_estrella)) {
                p2_bolas++;
                break;
            }
            {
                const int c1 = collision<Cocodrilo>();
                const int c2 = collision<Volador>();
                if (c1 != 0 || c2 != 0) break;
            }
            if (peq_izq == 1 && jefe == 0) {
                if (flags == 4) flags = 0;
                else flags = 4;
            }
        }
        if (mutante == 2) {
            if (tamano < 20) tamano++;
            else tamano = 1;
            grav = 0;
            grav_org = 0;
            ancho_bola = 0;
            altura_bola = 0;
            ancho_bloque = 0;
            alto_bloque = 0;
            id_disp = 0;
            rota = 0;
            toca = 0;
            peq_izq = 0;
            contator = 0;
            varibiliosa = 0;
            if (tamano == 1) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 701; grav_org = 100; }  // normal
            if (tamano > 1 && tamano < 6) tamano = 6;
            if (tamano == 6) { if (lao == 1 && modo_juego == 1) peq_izq = 1; graph = 711; grav_org = 160; }  // verde
            if (tamano > 6 && tamano < 19) tamano = 19;
            if (tamano == 19) { graph = 723; grav_org = 180; }  // bola perseguidora
            if (tamano == 20) { graph = 724; grav_org = 120; }  // bola estática verticalmente
            grav = grav_org;
            if (cheto_borracho == 1) size = rand(20, 200);
            ancho_bola = graphic_info(0, graph, g_wide);
            altura_bola = graphic_info(0, graph, g_height);
            mutante = 1;
        }
        if (y < 20) y = 20;
        if (tamano != 19) co_await frame(velocidad / 2);
        else co_await frame(velocidad / 3);

        // Until((id_disp=collision(Type cachodisp)) OR (id_disp=collision(Type cachodisp2)) OR
        //       (id_disp=collision(Type dispcab) OR (id_disp=collision(Type dispcab2)) OR
        //        (id_disp=collision(Type cachodisp3)) OR (id_disp=collision(Type cachodisp4)) OR
        //        (id_disp=collision(Type dispcab3)) OR (id_disp=collision(Type dispcab4)) OR
        //        matabolas==1 OR rota==1))
        // Todo se evalúa, de izquierda a derecha. (original) El paréntesis del tercer
        // grupo abarca hasta el final, así que ese grupo es
        // "id_disp = (collision(Type dispcab) OR ... OR rota==1)": id_disp acaba valiendo
        // el OR de bits de ese grupo (0 si el disparo era cachodisp/cachodisp2, 1 con
        // matabolas sin choques...), no el id del disparo que tocó.
        const int hasta1 = (id_disp = collision<Cachodisp>());
        const int hasta2 = (id_disp = collision<Cachodisp2>());
        int grupo = collision<Dispcab>();
        grupo |= (id_disp = collision<Dispcab2>());
        grupo |= (id_disp = collision<Cachodisp3>());
        grupo |= (id_disp = collision<Cachodisp4>());
        grupo |= (id_disp = collision<Dispcab3>());
        grupo |= (id_disp = collision<Dispcab4>());
        grupo |= (matabolas == 1);
        grupo |= (rota == 1);
        id_disp = grupo;
        if (odd(hasta1 | hasta2 | grupo)) break;
    }
    if (peq_izq == 1 && matabolas == 0 && jefe == 0) {
        if (reloj == 0) spawn<Itemreloj>(1);
        else secs += 60;
    }
    {
        const int c1 = collision<Cachodisp>();
        const int c2 = collision<Dispcab>();
        const int c3 = collision<Cachodisp2>();
        const int c4 = collision<Dispcab2>();
        if ((c1 != 0 || c2 != 0) && (c3 != 0 || c4 != 0)) {
            signal(p1_disparos[1], s_kill);
            p1_disparos[1] = 0;
            signal(p1_disparos[2], s_kill);
            p1_disparos[2] = 0;
            if (players == 1 || players == 3) {
                p1_bonus += 100;
                p1_puntos += 500;
            }
            p1_bolas++;
            if (tamano == 17) p1_bolas += 20;
        }
    }
    {
        const int c1 = collision<Cachodisp>();
        const int c2 = collision<Dispcab>();
        const int c3 = collision<Cachodisp2>();
        const int c4 = collision<Dispcab2>();
        if (c1 != 0 || c2 != 0 || c3 != 0 || c4 != 0) {
            // (original) id_disp suele valer 0 aquí (ver el Until): no mata nada.
            if (p1_arma == 4) signal(id_disp, s_kill);
            {
                const int d1 = collision<Cachodisp>();
                const int d2 = collision<Dispcab>();
                if (d1 != 0 || d2 != 0) {
                    signal(p1_disparos[1], s_kill);
                    p1_disparos[1] = 0;
                }
            }
            {
                const int d1 = collision<Cachodisp2>();
                const int d2 = collision<Dispcab2>();
                if (d1 != 0 || d2 != 0) {
                    signal(p1_disparos[2], s_kill);
                    p1_disparos[2] = 0;
                }
            }
            if (players == 1 || players == 3) {
                p1_bonus += 100;
                p1_puntos += 500;
            }
            p1_bolas++;
            if (tamano == 17) p1_bolas += 20;
        }
    }
    {
        const int c1 = collision<Cachodisp3>();
        const int c2 = collision<Dispcab3>();
        const int c3 = collision<Cachodisp4>();
        const int c4 = collision<Dispcab4>();
        if ((c1 != 0 || c2 != 0) && (c3 != 0 || c4 != 0)) {
            signal(p2_disparos[1], s_kill);
            p2_disparos[1] = 0;
            signal(p2_disparos[2], s_kill);
            p2_disparos[2] = 0;
            if (players == 2 || players == 3) {
                p2_bonus += 100;
                p2_puntos += 500;
            }
            p2_bolas++;
            if (tamano == 17) p2_bolas += 20;
        }
    }
    {
        const int c1 = collision<Cachodisp3>();
        const int c2 = collision<Dispcab3>();
        const int c3 = collision<Cachodisp4>();
        const int c4 = collision<Dispcab4>();
        if (c1 != 0 || c2 != 0 || c3 != 0 || c4 != 0) {
            if (p2_arma == 4) signal(id_disp, s_kill);
            {
                const int d1 = collision<Cachodisp3>();
                const int d2 = collision<Dispcab3>();
                if (d1 != 0 || d2 != 0) {
                    signal(p2_disparos[1], s_kill);
                    p2_disparos[1] = 0;
                }
            }
            {
                const int d1 = collision<Cachodisp4>();
                const int d2 = collision<Dispcab4>();
                if (d1 != 0 || d2 != 0) {
                    signal(p2_disparos[2], s_kill);
                    p2_disparos[2] = 0;
                }
            }
            if (players == 2 || players == 3) {
                p2_bonus += 100;
                p2_puntos += 500;
            }
            p2_bolas++;
            if (tamano == 17) p2_bolas += 20;
        }
    }
    if (tamano != 1 && tamano != 6 && tamano != 10 && tamano != 13 && tamano != 17 && tamano != 18 && tamano != 19 &&
        tamano != 20 && tamano != 21 && tamano != 22) {
        if (cheto_borracho == 0 || matabolas == 1 || dinamita == 1) {
            spawn<Bola>(x - (ancho_bola / 4), y, tamano - 1, 1);
            spawn<Bola>(x + (ancho_bola / 4), y, tamano - 1, 0);
        } else {
            if (rand(0, 3) == 0 && tamano < 17) {
                spawn<Bola>(x - (ancho_bola / 4), y, tamano, 1);
                spawn<Bola>(x + (ancho_bola / 4), y, tamano, 0);
            } else {
                spawn<Bola>(x - (ancho_bola / 4), y, tamano - 1, 1);
                spawn<Bola>(x + (ancho_bola / 4), y, tamano - 1, 0);
            }
        }
    }
    if (tamano == 1 || tamano == 6 || tamano == 10 || tamano == 13) size = 0;
    for (graph = 706; graph <= 710; graph++) co_await frame(200);
    spawn<Suena>(s2);
    bolas--;
    if (tamano == 17) {
        bola_estrella = 0;
        if (primerapartida == 0) {
            matabolas = 1;
            // (original) tras el From, graph vale 711 (la bola verde) y se ve durante este frame(6000)
            co_await frame(6000);
            matabolas = 0;
        }
    }
    if (tamano == 18) {
        bola_estrella = 0;
        if (primerapartida == 0) spawn<Itemreloj>(10);
    }
    if (tamano != 1 && tamano != 6 && tamano != 10 && tamano != 13 && modo_juego == 2 && primerapartida == 0) {
        if (rand(0, 10) < 3) spawn<Items>(x, y, rand(0, 9));
    }
}

fx::Task Marcadores::run() {
    set_text_color(color_texto[0]);
    if (modo_juego == 2) {
        spawn<Grafico>(350, 539, 403, -1, 0, fpg_lang);
        set_text_color(color_texto[0]);
        write(fnt1, 400, 550, 2, textos[53]);
        set_text_color(color_texto[0]);
        write(fnt1, 430, 550, 0, itoa(mundo + 1));
    }
    if (players == 1) {
        spawn<Vidasp1>();
        if (modo_juego == 2) {
            spawn<Armap1>();
            spawn<Grafico>(234, 560, 402, -1, 0, 0);
        }
        if (modo_juego != 3) spawn<Grafico>(666, 560, 404, -1, 1, fpg_lang);
        if (torneo == 0) {
            write(0, 100, 520, 0, textos[0]);
            write_int(0, 115, 528, 0, &p1_puntos);
        } else {
            write(fnt1, 0, 0, 0, textos[0]);
            write_int(fnt1, 0, 50, 0, &p1_puntos);
        }
    }
    if (players == 2) {
        spawn<Vidasp2>();
        if (modo_juego == 2) {
            spawn<Armap2>();
            spawn<Grafico>(566, 560, 402, -1, 0, 0);
        }
        spawn<Grafico>(134, 560, 404, -1, 1, fpg_lang);
        write(0, 700, 520, 2, textos[1]);
        write_int(0, 660, 528, 2, &p2_puntos);
    }
    if (players == 3) {
        spawn<Vidasp1>();
        spawn<Vidasp2>();
        if (modo_juego == 2) {
            spawn<Armap1>();
            spawn<Armap2>();
            spawn<Grafico>(234, 560, 402, -1, 0, 0);
            spawn<Grafico>(566, 560, 402, -1, 0, 0);
        }
        // (online) the players' nicknames instead of "Jugador 1/2"
        write(0, 100, 520, 0, online_name(0, textos[0]));
        write_int(0, 115, 528, 0, &p1_puntos);
        write(0, 700, 520, 2, online_name(1, textos[1]));
        write_int(0, 660, 528, 2, &p2_puntos);
    }
    spawn<Escenario>();
    co_return;
}

fx::Task Grafico::run() {
    int exgraph = 0;
    exgraph = graph;
    for (;;) {
        if (ops.op_sombras == 0) {
            if (parpadeo == 1) {
                if (graph == exgraph) graph = borrar;
                else graph = exgraph;
            }
        } else {
            if (parpadeo == 1) {
                graph = exgraph;
                for (alpha = 255; alpha >= 0; alpha -= 3) co_await frame();
                for (alpha = 0; alpha <= 255; alpha += 3) co_await frame();
            }
        }
        co_await frame(2000);
    }
}

fx::Task Escenario::run() {
    x = 400;
    y = 300;
    spawn<Grafico>(400, 559, 7, 1, 0, 0);
    if (modo_juego == 1 || modo_juego == -1) {  // (original) modo_juego es byte: nunca vale -1
        spawn<Grafico>(400, 300, 2, 2, 0, 0);
        if (modo_juego == 1) spawn<Barra_nivel>();
    }
    if (modo_juego == 2) {
        spawn<Grafico>(400, 300, 1, 2, 0, 0);
    }
    if (modo_juego == 3) {
        spawn<Grafico>(401, 15, 4, 2, 0, 0);
        spawn<Grafico>(401, 502, 6, 2, 0, 0);
    }
    for (;;) {
        co_await frame();
    }
}

fx::Task Barra_nivel::run() {
    int energia = 0;
    graph = 444;
    // Se asignan las coordenadas
    x = 305;
    y = 575;
    z = 0;
    spawn<Grafico>(400, 540, 442, 0, 0, fpg_lang);
    spawn<Grafico>(400, 575, 443, -1, 0, 0);
    for (;;) {
        energia = ((p1_bolas + p2_bolas) - ((cont - 1) * 50));
        size_x = energia * 2;
        if (size_x > 100) size_x = 100;
        co_await frame();
    }
}

fx::Task Musica::run() {
    int cargada = 0;
    std::string numerito;
    int numerete = 0;
    if (is_playing_song()) stop_song();
    if (is_playing_cd()) stop_cd();
    // nota para el señor programador, osea yop: esto es un **** lío
    // cuando puedas bórralo todo y hazlo tal como se usa ahora!
    if ((cancion >= 1 && cancion <= 4) && ops.cd_audio == 1 && cd_fallido == 0) {
        if (odd(ops.op_music)) {
            if (cancion >= 1 && cancion <= 4) {
                numerete = mundo + 1;
                if (numerete == 1 && modo_juego == 1) numerete = rand(1, 13);
                while (numerete > 13) numerete -= 13;
                play_cd(numerete, 0);
                if (is_playing_cd() == 0) {
                    cd_fallido = 1;
                    spawn<Musica>(cancion);
                }
            }
        }
        co_await frame();
    } else {
        // (original) cargada aún vale 0 aquí: siempre se descarga la canción 0.
        if (cancion > -1) {
            stop_song();
            unload_song(cargada);
        }
        numerete = mundo + 1;
        if (numerete == 1 && modo_juego == 1) numerete = rand(1, 13);
        while (numerete > 13) numerete -= 13;
        numerito = itoa(numerete);
        if (cancion == 0) cargada = load_song("./cd-ogg/23.ogg");
        //
        // If(cancion=>1 AND cancion=<4) cargada=load_song(".\cd-ogg\"+numerito+".ogg"); End
        numerete = mundo;
        while (numerete > 2) numerete -= 3;
        if (cancion >= 1 && cancion <= 4) {
            // switch(numerete)
            if (numerete == 0) {
                cargada = load_song("./cd-ogg/23.ogg");
            } else if (numerete == 1) {
                cargada = load_song("./cd-ogg/pang2.ogg");
            } else if (numerete == 2) {
                cargada = load_song("./cd-ogg/pang3.ogg");
            }
        }
        // no hay mucha música oficial por ahora...

        if (cancion == 5) cargada = load_song("./cd-ogg/menu.ogg");
        if (cancion == 6) cargada = load_song("./cd-ogg/20.ogg");
        if (cancion == 7) {  // prisa!
            // If(modo_juego==2) cargada=load_song(".\cd-ogg\17.ogg"); End //tour
            // If(modo_juego==1 OR modo_juego==3) cargada=load_song(".\cd-ogg\24.ogg"); End //panic y safari!
            cargada = load_song("./cd-ogg/24.ogg");
        }
        if (cancion == 8) cargada = load_song("./cd-ogg/18.ogg");
        if (cancion == 9) cargada = load_song("./cd-ogg/19.ogg");
        if (cancion == 10) cargada = load_song("./cd-ogg/intro.ogg");
        if (cancion == -1) {
            fade_music_off(250);
            co_return;
        }
        if (ops.op_music == 1) {
            if (cancion != 6 && cancion != 8) {
                play_song(cargada, 999);
            } else {
                play_song(cargada, 0);
            }
        }
        if (cd_fallido == 1) cd_fallido = 0;
        co_await frame();
    }
}

fx::Task Vidasp1::run() {
    int escrito = 0;
    if (classic == 0) {
        spawn<Vidap1>(921);
        for (;;) {
            if (p1_vidas > 99) p1_vidas = 99;
            if (p1_muere >= 3) p1_muere++;
            if (p1_muere >= 35) {
                p1_muere = 2;
                break;
            }
            if (escrito == 0) {
                escrito = 1;
                set_text_color(color_texto[0]);
                write(fnt2, 106, 548, 0, "x");
                write_int(fnt2, 136, 548, 0, &p1_vidas);
            }
            z = -1;
            co_await frame();
        }
    } else {
        for (;;) {
            if (p1_muere >= 3) p1_muere++;
            if (p1_muere >= 35) {
                p1_muere = 2;
                break;
            }
            if (p1_vidas == 1) spawn<Vidap1>(1);
            if (p1_vidas == 2) {
                spawn<Vidap1>(1);
                spawn<Vidap1>(2);
            }
            if (p1_vidas == 3) {
                spawn<Vidap1>(1);
                spawn<Vidap1>(2);
                spawn<Vidap1>(3);
            }
            if (p1_vidas >= 4) {
                spawn<Vidap1>(1);
                spawn<Vidap1>(2);
                spawn<Vidap1>(3);
                spawn<Vidap1>(3);
                if (escrito == 0) {
                    escrito = 1;
                    write_int(0, 136, 578, 0, &p1_vidas);
                }
            }
            z = -1;
            co_await frame();
        }
    }
}

fx::Task Vidap1::run() {
    if (classic == 0) {
        file = file_muneco1;
        z = -3;
        y = 550;
        x = -50;
        vidap1fuera = 0;
        graph = vidan;
        while (vidap1fuera == 0) {
            if (x < 50) {
                x += 2;
                co_await frame();
            }
            co_await frame();
        }
        while (x > -50) {
            x -= 2;
            co_await frame();
        }
        co_await frame();
    } else {
        y = 579;
        x = 52;
        graph = 401;
        if (vidan == 1) x = 52;
        if (vidan == 2) x = 85;
        if (vidan == 3) x = 119;
        if (ganando == 1) {
            if (animglobal < 15) {
                flags = 0;
                graph = 401;
            }
            if (animglobal >= 15 && animglobal < 30) {
                graph = 405;
                flags = 1;
            }
            if (animglobal >= 30 && animglobal < 45) {
                graph = 401;
                flags = 0;
            }
            if (animglobal >= 45 && animglobal < 60) {
                graph = 405;
                flags = 0;
            }
        }
        if (p1_muere >= 3) {
            if (p1_muere <= 12) graph = 416;
            if (p1_muere >= 12 && p1_muere < 24) graph = 417;
            if (p1_muere >= 24) graph = 418;
        }
        co_await frame();
    }
}

fx::Task Vidasp2::run() {
    int escrito = 0;
    if (classic == 0) {
        if (modo_juego == 1) {
            if (jefe != 0) spawn<Vidap2>(0);
            else spawn<Vidap2>(922);
        }
        if (modo_juego == 2) spawn<Vidap2>(922);
        if (modo_juego == 3) spawn<Vidap2>(924);
        for (;;) {
            if (p2_vidas > 99) p2_vidas = 99;
            if (p2_muere >= 3) p2_muere++;
            if (p2_muere >= 35) {
                p2_muere = 2;
                break;
            }
            if (escrito == 0) {
                escrito = 1;
                set_text_color(color_texto[0]);
                write(fnt2, 694, 548, 2, "x");
                if (modo_juego != 3) {
                    set_text_color(color_texto[0]);
                    write_int(fnt2, 664, 548, 2, &p2_vidas);
                } else {
                    set_text_color(color_texto[0]);
                    write_int(fnt2, 664, 548, 2, &contaor);
                }
            }
            z = -1;
            co_await frame();
        }
    } else {
        for (;;) {
            if (p2_muere >= 3) p2_muere++;
            if (p2_muere >= 35) {
                p2_muere = 2;
                break;
            }
            if (p2_vidas == 1) spawn<Vidap2>(1);
            if (p2_vidas == 2) {
                spawn<Vidap2>(1);
                spawn<Vidap2>(2);
            }
            if (p2_vidas == 3) {
                spawn<Vidap2>(1);
                spawn<Vidap2>(2);
                spawn<Vidap2>(3);
            }
            if (p2_vidas >= 4) {
                spawn<Vidap2>(1);
                spawn<Vidap2>(2);
                spawn<Vidap2>(3);
                spawn<Vidap2>(3);
                if (escrito == 0) {
                    escrito = 1;
                    write_int(0, 664, 578, 2, &p2_vidas);
                }
            }
            z = -1;
            co_await frame();
        }
    }
}

fx::Task Vidajefe::run() {
    int escrito = 0;
    int id_textuales[1 + 1] = {};
    (void)escrito;
    spawn<Vidajefe2>();
    set_text_color(color_texto[0]);
    id_textuales[0] = write(fnt2, 694, 48, 2, "x");
    set_text_color(color_texto[0]);
    id_textuales[1] = write_int(fnt2, 664, 48, 2, &contaor);
    while (odd(~vidajefefuera)) {  // While(!vidajefefuera)
        co_await frame();
    }
    delete_text(id_textuales[0]);
    delete_text(id_textuales[1]);
}

fx::Task Vidajefe2::run() {
    file = fpg_jefe;
    graph = 100;
    z = -3;
    y = 50;
    x = 850;
    vidap2fuera = 0;  // (original) pone a 0 vidap2fuera, no vidajefefuera
    while (odd(~vidajefefuera)) {  // While(!vidajefefuera)
        if (x > 750) {
            x -= 2;
            co_await frame();
        }
        co_await frame();
    }
    while (x < 850) {
        x += 2;
        co_await frame();
    }
    co_await frame();
}

fx::Task Vidap2::run() {
    if (classic == 0) {
        if (vidan != 0) {
            file = file_muneco2;
            graph = vidan;
        } else {
            file = fpg_jefe;
            graph = 100;
        }
        z = -3;
        y = 550;
        x = 850;
        vidap2fuera = 0;
        while (vidap2fuera == 0) {
            if (x > 750) {
                x -= 2;
                co_await frame();
            }
            co_await frame();
        }
        while (x < 850) {
            x += 2;
            co_await frame();
        }
        co_await frame();
    } else {
        y = 579;
        x = 748;
        graph = 400;
        if (vidan == 1) x = 748;
        if (vidan == 2) x = 715;
        if (vidan == 3) x = 681;
        if (ganando == 1) {
            if (animglobal < 15) {
                flags = 0;
                graph = 400;
            }
            if (animglobal >= 15 && animglobal < 30) {
                graph = 441;
                flags = 1;
            }
            if (animglobal >= 30 && animglobal < 45) {
                graph = 400;
                flags = 0;
            }
            if (animglobal >= 45 && animglobal < 60) {
                graph = 441;
                flags = 0;
            }
        }
        if (p2_muere >= 3) {
            if (p2_muere <= 12) graph = 438;
            if (p2_muere >= 12 && p2_muere < 24) graph = 439;
            if (p2_muere >= 24) graph = 440;
        }
        co_await frame();
    }
}

fx::Task Anim_global::run() {
    for (;;) {
        if (animglobal < 60) animglobal++;
        else animglobal = 0;
        co_await frame();
    }
}

fx::Task Carga_sonidos::run() {
    s1 = load_wav("./wav/s001.wav");
    s2 = load_wav("./wav/s002.wav");
    s3 = load_wav("./wav/s003.wav");
    s4 = load_wav("./wav/s004.wav");
    s5 = load_wav("./wav/s005.wav");
    s6 = load_wav("./wav/s006.wav");
    s7 = load_wav("./wav/s007.wav");
    s8 = load_wav("./wav/s008.wav");
    s9 = load_wav("./wav/s009.wav");
    s10 = load_wav("./wav/s010.wav");
    s11 = load_wav("./wav/s011.wav");
    s12 = load_wav("./wav/s012.wav");
    s13 = load_wav("./wav/s013.wav");
    s14 = load_wav("./wav/s014.wav");
    s15 = load_wav("./wav/s015.wav");
    co_await frame();
}

fx::Task Suena::run() {
    int l = 0;
    int id_sonido = 0;
    if (ops.op_sonido == 1) {
        l = (P(father).x * 255) / 800;
        id_sonido = play_wav(sonido, 0);
        set_panning(id_sonido, 255 - l, l);
        co_await frame();
    }
}

fx::Task Tiempo::run() {
    if (segs == -1) co_return;
    segs = segs * efepeese;
    set_text_color(color_texto[0]);
    write_int(fnt2, 460, 539, 4, &segundos);
    for (;;) {
        if (ready == 1 && reloj == 0) segs--;
        if (ready == 0) {}
        segundos = segs / efepeese;
        co_await frame();
        if (segundos < 21 && prisa == 0) {
            prisa = 1;
            spawn<Hayprisa>();
        }
        if (segs < 10 && (p1_muere == 0 || p2_muere == 0)) {
            p1_muere = 1;
            p2_muere = 1;
            ready = 0;
        }
    }
}

fx::Task Hayprisa::run() {
    if (jefe == 0) spawn<Musica>(7);
    if (modo_juego == 1 && jefe == 0 && bola_estrella == 0) {
        // Fénix evalúa los parámetros de izquierda a derecha.
        const int bola_x = rand(60, 740);
        const int bola_lao = rand(0, 1);
        spawn<Bola>(bola_x, 0, 17, bola_lao);
    }
    if (modo_juego == 2) spawn<Grafico>(350, 539, 103, -2, 0, fpg_lang);
    co_return;
}

// Process armap1(); //1=normal, 2=2 tiros, 3=gancho, 4=metralleta
fx::Task Armap1::run() {
    x = 234;
    y = 560;
    z = -2;
    for (;;) {
        if (p1_arma == 1) {
            graph = borrar;
        }
        if (p1_arma == 2) {
            graph = 411;
        }
        if (p1_arma == 3) {
            graph = 412;
        }
        if (p1_arma == 4) {
            graph = 413;
        }
        co_await frame();
    }
}

// Process armap2(); //1=normal, 2=2 tiros, 3=gancho, 4=metralleta
fx::Task Armap2::run() {
    x = 566;
    y = 560;
    z = -2;
    for (;;) {
        if (p2_arma == 1) {
            graph = borrar;
        }
        if (p2_arma == 2) {
            graph = 411;
        }
        if (p2_arma == 3) {
            graph = 412;
        }
        if (p2_arma == 4) {
            graph = 413;
        }
        co_await frame();
    }
}

fx::Task Itemreloj::run() {
    int segundox = 0;
    int rolex = 0;
    if (odd(p1_estrella | p2_estrella)) co_return;
    secs = eltiempo;
    spawn<Suena>(s9);
    secs = secs * efepeese;
    set_text_color(color_texto[0]);
    while (secs >= 1) {
        reloj = 1;
        if (odd(p1_estrella | p2_estrella)) {
            secs = 1;
            parpadea = 0;
        }
        rolex = write(fnt1, 400, 200, 4, textos[3] + itoa(segundox) + textos[5]);
        if (ready == 1) {
            secs--;
        } else {
            while (ready == 0) co_await frame();
            set_text_color(color_texto[0]);
        }
        segundox = secs / efepeese;
        if (segundox < 2) parpadea = 1;
        co_await frame();
        delete_text(rolex);
    }
    reloj = 0;
    parpadea = 0;
    delete_text(rolex);  // (original) el texto ya estaba borrado
}

fx::Task Proteccion::run() {
    int rolling = 0;
    int algo = 0;
    if (num_muneco == 1) graph = 514;
    else graph = 515;
    // while((p1_proteccion and num_muneco==1) or (p2_proteccion and num_muneco==2))
    while ((odd(p1_proteccion) && num_muneco == 1) || (odd(p2_proteccion) && num_muneco == 2)) {
        if (num_muneco == 1) {
            x = P(id_p1).x;
            y = P(id_p1).y + 10;
            z = P(id_p1).z - 1;
        } else {
            x = P(id_p2).x;
            y = P(id_p2).y + 10;
            z = P(id_p2).z - 1;
        }
        alpha = 100 + rolling;
        size_x = 100 + (rolling / 6);
        size_y = 100 - (rolling / 4);
        if (algo == 0) {  // false
            if (rolling < 100) rolling++;
            else algo = 1;  // true
        } else {
            if (rolling > 0) rolling--;
            else algo = 0;  // false
        }
        co_await frame();
    }
    for (alpha = 255; alpha >= 0; alpha -= 5) co_await frame();
}

fx::Task Estrella::run() {
    int rolling = 0;
    int algo = 0;
    int tiempo_estrella = 0;
    int segundox = 0;
    int rolex = 0;
    int tenia_protec[1 + 1] = {};
    (void)rolling;
    (void)algo;
    if (odd(p1_estrella)) co_return;
    p1_estrella = 1;
    p2_estrella = 1;
    spawn<Suena>(s9);
    set_text_color(color_texto[0]);
    tiempo_estrella = 5 * 60;
    cheto_epilepsia = 1;
    cheto_salto = 1;
    tenia_protec[0] = p1_proteccion;
    tenia_protec[1] = p2_proteccion;
    p1_proteccion = 0;
    p2_proteccion = 0;
    // switch(players)
    if (players == 1) {
        spawn<Sub_estrella>(1);
    } else if (players == 2) {
        spawn<Sub_estrella>(2);
    } else if (players == 3) {
        if (exists<Muneco1>()) spawn<Sub_estrella>(1);
        if (exists<Muneco2>()) spawn<Sub_estrella>(2);
    }
    while (tiempo_estrella > 2 && ganando == 0) {
        if (ready == 1) {
            tiempo_estrella--;
            rolex = write(fnt1, 400, 200, 4, textos[3] + itoa(segundox) + textos[5]);
        } else {
            delete_text(rolex);  // (original) si rolex vale 0, borra todos los textos
            while (ready == 0) co_await frame();
            set_text_color(color_texto[0]);
        }
        segundox = tiempo_estrella / efepeese;
        co_await frame();
        delete_text(rolex);
    }
    spawn<Suena>(s12);
    if (odd(tenia_protec[0])) {
        spawn<Suena>(s11);
        p1_proteccion = 1;
        spawn<Proteccion>(1);
    }
    if (odd(tenia_protec[1])) {
        spawn<Suena>(s11);
        p2_proteccion = 1;
        spawn<Proteccion>(2);
    }
    p1_estrella = 0;
    p2_estrella = 0;
    delete_text(rolex);  // (original) si rolex vale 0, borra todos los textos
    cheto_epilepsia = 0;
    cheto_salto = 0;
}

fx::Task Sub_estrella::run() {
    int rolling = 0;
    int algo = 0;
    graph = 519;
    while ((num_muneco == 1 && p1_estrella == 1) || (num_muneco == 2 && p2_estrella == 1)) {
        if (num_muneco == 1) {
            x = P(id_p1).x;
            y = P(id_p1).y;
            z = P(id_p1).z - 1;
        } else {
            x = P(id_p2).x;
            y = P(id_p2).y;
            z = P(id_p2).z - 1;
        }
        alpha = 100 + rolling;
        size_x = 100 + (rolling / 6);
        size_y = 100 - (rolling / 4);
        angle += 5000;
        co_await frame();
        if (algo == 0) {  // false
            if (rolling < 100) rolling++;
            else algo = 1;  // true
        } else {
            if (rolling > 0) rolling--;
            else algo = 0;  // false
        }
    }
    for (alpha = 255; alpha >= 0; alpha -= 5) co_await frame();
}

fx::Task Ganar::run() {
    if (ready == 0) co_return;
    ganando = 1;
    ready = 0;
    if (modo_juego == 2) {
        if (players == 1 || players == 3) spawn<Cuadro_ganar>(1);
        if (players == 2 || players == 3) spawn<Cuadro_ganar>(2);
        mundo++;
        if (odd(op_guardar)) {
            if (odd(pixpangcd)) {
                load("C:/PiXPang/tour.sav", mundo_alcanzado);
            } else {
                load("./tour.sav", mundo_alcanzado);
            }
        }
        if (mundo_alcanzado < mundo && partida_rapida == 0 && mundo < 100) {
            mundo_alcanzado = mundo;
            if (odd(op_guardar)) {
                if (odd(pixpangcd)) {
                    save("C:/PiXPang/tour.sav", mundo_alcanzado);
                } else {
                    save("./tour.sav", mundo_alcanzado);
                }
            }
        }
        if (odd(~mod_custom & ~partida_rapida)) spawn<Guarda_juego>();  // If(!mod_custom AND !partida_rapida)
    }
    spawn<Musica>(6);
    spawn<Stage_clear>();
    timer[5] = 0;
    if (modo_juego == 2) {
        co_await frame(15000);
        spawn<Faderaro>(-2);
    }
    while (modo_juego != 2 && timer[5] < 500) co_await frame();
    if (modo_juego == 1 || modo_juego == 3) {
        spawn<Faderaro>(img_pixpang);
        if (modo_juego == 3) stop_scroll(0);
        let_me_alone();
        spawn<Creditos2>();
    }
    if (partida_rapida == 1) {
        partida_rapida = 0;
        let_me_alone();
        id_titulo = spawn<Titulo>();
        co_return;
    }
    if (modo_juego == 2) {
        if (mundo == tour_levels + 1 || (mundo == 104 && odd(mod_england)) || (mundo == 105 && odd(mod_andorra)) ||
            (mundo == cus_levels && odd(mod_custom))) {
            if (odd(mod_custom | mod_andorra | mod_england)) {
                let_me_alone();
                spawn<Titulo>();
                co_return;
            }
            spawn<Creditos2>();
        } else {
            spawn<Inicio>();
        }
    }
}

fx::Task Cuadro_ganar::run() {
    graph = 406;
    y = 345;
    set_text_color(color_texto[0]);
    if (num == 1) {
        x = 210;
        if (p1_bolas > 0) {
            spawn<Grafico>(120, 363, 410, -2, 0, fpg_lang);
            write_int(fnt1, 250, 363, 4, &p1_bonus);
        } else {
            spawn<Grafico>(200, 363, 409, -2, 0, fpg_lang);
        }
        if (p1_bolas > p2_bolas) spawn<Grafico>(310, 323, 408, -2, 0, fpg_lang);
        if (p1_bolas < p2_bolas) spawn<Grafico>(310, 323, 407, -2, 0, fpg_lang);
        if (p1_bolas == p2_bolas) spawn<Grafico>(310, 323, 407, -2, 0, fpg_lang);  // cambiar por TIE
        write_int(fnt1, 140, 323, 4, &p1_bolas);
    }
    if (num == 2) {
        x = 590;
        if (p2_bolas > 0) {
            spawn<Grafico>(680, 363, 410, -2, 0, fpg_lang);
            write_int(fnt1, 550, 363, 4, &p2_bonus);
        } else {
            spawn<Grafico>(600, 363, 409, -2, 0, fpg_lang);
        }
        if (p2_bolas > p1_bolas) spawn<Grafico>(490, 323, 408, -2, 0, fpg_lang);
        if (p2_bolas < p1_bolas) spawn<Grafico>(490, 323, 407, -2, 0, fpg_lang);
        if (p2_bolas == p1_bolas) spawn<Grafico>(490, 323, 407, -2, 0, fpg_lang);  // cambialo por TIE
        write_int(fnt1, 660, 323, 4, &p2_bolas);
    }
    while (ganando == 1) co_await frame();
}

fx::Task Stage_clear::run() {
    y = 162;
    x = 400;
    file = fpg_lang;
    graph = 414;
    if (odd(ops.op_sombras)) {
        for (alpha = 0; alpha <= 255; alpha += 5) co_await frame();
    }
    while (ganando == 1) {
        co_await frame();
    }
}

fx::Task Sombra::run() {
    flags += 4;
    file = P(father).file;
    size = P(father).size;
    size_x = P(father).size_x;
    size_y = P(father).size_y;
    angle = P(father).angle;
    co_await frame();
    spawn<Sombra2>(graph, x, y, flags);
}

fx::Task Sombra2::run() {
    flags += 4;
    file = P(father).file;
    size = P(father).size;
    size_x = P(father).size_x;
    size_y = P(father).size_y;
    angle = P(father).angle;
    co_await frame(100);
}

fx::Task Relojarena::run() {
    int cont_arena = 0;
    int velocidad_antes = 0;
    relojarena = 1;
    velocidad_antes = velocidad;
    spawn<Suena>(s13);
    for (velocidad = velocidad_antes; velocidad <= velocidad_antes * 2; velocidad += 5) co_await frame();
    while (cont_arena < 200) {
        cont_arena++;
        co_await frame();
    }
    spawn<Suena>(s14);
    // (original) al acabar el From, velocidad queda en velocidad_antes-5
    for (velocidad = velocidad_antes * 2; velocidad >= velocidad_antes; velocidad -= 5) co_await frame();
    relojarena = 0;
}

fx::Task Fondos_panic::run() {
    int png_fondo = 0;
    int cambiado = 0;
    int id_fondo = 0;
    x = 400;
    y = 260;
    z = 512;
    for (;;) {
        if (p1_bolas + p2_bolas >= 0 && cont == 0) {
            spawn<Texto_fondos>("1.Ashura");
            png_fondo = load_image("./fondos/3.jpg");
            cont = 1;
        }
        if (p1_bolas + p2_bolas >= 50 && cont == 1) {  // alejo
            if (p1_bolas + p2_bolas < 100) {
                spawn<Texto_fondos>("2.Alejandro");
                png_fondo = load_image("./fondos/1.jpg");
            }
            cambiado = 0;
            cont = 2;
        }
        if (p1_bolas + p2_bolas >= 100 && cont == 2) {  // carlos
            if (p1_bolas + p2_bolas < 150) {
                spawn<Texto_fondos>("3.HH Sigmar MC");
                png_fondo = load_image("./fondos/2.jpg");
            }
            cambiado = 0;
            cont = 3;
        }
        if (p1_bolas + p2_bolas >= 150 && cont == 3) {  // carlos
            if (p1_bolas + p2_bolas < 200) {
                spawn<Texto_fondos>("4.Donan");
                png_fondo = load_image("./fondos/10.jpg");
            }
            cambiado = 0;
            cont = 4;
        }
        if (p1_bolas + p2_bolas >= 200 && cont == 4) {  // donan
            if (p1_bolas + p2_bolas < 250) {
                spawn<Texto_fondos>("5.Donan 2");
                png_fondo = load_image("./fondos/4.jpg");
            }
            cambiado = 0;
            cont = 5;
        }
        if (p1_bolas + p2_bolas >= 250 && cont == 5) {  // donan
            if (p1_bolas + p2_bolas < 300) {
                spawn<Texto_fondos>("6.Donan 3");
                png_fondo = load_image("./fondos/5.jpg");
            }
            cambiado = 0;
            cont = 6;
        }
        if (p1_bolas + p2_bolas >= 300 && cont == 6) {  // carlos166
            if (p1_bolas + p2_bolas < 350) {
                spawn<Texto_fondos>("7.SiNk!");
                png_fondo = load_image("./fondos/6.jpg");
            }
            cambiado = 0;
            cont = 7;
        }
        if (p1_bolas + p2_bolas >= 350 && cont == 7) {  // carlos166
            if (p1_bolas + p2_bolas < 400) {
                spawn<Texto_fondos>("8.Wakroo");
                png_fondo = load_image("./fondos/7.jpg");
            }
            cambiado = 0;
            cont = 8;
        }
        if (p1_bolas + p2_bolas >= 400 && cont == 8) {  // santi
            if (p1_bolas + p2_bolas < 450) {
                spawn<Texto_fondos>("9.Wakroo 2");
                png_fondo = load_image("./fondos/8.jpg");
            }
            cambiado = 0;
            cont = 9;
        }
        if (p1_bolas + p2_bolas >= 450 && cont == 9) {  // dani el negro
            if (p1_bolas + p2_bolas < 500) {
                spawn<Texto_fondos>("10.Wakroo 3");
                png_fondo = load_image("./fondos/9.jpg");
            }
            cambiado = 0;
            cont = 10;
        }
        if (p1_bolas + p2_bolas >= 500 && cont == 10) {  // donan 3
            if (p1_bolas + p2_bolas < 550) {
                spawn<Texto_fondos>("11.Aryadna y Emilio");
                png_fondo = load_image("./fondos/30.jpg");
            }
            cambiado = 0;
            cont = 11;
        }
        if (p1_bolas + p2_bolas >= 550 && cont == 11) {  // ???
            if (p1_bolas + p2_bolas < 600) {
                spawn<Texto_fondos>("12.???????");
                png_fondo = load_image("./fondos/11.jpg");
            }
            cambiado = 0;
            cont = 12;
        }
        if (jefe != 0) {
            if (exists(id_fondo)) signal(id_fondo, s_kill);
            co_return;
        }
        if (cambiado == 0) {
            if (exists(id_fondo)) signal(id_fondo, s_kill);
            if (ops.op_sombras == 1) alpha = 0;
            graph = png_fondo;
            if (ops.op_sombras == 1) {
                dump_type = 1;
                restore_type = 1;
            }
            while (alpha < 255 && ops.op_sombras == 1) {
                alpha += 15;
                co_await frame();
            }
            dump_type = 0;
            restore_type = 0;
            id_fondo = spawn<Pon_fondo>(png_fondo);
            cambiado = 1;
            graph = borrar;
        }
        co_await frame();
    }
}

fx::Task Fondos_tour::run() {
    int png_fond = 0;
    if (mundo == 0) png_fond = load_image("./fondos/31.jpg");
    if (mundo == 1) png_fond = load_image("./fondos/29.jpg");
    if (mundo == 2) png_fond = load_image("./fondos/28.jpg");
    if (mundo == 3) png_fond = load_image("./fondos/27.jpg");
    if (mundo == 4) png_fond = load_image("./fondos/26.jpg");
    if (mundo == 5) png_fond = load_image("./fondos/25.jpg");
    if (mundo == 6) png_fond = load_image("./fondos/24.jpg");
    if (mundo == 7) png_fond = load_image("./fondos/23.jpg");
    if (mundo == 8) png_fond = load_image("./fondos/22.jpg");
    if (mundo == 9) png_fond = load_image("./fondos/21.jpg");
    if (mundo == 10) png_fond = load_image("./fondos/20.jpg");
    if (mundo == 11) png_fond = load_image("./fondos/19.jpg");
    if (mundo == 12) png_fond = load_image("./fondos/18.jpg");
    if (mundo == 13) png_fond = load_image("./fondos/17.jpg");
    if (mundo == 14) png_fond = load_image("./fondos/16.jpg");
    if (mundo == 15) png_fond = load_image("./fondos/15.jpg");
    if (mundo == 16) png_fond = load_image("./fondos/14.jpg");
    if (mundo == 17) png_fond = load_image("./fondos/13.jpg");
    if (mundo == 18) png_fond = load_image("./fondos/12.jpg");
    if (mundo == 19) png_fond = load_image("./fondos/11.jpg");
    if (mundo > 19) png_fond = load_image("./fondos/" + itoa(mundo + 12) + ".jpg");
    //----------ENGLAND TOUR
    if (mundo == 100 && mod_england == 1) png_fond = load_image("./england/fondos/1.jpg");
    if (mundo == 101 && mod_england == 1) png_fond = load_image("./england/fondos/2.jpg");
    if (mundo == 102 && mod_england == 1) png_fond = load_image("./england/fondos/3.jpg");
    if (mundo == 103 && mod_england == 1) png_fond = load_image("./england/fondos/4.jpg");
    //----------ANDORRA TOUR
    if (mundo == 100 && mod_andorra == 1) png_fond = load_image("./andorra/fondos/1.jpg");
    if (mundo == 101 && mod_andorra == 1) png_fond = load_image("./andorra/fondos/2.jpg");
    if (mundo == 102 && mod_andorra == 1) png_fond = load_image("./andorra/fondos/3.jpg");
    if (mundo == 103 && mod_andorra == 1) png_fond = load_image("./andorra/fondos/4.jpg");
    if (mundo == 104 && mod_andorra == 1) png_fond = load_image("./andorra/fondos/5.jpg");
    //----------CUSTOM TOUR
    if (mundo >= 100 && mod_custom == 1 && odd(pixpangcd))
        png_fond = load_image("c:/PiXPang/custom/fondos/" + itoa(mundo - 99) + ".jpg");
    if (mundo >= 100 && mod_custom == 1 && pixpangcd == 0)
        png_fond = load_image("./custom/fondos/" + itoa(mundo - 99) + ".jpg");
    if (png_fond < 1) png_fond = load_image("./fondos/" + itoa(rand(1, 42)) + ".jpg");
    spawn<Pon_fondo>(png_fond);
    co_await frame();
}

fx::Task Pon_fondo::run() {
    y = 260;
    z = 512;
    x = 400;
    graph = el_png;
    co_await frame();
    for (;;) {
        // Frame(100000000000): Fénix guarda el literal en 32 bits, 100000000000 mod 2^32.
        co_await frame(1215752192);
    }
}

fx::Task Input::run() {
    max_width -= text_width(0, prompt);
    entry = default_text;
    timer[4] = 0;
    for (;;) {
        if (scan_code == _backspace) {
            entry = substr(entry, 0, -2);
        }
        if (scan_code == _enter && timer[4] > 250) co_return;
        scan_code = 0;
        if (ascii >= 32 && text_width(0, entry) < max_width) {
            entry += chr(ascii);
            ascii = 0;
        }
        inputText = write(fnt1, x, y, 0, entry + prompt);
        co_await frame();
        delete_text(inputText);
    }
}
