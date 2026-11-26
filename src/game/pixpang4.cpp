// pixpang.prg, líneas 3369 al final: opciones, editor de pantallas, cocodrilo,
// volador, controladores, modo safari, transiciones, nubes y guardado del tour.
#include <initializer_list>
#include <optional>

#include "game/game.hpp"

namespace {

// Fénix OR / AND cuando los operandos tienen efectos (collision(), asignaciones):
// operación de bits, sin cortocircuito y evaluando de izquierda a derecha. Los
// elementos de una lista entre llaves se evalúan en orden; con | y & de C++ el
// orden de los operandos no está definido, y el de los collision() importa
// (comparten el recorrido de TYPE_SCAN).
int f_or(std::initializer_list<int> v) {
    int r = 0;
    for (const int e : v) r |= e;
    return r;
}

int f_and(std::initializer_list<int> v) {
    int r = -1;
    for (const int e : v) r &= e;
    return r;
}

}  // namespace

fx::Task Opciones::run() {
    int opcion = 0;
    [[maybe_unused]] int t_opc = 0;
    int txt1 = 0, txt2 = 0, txt3 = 0, txt4 = 0, txt5 = 0;
    int mano = 0;
    int txt_opmusic = 0;
    int txt_opsombras = 0;
    int txt_opsonido = 0;
    PartidaGuardada partidaguardada;
    int fotopartida = 0;

    spawn<Suena>(s8);
    graph = 905;
    x = 400;
    y = 300;
    ready = 0;
    size = 0;
    z = -254;
    if (ops.op_sombras == 1) alpha = 180;
    while (key(_esc)) {
        co_await frame();
    }
    for (size = 0; size <= 100; size += 5) co_await frame();
    set_text_color(color_texto[0]);
    txt1 = write(fnt1, 400, 200, 4, textos[28]);
    txt2 = write(fnt1, 400, 250, 4, textos[29]);
    txt3 = write(fnt1, 400, 300, 4, textos[30]);
    txt4 = write(fnt1, 400, 350, 4, textos[31]);
    txt5 = write(fnt1, 400, 400, 4, textos[32]);
    if (ops.op_sombras == 1) {
        set_text_color(color_texto[0]);
        txt_opsombras = write(fnt1, 550, 300, 4, textos[33]);
    } else {
        set_text_color(color_texto[0]);
        txt_opsombras = write(fnt1, 550, 300, 4, textos[34]);
    }
    if (ops.op_music == 1) {
        set_text_color(color_texto[0]);
        txt_opmusic = write(fnt1, 550, 250, 4, textos[33]);
    } else {
        set_text_color(color_texto[0]);
        txt_opmusic = write(fnt1, 550, 250, 4, textos[34]);
    }
    if (ops.op_sonido == 1) {
        set_text_color(color_texto[0]);
        txt_opsonido = write(fnt1, 550, 350, 4, textos[33]);
    } else {
        set_text_color(color_texto[0]);
        txt_opsonido = write(fnt1, 550, 350, 4, textos[34]);
    }
    mano = spawn<Grafico>(250, 280, 702, -2, 0, 0);
    do {
        ready = 0;
        if (ops.op_sombras == 1) alpha = 180;
        else alpha = 255;
        if (key(_down) && !key(_up)) {
            spawn<Suena>(s9);
            while (key(_down)) co_await frame();
            opcion++;
            if (opcion == 5) opcion = 0;
        }
        if (key(_up) && !key(_down)) {
            spawn<Suena>(s9);
            while (key(_up)) co_await frame();
            opcion--;
            if (opcion == -1) opcion = 4;
        }
        signal(mano, s_kill);
        if (opcion == 0) mano = spawn<Grafico>(200, 200, 702, -256, 0, 0);
        if (opcion == 1) mano = spawn<Grafico>(200, 250, 702, -256, 0, 0);
        if (opcion == 2) mano = spawn<Grafico>(200, 300, 702, -256, 0, 0);
        if (opcion == 3) mano = spawn<Grafico>(200, 350, 702, -256, 0, 0);
        if (opcion == 4) mano = spawn<Grafico>(200, 400, 702, -256, 0, 0);
        if (key(_enter) || key(_space) || key(_control)) {
            spawn<Suena>(s2);
            while (key(_enter)) co_await frame();
            if (opcion == 0) break;
            if (opcion == 1) {
                if (ops.op_music == 1) {
                    ops.op_music = 0;
                    spawn<Musica>(-1);
                } else {
                    ops.op_music = 1;
                    timer[8] = 0;
                    spawn<Musica>(0);
                }
                if (modo_juego == 2) {
                    if (mundo < 6) spawn<Musica>(1);
                    if (mundo >= 6 && mundo < 12) spawn<Musica>(2);
                    if (mundo >= 12 && mundo < 19) spawn<Musica>(3);
                    if (mundo >= 19) spawn<Musica>(4);
                }
            }
            if (opcion == 2) {
                if (ops.op_sombras == 1) ops.op_sombras = 0;
                else ops.op_sombras = 1;
            }
            if (opcion == 3) {
                if (ops.op_sonido == 1) ops.op_sonido = 0;
                else ops.op_sonido = 1;
            }
            if (opcion == 4) break;
        }
        delete_text(txt_opmusic);
        delete_text(txt_opsombras);
        delete_text(txt_opsonido);
        if (ops.op_sombras == 1) {
            set_text_color(color_texto[0]);
            txt_opsombras = write(fnt1, 550, 300, 4, textos[33]);
        } else {
            set_text_color(color_texto[0]);
            txt_opsombras = write(fnt1, 550, 300, 4, textos[34]);
        }
        if (ops.op_music == 1) {
            set_text_color(color_texto[0]);
            txt_opmusic = write(fnt1, 550, 250, 4, textos[33]);
        } else {
            set_text_color(color_texto[0]);
            txt_opmusic = write(fnt1, 550, 250, 4, textos[34]);
        }
        if (ops.op_sonido == 1) {
            set_text_color(color_texto[0]);
            txt_opsonido = write(fnt1, 550, 350, 4, textos[33]);
        } else {
            set_text_color(color_texto[0]);
            txt_opsonido = write(fnt1, 550, 350, 4, textos[34]);
        }
        co_await frame();
    } while (!(ganando == 1));
    signal(mano, s_kill);
    delete_text(txt1);
    delete_text(txt2);
    delete_text(txt3);
    delete_text(txt4);
    delete_text(txt5);
    delete_text(txt_opmusic);
    delete_text(txt_opsombras);
    delete_text(txt_opsonido);
    for (size = 100; size >= 0; size -= 3) co_await frame();
    if (odd(op_guardar)) {
        if (odd(pixpangcd)) {
            save("c:/PiXPang/opciones.dat", ops);
        } else {
            save("./opciones.dat", ops);
        }
    }
    if (opcion == 4) {
        if (is_playing_cd()) stop_cd();
        if (modo_juego == 2) {
            partidaguardada.pgpuntos[0] = p1_puntos;
            partidaguardada.pgpuntos[1] = p2_puntos;
            partidaguardada.pgplayers = players;
            partidaguardada.pgmundo = mundo;
            partidaguardada.pgvidas[0] = p1_vidas;
            partidaguardada.pgvidas[1] = p2_vidas;
            fotopartida = get_screen();
            write(fnt1, 400, 300, 4, "Saliendo...");
            co_await frame();
            if (odd(op_guardar)) {
                if (odd(pixpangcd)) {
                    save("c:/PiXPang/partida.dat", partidaguardada);
                    save_png(0, fotopartida, "c:/PiXPang/partida.png");
                } else {
                    save("./partida.dat", partidaguardada);
                    save_png(0, fotopartida, "./partida.png");
                }
            }
        }
        co_await frame();
        if (modo_juego == 0) fx::exit(0, 0);
        else spawn<Titulo>();
    }
    ready = 1;
}

fx::Task Coloca_raton::run() {
    int tipo = 1;
    int cont_bloque = 0;
    int regalo = 0;
    int bloque_o_bola = 1;
    int lado_bola = 0;
    int ids_graficos[200 + 1] = {};

    time_puesto = 90;
    z = -3;
    raton = 1;
    co_await frame();
    write_int(fnt1, 0, 0, 0, &cont_bloque, id());
    write_int(fnt1, 450, 539, 4, &time_puesto);
    write_int(fnt1, 800, 0, 2, &regalo, id());
    for (;;) {
        if (x < 400) lado_bola = 0;
        else lado_bola = 1;
        x = mouse.x;
        y = mouse.y;
        if (key(_down) && time_puesto > 40) {
            time_puesto -= 10;
            while (key(_down)) co_await frame();
        }
        if (key(_up) && time_puesto < 250) {
            time_puesto += 10;
            while (key(_up)) co_await frame();
        }
        if (key(_left) && regalo > 0) {
            while (key(_left)) co_await frame();
            regalo--;
        }
        if (key(_right) && regalo < 11) {
            while (key(_right)) co_await frame();
            regalo++;
        }
        // regalo=rand(0,13);
        if (tipo < 110 || tipo > 113) size = 100;
        if (tipo == 1) graph = 427;
        if (tipo == 2) graph = 428;
        if (tipo == 3) graph = 429;
        if (tipo == 4) graph = 430;
        if (tipo == 5) graph = 431;
        if (tipo == 6) graph = 432;
        if (tipo == 7) graph = 433;
        if (tipo == 8) graph = 434;
        if (tipo == 9) graph = 435;
        if (tipo == 10) graph = 436;
        if (tipo == 11) graph = 437;
        if (tipo == 12) graph = 438;
        if (tipo == 101) graph = 701;
        if (tipo == 102) graph = 702;
        if (tipo == 103) graph = 703;
        if (tipo == 104) graph = 704;
        if (tipo == 105) graph = 705;
        if (tipo == 106) graph = 711;
        if (tipo == 107) graph = 713;
        if (tipo == 108) graph = 715;
        if (tipo == 109) graph = 716;
        if (tipo == 110) {
            graph = 801;
            size = 33;
        }
        if (tipo == 111) {
            graph = 801;
            size = 66;
        }
        if (tipo == 112) {
            graph = 801;
            size = 100;
        }
        if (tipo == 113) graph = 717;
        if (tipo == 114) graph = 718;
        if (tipo == 115) graph = 719;
        if (tipo == 116) graph = 720;
        if (tipo == 117) graph = 721;
        if (tipo == 118) tipo = 119;
        if (tipo == 119) graph = 723;
        if (tipo == 120) graph = 724;
        if (tipo == 121) graph = 725;
        if (tipo == 122) graph = 726;

        if (key(_space)) {
            while (key(_space)) co_await frame();
            if (bloque_o_bola == 1) {
                tipo = 101;
                bloque_o_bola = 0;
            } else {
                bloque_o_bola = 1;
                tipo = 1;
            }
        }
        // (original) mata ids_graficos[cont_bloque], la casilla siguiente a la
        // última colocada: el primer "deshacer" no quita nada de la pantalla.
        // Con cont_bloque==0 lo deja en -1.
        if (key(_z) && cont_bloque >= 0) {
            signal(ids_graficos[cont_bloque], s_kill);
            cont_bloque--;
            while (key(_z)) co_await frame();
        }
        if (mouse.right == 1) {
            if ((tipo < 12 && bloque_o_bola == 1) || (tipo < 122 && bloque_o_bola == 0)) {
                tipo++;
            } else {
                if (bloque_o_bola == 1) tipo = 1;
                else tipo = 101;
            }
            while (mouse.right == 1) co_await frame();
        }
        if (mouse.left == 1) {
            // (original) con cont_bloque==-1 (ver la Z) el original escribe fuera
            // de ids_graficos y de pantalla.b*; aquí esas escrituras se omiten
            // (el bloque o la bola se crea igual).
            if (tipo < 100) {
                const int nuevo = spawn<Bloques>(x, y, regalo, tipo);
                if (cont_bloque >= 0) ids_graficos[cont_bloque] = nuevo;
            } else {
                const int nuevo = spawn<Bola>(x, y, tipo - 100, lado_bola);
                if (cont_bloque >= 0) ids_graficos[cont_bloque] = nuevo;
            }
            if (cont_bloque >= 0) {
                pantalla.bx[cont_bloque] = x;
                pantalla.by[cont_bloque] = y;
                pantalla.btipo[cont_bloque] = tipo;
                pantalla.br[cont_bloque] = regalo;
            }
            cont_bloque++;
            while (mouse.left == 1) co_await frame();
        }
        pantalla.btime = time_puesto;
        if (cont_bloque == 200) break;
        co_await frame();
    }
    raton = 0;
}

fx::Task Crear_pantalla::run() {
    int el_input = 0;

    ready = 0;
    matabolas = 0;
    dinamita = 0;
    p1_muere = 3;
    players = 1;
    mouse.graph = 0;
    p1_vidas = 2987;
    let_me_alone();
    put_screen(0, 1);
    spawn<Coloca_raton>();
    spawn<Anim_global>();
    delete_text(all_text);
    write(0, 0, 0, 0, textos[37]);
    write(0, 0, 8, 0, textos[38]);
    write(0, 0, 16, 0, textos[39]);
    write(0, 0, 24, 0, textos[40]);
    write(0, 0, 32, 0, textos[41]);
    write(0, 0, 40, 0, textos[42]);
    write(0, 0, 48, 0, textos[43]);
    for (;;) {
        if (key(_n)) {
            let_me_alone();
            load("./pantallas/cero.pang", pantalla);
            while (key(_n)) co_await frame();
            spawn<Coloca_raton>();
            spawn<Anim_global>();
        }
        if (key(_p)) {
            let_me_alone();
            spawn<Pon_pantalla>(-2);
            spawn<Anim_global>();
            p1_muere = 0;
            id_p1 = spawn<Muneco1>();
            p1_arma = 2;
            p1_disparos[1] = 0;
            p1_disparos[2] = 0;
            spawn<Escenario>();
            delete_text(all_text);
            ready = 1;
            spawn<Itemreloj>(3);
        }
        if (key(_l)) {
            let_me_alone();
            spawn<Pon_pantalla>(-1);
            spawn<Anim_global>();
            while (key(_l)) co_await frame();
            while (!key(_enter)) co_await frame();
            delete_text(all_text);
            spawn<Coloca_raton>();
        }
        if (key(_s)) {
            el_input = spawn<Input>(100, 560, 256, "pant1");
            while (!key(_enter)) {
                co_await frame();
            }
            while (!key(_enter)) {
                co_await frame();
            }
            delete_text(all_text);
            if (odd(pixpangcd)) {
                save("c:/PiXPang/pantallas/" + entry + ".pang", pantalla);
            } else {
                save("./pantallas/" + entry + ".pang", pantalla);
            }
            while (key(_enter)) co_await frame();
            write(0, 0, 0, 0, "S - Guardar");
            write(0, 0, 8, 0, "L - Cargar");
            write(0, 0, 16, 0, "N - Borrar");
            write(0, 0, 24, 0, "Esc - Salir");
            write(0, 0, 32, 0, "Raton Izq - Coloca");
            write(0, 0, 40, 0, "Raton Der - Siguiente tipo");
            write(0, 0, 48, 0, "Espacio - Elige bola/bloque");
            // (original) argumentos al revés: es signal(0, el_input), que no
            // afecta a ningún proceso; el Input no se mata.
            signal(s_kill, el_input);
        }
        if (key(_esc)) {
            let_me_alone();
            modo_juego = 0;
            id_titulo = spawn<Titulo>();
        }
        co_await frame();
    }
}

fx::Task Pon_pantalla::run() {
    int cont_bloque = 0;
    int tipo = 0;
    int regalo = 0;
    int lado_bola = 0;
    [[maybe_unused]] int el_input = 0;

    while (key(_enter)) co_await frame();
    if (mundo == 4) jefe = 2;
    if (mundo == 9) jefe = 3;
    if (mundo == 14) jefe = 4;
    if (mundo == 19) jefe = 5;
    if (mundo == 79) jefe = 6;
    if (num == -1) {
        el_input = spawn<Input>(100, 560, 256, "pant1");
        while (!key(_enter)) {
            co_await frame();
        }
        delete_text(all_text);
        if (odd(pixpangcd)) {
            load("c:/PiXPang/pantallas/" + entry + ".pang", pantalla);
        } else {
            load("./pantallas/" + entry + ".pang", pantalla);
        }
    }
    if ((num >= 0 && num < 100) && jefe == 0) load("./tour/" + itoa(num) + ".pang", pantalla);
    if (jefe != 0) load("./tour/mostro.pang", pantalla);
    //----------ENGLAND TOUR
    if (num == 100 && mod_england == 1) load("./england/tour/eng1.pang", pantalla);
    if (num == 101 && mod_england == 1) load("./england/tour/eng2.pang", pantalla);
    if (num == 102 && mod_england == 1) load("./england/tour/eng3.pang", pantalla);
    if (num == 103 && mod_england == 1) load("./england/tour/eng4.pang", pantalla);
    //----------ANDORRA TOUR
    if (num == 100 && mod_andorra == 1) load("./andorra/tour/and1.pang", pantalla);
    if (num == 101 && mod_andorra == 1) load("./andorra/tour/and2.pang", pantalla);
    if (num == 102 && mod_andorra == 1) load("./andorra/tour/and3.pang", pantalla);
    if (num == 103 && mod_andorra == 1) load("./andorra/tour/and4.pang", pantalla);
    if (num == 104 && mod_andorra == 1) load("./andorra/tour/and5.pang", pantalla);
    //----------CUSTOM TOUR
    if (num >= 100 && mod_custom == 1 && odd(pixpangcd))
        load("c:/PiXPang/custom/tour/" + itoa(num - 99) + ".pang", pantalla);
    if (num >= 100 && mod_custom == 1 && pixpangcd == 0) load("./custom/tour/" + itoa(num - 99) + ".pang", pantalla);
    if (jefe == 0) spawn<Fondos_tour>();
    while (cont_bloque < 200) {
        x = pantalla.bx[cont_bloque];
        y = pantalla.by[cont_bloque];
        regalo = pantalla.br[cont_bloque];
        tipo = pantalla.btipo[cont_bloque];
        if (x < 400) lado_bola = 0;
        else lado_bola = 1;
        if (tipo < 100) spawn<Bloques>(x, y, regalo, tipo);
        else spawn<Bola>(x, y, tipo - 100, lado_bola);
        co_await frame();
        cont_bloque++;
    }
    time_puesto = pantalla.btime;
    if (num != -1) spawn<Tiempo>(pantalla.btime);
    p1_muere = 0;
    p2_muere = 0;
}

fx::Task Cocodrilo::run() {  // a quien no le guste que no explote que se joda xD
    [[maybe_unused]] int id_bola = 0;
    int cont_giros = 0;
    int grav = 0;
    int id_disp = 0;

    cocos++;
    if (lado == 0) {
        x = 0;
        flags = 1;
    } else {
        x = 800;
        flags = 0;
    }
    y = 466;
    z = -2;
    do {
        while (ready == 0 || reloj == 1) co_await frame();
        if (ganando == 1) break;
        if (animglobal < 15) graph = 312;
        if (animglobal >= 15 && animglobal < 30) graph = 311;
        if (animglobal >= 30 && animglobal < 45) graph = 310;
        if (animglobal >= 45) graph = 311;
        if (lado == 0) x += 2;
        else x -= 2;
        if (x >= 770 && lado == 0 && cont_giros < 3) {
            cont_giros++;
            lado = 1;
            if (cheto_borracho == 1) flags = 1;
            else flags = 0;
        }
        if (x <= 30 && lado == 1 && cont_giros < 3) {
            cont_giros++;
            lado = 0;
            if (cheto_borracho == 1) flags = 0;
            else flags = 1;
        }
        if (x > 850 || x < -50) co_return;  // (original) sale sin descontar cocos
        co_await frame();
        // Until: se evalúan todos los collision() en orden. El último paréntesis
        // es id_disp=(dispcab OR dispcab2 OR dispcab3 OR dispcab4), así que al
        // final id_disp solo vale algo si tocó un dispcab*.
    } while (!odd(f_or({collision<Disp_saf>(), (id_disp = collision<Cachodisp>()),
                        (id_disp = collision<Cachodisp2>()), (id_disp = collision<Cachodisp3>()),
                        (id_disp = collision<Cachodisp4>()),
                        (id_disp = f_or({collision<Dispcab>(), (id_disp = collision<Dispcab2>()),
                                         (id_disp = collision<Dispcab3>()), (id_disp = collision<Dispcab4>())}))})));
    if (odd(f_and({f_or({collision<Cachodisp>(), collision<Dispcab>()}),
                   f_or({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
        signal(p1_disparos[1], s_kill);
        p1_disparos[1] = 0;
        signal(p1_disparos[2], s_kill);
        p1_disparos[2] = 0;
    } else {
        if (p1_arma == 4) signal(id_disp, s_kill);
        if (odd(f_or({collision<Cachodisp>(), collision<Dispcab>()}))) {
            signal(p1_disparos[1], s_kill);
            p1_disparos[1] = 0;
        }
        if (odd(f_or({collision<Cachodisp2>(), collision<Dispcab2>()}))) {
            signal(p1_disparos[2], s_kill);
            p1_disparos[2] = 0;
        }
    }
    if (odd(f_and({f_or({collision<Cachodisp3>(), collision<Dispcab3>()}),
                   f_or({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
        signal(p2_disparos[1], s_kill);
        p2_disparos[1] = 0;
        signal(p2_disparos[2], s_kill);
        p2_disparos[2] = 0;
    } else {
        if (p2_arma == 4) signal(id_disp, s_kill);
        // (original) mira los disparos del jugador 1 (cachodisp/dispcab) para
        // borrar los del jugador 2.
        if (odd(f_or({collision<Cachodisp>(), collision<Dispcab>()}))) {
            signal(p2_disparos[1], s_kill);
            p2_disparos[1] = 0;
        }
        if (odd(f_or({collision<Cachodisp2>(), collision<Dispcab2>()}))) {
            signal(p2_disparos[2], s_kill);
            p2_disparos[2] = 0;
        }
    }
    grav = rand(100, 200);
    while (y < 480) {
        if (ops.op_sombras == 1) spawn<Sombra>(graph, x, y, flags, 1);
        if (flags == 0) {
            x += 12;
            angle += 60000;
        }
        if (flags == 1) {
            x -= 12;
            angle += 60000;
        }
        if (x >= 755) flags = 1;
        if (x <= 45) flags = 0;
        grav -= 5;
        y -= grav / 10;
        co_await frame();
    }
    cocos--;
}

fx::Task Volador::run() {
    int inercia = 0;
    int y_destino = 0;
    int y_destino_final = 0;
    int lado = 0;
    int id_disp = 0;

    graph = 300;
    x = rand(100, 500);
    z = -2;
    cocos++;
    y_destino_final = rand(100, 400);
    do {
        flags = lado;
        while (ready == 0 || reloj == 1) co_await frame();
        while ((y < y_destino) & (y < y_destino_final) & !collision<Bola>()) {
            inercia += 3;
            y += inercia / 2;
            if (lado == 1) x += inercia * 2;
            else x -= inercia * 2;
            if (animglobal < 15) {
                graph = 300;
            }
            if (animglobal > 14 && animglobal < 30) {
                graph = 301;
            }
            if (animglobal > 29 && animglobal < 45) {
                graph = 300;
            }
            if (animglobal > 44 && animglobal < 60) {
                graph = 301;
            }
            co_await frame(400);
        }
        inercia = 0;
        if (lado == 1) x++;
        else x--;
        if (collision<Bola>()) {
            if (lado == 1) {
                while (x < 850) {
                    x += 5;
                    if (animglobal < 15) {
                        graph = 300;
                    }
                    if (animglobal > 14 && animglobal < 30) {
                        graph = 301;
                    }
                    if (animglobal > 29 && animglobal < 45) {
                        graph = 300;
                    }
                    if (animglobal > 44 && animglobal < 60) {
                        graph = 301;
                    }
                    co_await frame();
                }

            } else {
                // (original) x+=5 con la condición x>-50: se va volando hacia la
                // derecha para siempre y nunca llega al cocos-- ni termina.
                while (x > -50) {
                    x += 5;
                    if (animglobal < 15) {
                        graph = 300;
                    }
                    if (animglobal > 14 && animglobal < 30) {
                        graph = 301;
                    }
                    if (animglobal > 29 && animglobal < 45) {
                        graph = 300;
                    }
                    if (animglobal > 44 && animglobal < 60) {
                        graph = 301;
                    }
                    co_await frame();
                }
            }
            cocos--;
            co_return;
        }
        y_destino = y + 30;
        if (animglobal < 30) {
            graph = 300;
        } else {
            graph = 301;
        }
        if (lado == 1 && (animglobal == 60 || y < y_destino_final)) {
            lado = 0;
        } else if (lado == 0 && (animglobal == 60 || y < y_destino_final)) {
            lado = 1;
        }
        co_await frame();
        // Until: igual que en cocodrilo (todos los collision(), en orden).
    } while (!odd(f_or({collision<Disp_saf>(), (id_disp = collision<Cachodisp>()),
                        (id_disp = collision<Cachodisp2>()), (id_disp = collision<Cachodisp3>()),
                        (id_disp = collision<Cachodisp4>()),
                        (id_disp = f_or({collision<Dispcab>(), (id_disp = collision<Dispcab2>()),
                                         (id_disp = collision<Dispcab3>()), (id_disp = collision<Dispcab4>())}))})));
    if (odd(f_and({f_or({collision<Cachodisp>(), collision<Dispcab>()}),
                   f_or({collision<Cachodisp2>(), collision<Dispcab2>()})}))) {
        signal(p1_disparos[1], s_kill);
        p1_disparos[1] = 0;
        signal(p1_disparos[2], s_kill);
        p1_disparos[2] = 0;
    } else {
        if (p1_arma == 4) signal(id_disp, s_kill);
        if (odd(f_or({collision<Cachodisp>(), collision<Dispcab>()}))) {
            signal(p1_disparos[1], s_kill);
            p1_disparos[1] = 0;
        }
        if (odd(f_or({collision<Cachodisp2>(), collision<Dispcab2>()}))) {
            signal(p1_disparos[2], s_kill);
            p1_disparos[2] = 0;
        }
    }
    if (odd(f_and({f_or({collision<Cachodisp3>(), collision<Dispcab3>()}),
                   f_or({collision<Cachodisp4>(), collision<Dispcab4>()})}))) {
        signal(p2_disparos[1], s_kill);
        p2_disparos[1] = 0;
        signal(p2_disparos[2], s_kill);
        p2_disparos[2] = 0;
    } else {
        if (p2_arma == 4) signal(id_disp, s_kill);
        // (original) mira los disparos del jugador 1 (cachodisp/dispcab) para
        // borrar los del jugador 2.
        if (odd(f_or({collision<Cachodisp>(), collision<Dispcab>()}))) {
            signal(p2_disparos[1], s_kill);
            p2_disparos[1] = 0;
        }
        if (odd(f_or({collision<Cachodisp2>(), collision<Dispcab2>()}))) {
            signal(p2_disparos[2], s_kill);
            p2_disparos[2] = 0;
        }
    }
    cocos--;
    while (size > 0) {
        size = -5;  // (original) "=" en vez de "-=": el bucle da una sola vuelta
        angle += 25000;
        co_await frame();
    }
}

fx::Task Logos::run() {
    let_me_alone();
    delete_text(all_text);
    spawn<Panreyes1>();
    co_return;
}

fx::Task Controlador_player1::run() {
    int distancia = 0;
    int rata = 0;
    [[maybe_unused]] int gamepads = 0;

    mouse.graph = 0;

    for (;;) {
        x = P(father).x;
        y = P(father).y;
        while (ready == 0) co_await frame();
        if (ops.p1_control == 0) {  // teclado
            if (key(_left)) botones.p1[0] = 1;
            else botones.p1[0] = 0;
            if (key(_right)) botones.p1[1] = 1;
            else botones.p1[1] = 0;
            if (key(_up)) botones.p1[2] = 1;
            else botones.p1[2] = 0;
            if (key(_down)) botones.p1[3] = 1;
            else botones.p1[3] = 0;
            if (key(_control) || key(_space)) botones.p1[4] = 1;
            else botones.p1[4] = 0;
            if (key(_z)) botones.p1[5] = 1;
            else botones.p1[5] = 0;
        }
        if (ops.p1_control == 1) {  // raton
            if (raton == 0) {
                raton = 1;
                rata = spawn<Puntero_raton>();
            }
            // (original) get_distx(0, id) devuelve el propio id (0 si rata no se
            // asignó porque raton ya valía 1), no una distancia.
            distancia = get_distx(0, rata);
            if (P(father).x > mouse.x + 7 && distancia > 10) botones.p1[0] = 1;
            else botones.p1[0] = 0;
            if (P(father).x < mouse.x - 7 && distancia > 10) botones.p1[1] = 1;
            else botones.p1[1] = 0;
            if (mouse.right) {
                botones.p1[0] = 0;
                botones.p1[1] = 0;
            }
            if (mouse.right && P(father).y > mouse.y) botones.p1[2] = 1;
            else botones.p1[2] = 0;
            if (mouse.right && P(father).y < mouse.y) botones.p1[3] = 1;
            else botones.p1[3] = 0;
            if (mouse.left) botones.p1[4] = 1;
            else botones.p1[4] = 0;
            if (mouse.middle) botones.p1[5] = 1;
            else botones.p1[5] = 0;
        }
        if (ops.p1_control == 2) {  // joystick

            if (get_joy_position(0) < -10000) botones.p1[0] = 1;
            else botones.p1[0] = 0;
            if (get_joy_position(0) > 10000) botones.p1[1] = 1;
            else botones.p1[1] = 0;
            if (get_joy_position(1) < -7500) botones.p1[2] = 1;
            else botones.p1[2] = 0;
            if (get_joy_position(1) > 7500) botones.p1[3] = 1;
            else botones.p1[3] = 0;
            if (get_joy_button(0) || get_joy_button(1)) botones.p1[4] = 1;
            else botones.p1[4] = 0;
            if (get_joy_button(2) || get_joy_button(3)) botones.p1[5] = 1;
            else botones.p1[5] = 0;
        }
        co_await frame();
    }
}

fx::Task Controlador_player2::run() {
    int distancia = 0;
    int rata = 0;

    for (;;) {
        x = P(father).x;
        y = P(father).y;
        while (ready == 0) co_await frame();
        // (online) player 2 plays on the other machine, with its keyboard or
        // joystick: key() and get_joy_*() read that machine's. Once the session
        // is over nobody controls them.
        int control = ops.p2_control;
        std::optional<fx::input::SecondPlayer> remote;
        if (p2_online) {
            control = fx::net::active() ? fx::net::guest_control() : -1;
            remote.emplace();
            for (int& boton : botones.p2) boton = 0;
        }
        if (control == 0) {  // teclado
            if (key(_left)) botones.p2[0] = 1;
            else botones.p2[0] = 0;
            if (key(_right)) botones.p2[1] = 1;
            else botones.p2[1] = 0;
            if (key(_up)) botones.p2[2] = 1;
            else botones.p2[2] = 0;
            if (key(_down)) botones.p2[3] = 1;
            else botones.p2[3] = 0;
            if (key(_control) || key(_space)) botones.p2[4] = 1;
            else botones.p2[4] = 0;
            if (key(_z)) botones.p2[5] = 1;
            else botones.p2[5] = 0;
        }
        if (control == 1) {  // raton
            if (raton == 0) {
                raton = 1;
                rata = spawn<Puntero_raton>();
            }
            // (original) get_distx(0, id): ver controlador_player1.
            distancia = get_distx(0, rata);
            if (P(father).x > mouse.x + 7 && distancia > 10) botones.p2[0] = 1;
            else botones.p2[0] = 0;
            if (P(father).x < mouse.x - 7 && distancia > 10) botones.p2[1] = 1;
            else botones.p2[1] = 0;
            if (mouse.right) {
                botones.p2[0] = 0;
                botones.p2[1] = 0;
            }
            if (mouse.right && P(father).y > mouse.y) botones.p2[2] = 1;
            else botones.p2[2] = 0;
            if (mouse.right && P(father).y < mouse.y) botones.p2[3] = 1;
            else botones.p2[3] = 0;
            if (mouse.left) botones.p2[4] = 1;
            else botones.p2[4] = 0;
            if (mouse.middle) botones.p2[5] = 1;
            else botones.p2[5] = 0;
        }
        if (control == 2) {  // joystick
            if (get_joy_position(0) < -10000) botones.p2[0] = 1;
            else botones.p2[0] = 0;
            if (get_joy_position(0) > 10000) botones.p2[1] = 1;
            else botones.p2[1] = 0;
            if (get_joy_position(1) < -7500) botones.p2[2] = 1;
            else botones.p2[2] = 0;
            if (get_joy_position(1) > 7500) botones.p2[3] = 1;
            else botones.p2[3] = 0;
            if (get_joy_button(0) || get_joy_button(1)) botones.p2[4] = 1;
            else botones.p2[4] = 0;
            if (get_joy_button(2) || get_joy_button(3)) botones.p2[5] = 1;
            else botones.p2[5] = 0;
        }
        remote.reset();  // (online) not across the frame
        co_await frame();
    }
}

fx::Task Modo_safari::run() {
    int bolas_restantes = 0;
    int texto_1[1 + 1] = {};
    int texto_2[1 + 1] = {};

    if (ops.p1_personaje == 1) file = load_fpg("./fpg/chars1.fpg");
    if (ops.p1_personaje == 2) file = load_fpg("./fpg/chars2.fpg");
    if (ops.p1_personaje == 3) file = load_fpg("./fpg/chars3.fpg");
    if (ops.p1_personaje == 4) file = load_fpg("./fpg/chars4.fpg");
    if (ops.p1_personaje == 5) file = load_fpg("./fpg/chars5.fpg");
    if (ops.p1_personaje == 6) file = load_fpg("./fpg/chars6.fpg");
    if (ops.p1_personaje == 7) file = load_fpg("./fpg/chars7.fpg");
    modo_juego = 3;
    partida_empieza();  // (online) a game starts
    jefe = 0;
    bolas = 0;
    delete_text(all_text);
    start_scroll(0, 0, fondo_safari, 0, 0, 1);
    scroll[0].camera = id();
    x = 400;
    ctype = c_scroll;
    p1_disparos[0] = 0;
    p1_muere = 0;
    bolas = 0;
    spawn<Marcadores>();
    while (key(_enter)) co_await frame();
    spawn<Queco_safari>();
    spawn<Anim_global>();
    spawn<Readyando>();
    set_text_color(color_texto[0]);
    texto_1[0] = write(fnt1, 30, 80, 0, textos[44]);
    texto_2[0] = write_int(fnt1, 120, 112, 0, &bolas_restantes, id());
    transicion = 0;
    for (;;) {
        if ((cocos < 3) & ((rand(0, 2000) == 0) | key(_c))) {
            if (rand(0, 1) == 0) spawn<Cocodrilo>(1);
            else spawn<Volador>();
        }
        bolas_restantes = 128 - p1_bolas;
        velocidad = 300 - (p1_bolas / 4);
        if (bolas < 6 && p1_bolas != 128 && jefe == 0) spawn<Bola_saf>(rand(0, 9), 1000, 300);
        if (p1_bolas >= 128 && jefe == 0) {
            delete_text(texto_1[0]);
            delete_text(texto_1[1]);  // (original) texto_1[1] vale 0 (all_text): borra todos los textos
            delete_text(texto_2[0]);
            delete_text(texto_2[1]);
            bolas = static_cast<uint8_t>(1000);  // bolas es byte: queda en 232
            spawn<Jefe_saf>();
        }
        if (ready == 1) x += 2;
        if (p1_muere == 2) {
            if (p1_vidas > 0) {
                ready = 0;
                p1_disparos[0] = 0;
                p1_muere = 0;
                spawn<Queco_safari>();
                spawn<Readyando>();
                spawn<Vidasp1>();
            } else {
                stop_scroll(0);
                let_me_alone();
                spawn<Gameover>();
            }
            velocidad = 200 - (p1_bolas);
        }
        if (pixpangcd == 1 && timer[8] > 13100 && ops.op_music == 1) {
            timer[8] = 0;
            spawn<Musica>(0);
        }
        co_await frame(velocidad);
    }
}

fx::Task Puntero_raton::run() {
    int tamano = 0;
    int txt_bola = 0;
    int escribido = 0;
    int angulo_raton = 0;
    [[maybe_unused]] int id_bola = 0;
    int mousexant = 0;
    int mouseyant = 0;

    mouse.graph = 0;
    graph = 517;
    z = -255;
    while (modo_juego == 3) {
        while (ready == 0) co_await frame();
        x = mouse.x;
        y = mouse.y;
        if (tamano == 1) size++;
        else size--;
        if (size == 70) tamano = 0;
        if (size == 50) tamano = 1;
        if (!collision<Bola_saf>()) {
            angulo_raton = fget_angle(P(father).x, P(father).y, x, y);
        } else {
            angle += 18000;
        }
        angle = angulo_raton;
        if (escribido == 1) delete_text(txt_bola);
        if (collision<Bola_saf>()) {
            txt_bola = write(0, x, y, 4, textos[45]);
            escribido = 1;
            size = 100;
            tamano = 0;
            flags = 0;
        }
        co_await frame();
    }
    while (modo_juego == 2 || modo_juego == 1) {
        if (mousexant != mouse.x || mouseyant != mouse.y) {
            alpha = 255;
        } else {
            if (alpha > 1) alpha -= 2;
        }
        mousexant = mouse.x;
        mouseyant = mouse.y;
        x = mouse.x;
        y = mouse.y;
        angulo_raton = fget_angle(P(father).x, P(father).y, x, y);
        angle = angulo_raton;
        co_await frame();
    }
}

fx::Task Queco_safari::run() {
    int anim = 0;
    int ratangle = 0;
    int parpadeas = 0;
    int grav = 0;
    int distancia = 0;

    raton = spawn<Puntero_raton>();
    x = -30;
    y = 462;
    file = file_muneco1;
    graph = 502;
    z = -1;
    for (;;) {
        if (key(_esc) || key(_p) || key(_enter) || key(95)) {
            spawn<Opciones>();
            ready = 0;
        }
        while (ganando == 1) {
            graph = 507;
            co_await frame();
        }
        while (ready == 0) {
            co_await frame();
        }
        if (y <= 461) {
            grav -= 5;
            y -= grav / 10;
            mouse.y -= grav / 10;
        } else {
            y = 462;
            grav = 0;
            timer[4] = 0;
        }
        if ((key(_a) || key(_left)) && x > 80) {
            x -= 4;
            mouse.x -= 4;
        }
        if ((key(_s) || key(_down)) && mouse.y < 500) mouse.y += 10;
        if ((key(_w) || key(_up)) && mouse.y > 18) mouse.y -= 10;
        if ((key(_d) || key(_right)) && x < 500) {
            x += 4;
            mouse.x += 4;
        }
        ratangle = fget_angle(x, y, mouse.x, mouse.y);
        distancia = get_dist(raton) / 32;
        if (mouse.left && p1_disparos[0] == 0) p1_disparos[0] = spawn<Disp_saf>(ratangle, distancia);
        if (mouse.right && y == 462) {
            grav = 120;
            y--;
        }
        if (mouse.x < x) flags = 1;
        else flags = 0;
        if (x < 80) x += 2;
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
        if (parpadeas < 200) {
            parpadeas++;
            p1_muere = 0;
            alpha = 128;
        } else {
            alpha = 255;
        }
        if (p1_muere == 1 && parpadeas > 199) break;
        co_await frame(velocidad / 2);
    }
    ready = 0;
    spawn<Suena>(s4);
    vidap1fuera = 1;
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
    signal(raton, s_kill);
    p1_muere = 3;
    p1_vidas--;
}

fx::Task Disp_saf::run() {
    int bolas_petas = 0;
    int id_bola = 0;
    int id_bolanterior = 0;
    int grav = 0;
    int giro = 0;

    spawn<Suena>(s1);
    z = -2;
    x = P(father).x;
    y = P(father).y;
    graph = 518;
    size = 75;
    grav = 100;
    while (!collision<Grafico>()) {
        if (y <= 462) {
            angle = giro;
            angle += 6000;
            grav -= 5;
            y -= grav / 10;
            giro = angle;
        } else {
            break;
        }
        if ((id_bola = collision<Bola_saf>())) {
            if (id_bola != id_bolanterior) {
                bolas_petas++;
                id_bolanterior = id_bola;
            }
        }
        spawn<Disp_saf_sombra>();
        co_await frame();
        angle = disp_angle;
        advance(fuerza);
    }
    if (bolas_petas > 1) {
        if (exists(txt_safari_combo)) signal(txt_safari_combo, s_kill);
        txt_safari_combo = spawn<Texto_fondos>("¡" + itoa(bolas_petas) + "x Combo!");
        p1_puntos += 400 * (bolas_petas * 2);
    }
    p1_disparos[0] = 0;
}

fx::Task Disp_saf_sombra::run() {
    graph = P(father).graph;
    x = P(father).x;
    y = P(father).y;
    size = P(father).size;
    angle = P(father).angle;
    alpha = 128;
    while (alpha > 0) {
        alpha -= 8;
        co_await frame();
    }
}

fx::Task Disp_jefe_saf::run() {
    int grav = 0;
    int giro = 0;

    spawn<Suena>(s1);
    z = -2;
    x = P(father).x;
    y = P(father).y;
    graph = 518;
    size = 75;
    grav = 100;
    while (!collision<Grafico>()) {
        if (y <= 462) {
            angle = giro;
            angle += 6000;
            grav -= 5;
            y -= grav / 10;
            giro = angle;
        } else {
            break;
        }
        if (collision<Queco_safari>()) {
            p1_muere = 1;
            break;
        }
        spawn<Disp_saf_sombra>();
        co_await frame();
        angle = disp_angle;
        advance(fuerza);
    }
    p1_disparos[1] = 0;
}

fx::Task Jefe_saf::run() {
    int ang_disp = 0;
    int distancia = 0;
    int grav = 0;
    [[maybe_unused]] int s_muere = 0;
    [[maybe_unused]] int s_1 = 0;
    [[maybe_unused]] int s_2 = 0;
    [[maybe_unused]] int s_3 = 0;
    [[maybe_unused]] int s_aleatorio = 0;
    int cont2 = 0;

    jefe = 1;
    spawn<Vidasp2>();
    p1_disparos[1] = 0;
    z = -2;
    x = 830;
    y = 462;
    spawn<Musica>(7);
    contaor = 5;
    do {
        if (cont2 < 60) alpha = 128;
        else alpha = 255;
        bolas = 6;
        cont2++;
        if (x > 740) x--;
        graph = 552 + (animglobal / 20);
        ang_disp = rand(170000, 100000);
        distancia = rand(10, 18);
        if (p1_disparos[1] == 0 && ready == 1) {
            spawn<Disp_jefe_saf>(ang_disp, distancia);
            p1_disparos[1] = 1;
        }
        flags = 1;
        co_await frame();
        if (collision<Disp_saf>() && cont2 > 60) {
            contaor--;
            cont2 = 0;
            s_aleatorio = rand(1, 3);
            co_await frame();
        }
    } while (!(contaor == 0));
    grav = rand(100, 200);
    vidap2fuera = 1;
    while (y < 480) {
        if (ops.op_sombras == 1) spawn<Sombra>(graph, x, y, flags, 1);
        if (flags == 0) {
            x += 12;
            angle += 60000;
        }
        if (flags == 1) {
            x -= 12;
            angle += 60000;
        }
        if (x >= 755) flags = 1;
        if (x <= 45) flags = 0;
        grav -= 5;
        y -= grav / 10;
        co_await frame();
    }
    jefe = 2;
    spawn<Ganar>();
}

fx::Task Bola_saf::run() {  // tamano 1:pekeña 2:medio-pekeña 3:medio-grande 4:grande
    int grav = 0;
    int grav_org = 0;
    [[maybe_unused]] int ancho_bola = 0;
    int altura_bola = 0;
    [[maybe_unused]] int ancho_bloque = 0;
    [[maybe_unused]] int alto_bloque = 0;
    int id_disp = 0;
    int rota = 0;
    [[maybe_unused]] int toca = 0;
    [[maybe_unused]] int lao = 0;

    lao = 0;
    // x=rand(900,1200);
    zbolas--;
    z = zbolas;
    bolas++;
    if (tamano < 1 || tamano > 12) {
        bolas--;
        co_return;
    }
    if (tamano == 1) {
        graph = 701;
        grav_org = 60;
    }
    if (tamano == 2) {
        graph = 702;
        grav_org = 70;
    }
    if (tamano == 3) {
        graph = 703;
        grav_org = 80;
    }
    if (tamano == 4) {
        graph = 704;
        grav_org = 90;
    }
    if (tamano == 5) {
        graph = 705;
        grav_org = 100;
    }
    if (tamano == 6) {
        graph = 711;
        grav_org = 90;
    }
    if (tamano == 7) {
        graph = 713;
        grav_org = 100;
    }
    if (tamano == 8) {
        graph = 715;
        grav_org = 110;
    }
    if (tamano == 9) {
        graph = 716;
        grav_org = 120;
    }
    if (tamano == 10) {
        graph = 715;
        grav_org = 110;
    }
    if (tamano == 11) {
        graph = 716;
        grav_org = 120;
    }
    if (tamano == 12) {
        graph = 716;
        grav_org = 120;
    }
    ancho_bola = graphic_info(0, graph, g_wide);
    altura_bola = graphic_info(0, graph, g_height);
    do {
        if (ops.op_sombras == 1) spawn<Sombra>(graph, x, y, flags, 1);
        if (parpadea == 1) {
            if (flags == 0) flags = 4;
            else flags = 0;
        }
        if (dinamita == 1 && tamano > 1 && tamano != 6) {
            co_await frame(velocidad);
            break;
        }
        if (reloj == 0 && ready == 1) {
            flags = 0;
            x -= 4;
            if (y > (500 - (altura_bola / 2))) grav = grav_org;
            grav -= 5;
            y -= 6 + (grav / 10);
            if (odd(f_and({collision<Queco_safari>(), ~collision<Disp_saf>()}))) {
                p1_muere = 1;
                break;
            }
            if (odd(f_or({collision<Cocodrilo>(), collision<Volador>()}))) break;
        }
        if (x < -100) {
            bolas--;
            co_return;
        }
        co_await frame(velocidad);
        // Until(id_disp=collision(Type disp_saf) OR matabolas==1 OR rota==1): se
        // asigna a id_disp todo el OR.
    } while (!odd(id_disp = (collision<Disp_saf>() | ((matabolas == 1) | (rota == 1)))));
    if ((id_disp = collision<Disp_saf>())) {
        signal(p1_disparos[0], s_kill);
        p1_disparos[0] = 0;
    }
    if (tamano != 1 && tamano != 6) spawn<Bola_saf>(tamano - 1, x, y);
    if (tamano == 1 || tamano == 6) size = 0;
    for (graph = 706; graph <= 710; graph++) co_await frame(200);
    spawn<Suena>(s2);
    bolas--;
    p1_bolas++;
    if (matabolas == 0) {
        p1_bonus += 100;
        p1_puntos += 500;
    }
}

fx::Task Faderaro::run() {
    int nosubida = 0;

    if (ops.op_sombras == 0) co_return;
    x = 400;
    y = 300;
    z = -512;
    if (graphh > 0) {
        graph = graphh;
    } else {

        if (graphh == 0) graph = 920;
        if (graphh == -2) {
            screenshot = get_screen();
            nosubida = 1;
        }
        // (original) compara graph (no graphh) con 2: aquí graph vale 0 o 920,
        // así que esa parte siempre es cierta.
        if (graphh != -1 && graph != 2) {
            transicion = 1;
        } else {
            graph = screenshot;
            nosubida = 1;
        }
    }

    if (ops.op_sombras == 1) alpha = 0;
    while (alpha < 255 && transicion == 1 && nosubida == 0) {
        alpha += 15;
        co_await frame();
    }
    alpha = 255;
    while (transicion == 1) co_await frame();
    while (alpha > 15 && ops.op_sombras == 1) {
        alpha -= 15;
        co_await frame();
    }
    if (graph == screenshot) {
        graph = 0;
        unload_map(0, screenshot);
    }
}

fx::Task Escaleras::run() {
    graph = 429;
    z = 3;
    for (;;) {
        co_await frame();
    }
}

fx::Task Parpadeo::run() {
    x = 400;
    y = 300;
    z = -511;
    graph = 923;
    co_await frame(500);
}

fx::Task Nube::run() {
    int tocante = 0;
    int velosidad = 0;
    [[maybe_unused]] int cosaxunga = 0;
    int rolling = 0;
    int algo = 0;
    int size_inicio = 0;

    if (rand(0, 1) == 1) {
        x = 800;
        flags = 1;
    } else {
        x = 0;
        flags = 0;
    }
    if (cheto_borracho == 0) {
        y = rand(50, 200);
        velosidad = rand(3, 8);
    } else {
        y = rand(300, 500);
        velosidad = rand(8, 20);
    }
    graph = 660;
    size_inicio = rand(70, 100);
    if (ops.op_sombras == 1) alpha = 128;
    while (flags == 1 && x > 0) {
        size_x = size_inicio + (rolling / 6);
        size_y = size_inicio - (rolling / 5);
        if (algo == false) {
            if (rolling < 100) rolling += 2;
            else algo = true;
        } else {
            if (rolling > 0) rolling -= 2;
            else algo = false;
        }
        x -= velosidad;
        if ((tocante = collision<Bola>())) {
            P(tocante).x -= velosidad;
            P(tocante).y--;
        }
        co_await frame(velocidad / 2);
    }
    while (flags == 0 && x < 800) {
        size_x = size_inicio + (rolling / 6);
        size_y = size_inicio - (rolling / 5);
        if (algo == false) {
            if (rolling < 100) rolling += 2;
            else algo = true;
        } else {
            if (rolling > 0) rolling -= 2;
            else algo = false;
        }
        x += velosidad;
        if ((tocante = collision<Bola>())) {
            P(tocante).x += velosidad;
            P(tocante).y--;
        }
        co_await frame(velocidad / 2);
    }
}

fx::Task Guarda_juego::run() {
    if (odd(op_guardar)) {
        if (odd(pixpangcd)) {
            // `If(file_exists(...));`: en Fénix ese `;` no cierra el If, el load()
            // sigue dentro hasta el End.
            if (file_exists("c:/pixpang/tour.sav")) {
                load("c:/pixpang/tour.sav", mundo_alcanzado);
            }
            if (mundo_alcanzado < mundo) {
                mundo_alcanzado = mundo;
                save("c:/pixpang/tour.sav", mundo_alcanzado);
            }
        } else {
            if (file_exists("./tour.sav")) {
                load("./tour.sav", mundo_alcanzado);
            }
            if (mundo_alcanzado < mundo) {
                mundo_alcanzado = mundo;
                save("./tour.sav", mundo_alcanzado);
            }
        }
    }
    co_return;
}
