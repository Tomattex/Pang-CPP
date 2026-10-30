// demo.pr-: modo demo (dos jugadores manejados por la máquina).
#include "game/game.hpp"

fx::Task Demo::run() {
    demo_obj1 = 0;
    demo_obj2 = 0;
    cont = 0;
    bolas = 0;
    p1_disparos[1] = 0;
    p2_disparos[1] = 0;
    modo_juego = -1;  // byte: queda en 255
    if (classic == 0) {
        if (ops.p1_personaje == 1) file_muneco1 = load_fpg("./fpg/chars1.fpg");
        if (ops.p1_personaje == 2) file_muneco1 = load_fpg("./fpg/chars2.fpg");
        if (ops.p1_personaje == 3) file_muneco1 = load_fpg("./fpg/chars3.fpg");
        if (ops.p1_personaje == 4) file_muneco1 = load_fpg("./fpg/chars4.fpg");
        if (ops.p1_personaje == 5) file_muneco1 = load_fpg("./fpg/chars5.fpg");
        if (ops.p1_personaje == 6) file_muneco1 = load_fpg("./fpg/chars6.fpg");
        if (ops.p1_personaje == 7) file_muneco1 = load_fpg("./fpg/chars7.fpg");
        // (original) para el jugador 2 solo se miran los personajes 1 a 5.
        if (ops.p2_personaje == 1) file_muneco2 = load_fpg("./fpg/chars1.fpg");
        if (ops.p2_personaje == 2) file_muneco2 = load_fpg("./fpg/chars2.fpg");
        if (ops.p2_personaje == 3) file_muneco2 = load_fpg("./fpg/chars3.fpg");
        if (ops.p2_personaje == 4) file_muneco2 = load_fpg("./fpg/chars4.fpg");
        if (ops.p2_personaje == 5) file_muneco2 = load_fpg("./fpg/chars5.fpg");
    }
    delete_text(all_text);
    spawn<Texto_demo>();
    spawn<Anim_global>();
    spawn<Grafico>(50, 550, 921, -3, 0, file_muneco1);
    spawn<Grafico>(751, 547, 922, -3, 0, file_muneco2);
    spawn<Personaje_demo1>();
    spawn<Personaje_demo2>();
    timer[3] = 0;
    if (ahora_toca == 0) {
        modo_juego = 1;
        p1_bolas = rand(0, 550);
        spawn<Fondos_panic>();
        spawn<Marcadores>();
        p1_arma = 1;
        p2_arma = 1;
        ready = 1;
        spawn<Musica>(1);
        while (timer[3] < 3000) {
            if ((timer[7] > 1500 || bolas < 1) &&
                (ganando == 0 && (ready == 1 && p1_bolas + p2_bolas < 599))) {
                timer[7] = 0;
                if (prisa == 1) {
                    prisa = 0;
                    timer[8] = 0;
                    spawn<Musica>(0);
                }
                // Fénix evalúa los argumentos de izquierda a derecha (C++ no lo garantiza).
                if (rand(0, 1) == 1) {
                    const int bola_x = rand(60, 740);
                    const int bola_lao = rand(0, 1);
                    spawn<Bola>(bola_x, 150, 5, bola_lao);
                } else {
                    const int bola_x = rand(60, 740);
                    const int bola_lao = rand(0, 1);
                    spawn<Bola>(bola_x, 150, 12, bola_lao);
                }
            }
            velocidad = 400 - (p1_bolas / 3 + p2_bolas / 3);
            if (zbolas < -200) zbolas = -1;
            if (key(_enter)) {
                modo_juego = 0;
                id_titulo = spawn<Titulo>();
            }
            if ((cocos < 3) & (rand(0, 2000) == 0)) {
                if (rand(0, 1) == 0) spawn<Cocodrilo>(rand(0, 1));
                else spawn<Volador>();
            }
            co_await frame();
        }
        modo_juego = 0;
        id_titulo = spawn<Titulo>();
    } else {
        modo_juego = 2;
        p1_arma = 1;
        p2_arma = 1;
        mundo = rand(0, tour_levels);
        spawn<Pon_pantalla>(mundo);
        spawn<Marcadores>();
        spawn<Readyando>();
        while (timer[3] < 3000) {
            if (bolas == 0) ganando = 1;
            else ganando = 0;
            if (zbolas < -200) zbolas = -1;
            if (key(_enter)) {
                modo_juego = 0;
                id_titulo = spawn<Titulo>();
            }
            if ((cocos < 3) & (rand(0, 2000) == 0)) {
                if (rand(0, 1) == 0) spawn<Cocodrilo>(rand(0, 1));
                else spawn<Volador>();
            }
            co_await frame();
        }
        modo_juego = 0;
        id_titulo = spawn<Titulo>();
    }
}

// (original) en personaje_demo1/2, get_dist() recibe la x de la bola en vez de un
// id de proceso: nunca es un id válido, así que get_dist() da siempre 0 y todas
// esas comparaciones son ciertas (el muñeco va hacia la bola y dispara en cuanto
// puede).

fx::Task Personaje_demo1::run() {
    int contator = 0;
    int estado = 0;  // 0:quieto 1: mueve 2:dispara
    int grav = 0;
    int anim = 0;
    graph = 501;
    x = 400;
    y = 456;
    z = 0;
    if (classic == 0) file = file_muneco1;
    alto = graphic_info(file, graph, g_height);
    y = 500 - (alto / 2);
    for (;;) {
        demo_obj1 = contator;
        if (exists(id_bolas[contator])) {
            if (get_dist(P(id_bolas[contator]).x) < 100) {
                if (P(id_bolas[contator]).x < x && get_dist(P(id_bolas[contator]).x) < 5) {
                    flags = 1;
                    x -= 4;
                    estado = 1;
                }
                if (P(id_bolas[contator]).x > x && get_dist(P(id_bolas[contator]).x) < 5) {
                    flags = 0;
                    x += 4;
                    estado = 1;
                }
                if ((((get_dist(P(id_bolas[contator]).x) < 15 && get_dist(P(id_bolas[contator]).x) > -15) &&
                      reloj == 0) ||
                     ((get_dist(P(id_bolas[contator]).x) < 5 && get_dist(P(id_bolas[contator]).x) > -5) &&
                      reloj == 1)) &&
                    !exists(p1_disparos[1])) {
                    p1_disparos[1] = spawn<Dispcab>(p1_arma, x - 3, y, 1);
                    graph = 506;
                    co_await frame(400);
                }
            }
        } else {
            contator++;
            estado = 0;
        }
        if (x > 755) x = 755;
        if (x < 45) x = 45;
        if (contator > 200) contator = 0;
        if (estado == 1) {
            if (graph > 506 || graph < 502) graph = 502;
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
        }
        if (exists(id_bolas[contator])) {
            if ((x - P(id_bolas[contator]).x < 3 && x - P(id_bolas[contator]).x > -3) ||
                (P(id_bolas[contator]).x - x < 3 && P(id_bolas[contator]).x - x > -3)) {
                graph = 501;
            }
        }
        if (estado == 0) graph = 501;
        if (p1_muere == 1) {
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
                co_await frame();
            }
            y = 500 - (alto / 2);
            grav = 0;
            p1_muere = 0;
        }
        while (ganando == 1) {
            graph = 507;
            co_await frame();
        }
        co_await frame();
    }
}

fx::Task Personaje_demo2::run() {
    int contator = 0;
    int estado = 0;  // 0:quieto 1: mueve 2:dispara
    int grav = 0;
    int anim = 0;
    graph = 551;
    x = 400;
    z = 1;
    if (classic == 0) file = file_muneco2;
    alto = graphic_info(file, graph, g_height);
    y = 500 - (alto / 2);
    for (;;) {
        demo_obj2 = contator;
        if (exists(id_bolas[contator]) && demo_obj2 != demo_obj1) {
            if (get_dist(P(id_bolas[contator]).x) < 100) {
                if (P(id_bolas[contator]).x < x && get_dist(P(id_bolas[contator]).x) < 5) {
                    flags = 1;
                    x -= 4;
                    estado = 1;
                }
                if (P(id_bolas[contator]).x > x && get_dist(P(id_bolas[contator]).x) < 5) {
                    flags = 0;
                    x += 4;
                    estado = 1;
                }
                if ((((get_dist(P(id_bolas[contator]).x) < 15 && get_dist(P(id_bolas[contator]).x) > -15) &&
                      reloj == 0) ||
                     ((get_dist(P(id_bolas[contator]).x) < 5 && get_dist(P(id_bolas[contator]).x) > -5) &&
                      reloj == 1)) &&
                    !exists(p2_disparos[1])) {
                    p2_disparos[1] = spawn<Dispcab3>(p2_arma, x - 3, y, 1);
                    graph = 556;
                    co_await frame(400);
                }
            }
        } else {
            contator++;
            estado = 0;
        }
        if (x > 755) x = 755;
        if (x < 45) x = 45;
        if (contator > 200) contator = 0;
        if (estado == 1) {
            if (graph > 556 || graph < 552) graph = 552;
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
        }
        if (exists(id_bolas[contator])) {
            if ((x - P(id_bolas[contator]).x < 3 && x - P(id_bolas[contator]).x > -3) ||
                (P(id_bolas[contator]).x - x < 3 && P(id_bolas[contator]).x - x > -3)) {
                graph = 551;
            }
        }
        if (estado == 0) graph = 551;
        if (p2_muere == 1) {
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
                co_await frame();
            }
            y = 500 - (alto / 2);
            grav = 0;
            p2_muere = 0;
        }
        while (ganando == 1) {
            graph = 557;
            co_await frame();
        }
        co_await frame();
    }
}

fx::Task Texto_demo::run() {
    int texto = 0;
    x = 400;
    y = 260;
    set_text_color(color_texto[0]);
    texto = write(fnt1, x, y, 4, "DEMO");
    for (;;) {
        delete_text(texto);
        co_await frame(3000);
        set_text_color(color_texto[0]);
        texto = write(fnt1, x, y, 4, "DEMO");
        co_await frame(5000);
    }
}
