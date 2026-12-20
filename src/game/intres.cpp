// intres.pr-: el menú principal (int3titulo, ratonera, int3_cuadro1..16,
// int3_volver1, int3_cuadrosalir, int3ops) y el tutorial de la primera partida.
#include "game/game.hpp"

fx::Task Int3torneo::run() {
    let_me_alone();
    if (torneo == 1) write(fnt1, 400, 300, 4, "TORNEO - Modo locura");
    if (torneo == 2) write(fnt1, 400, 300, 4, "TORNEO - Modo aventura");
    write(fnt1, 400, 350, 4, "Esperando...");
    while (!key(_g) && !key(_o)) co_await frame();
    if (torneo == 1) {
        ops.p1_personaje = 1;
        spawn<Musica>(0);
        spawn<Inicio>();
        co_return;
    }
    if (torneo == 2) {
        modo_juego = 2;
        mundo = 0;
        ops.p1_personaje = 1;
        spawn<Inicio>();
        co_return;
    }
}

fx::Task Int3titulo::run() {
    int existepartida = 0;
    PartidaGuardada partidaguardada;

    mouse.graph = 0;
    mod_england = 0;
    //	players=1;
    priority = 1;
    ganando = 0;
    p1_disparos[1] = 0;
    modo_juego = 1;
    x = 400;
    y = 300;
    elegido = 0;
    eligiendo = 0;
    if (torneo != 0) {
        spawn<Int3torneo>();
        co_return;
    }
    graph = img_pixpang;
    // texto_intro(TEXTOS[35],1);
    //	int3titulo2();
    size = 0;
    // (online) back from watching a replay: the menus' background without
    // the title screen, then the Online screen.
    if (volver_online) {
        size = 100;
        z = -512;
    }
    if (!volver_online) {
    co_await frame(2000);
    /*	if(ops.op_sombras) alpha=55;
            from size=0 to 100 step 1; alpha+=2; frame; end
        else
            alpha=255;
            size=100;
        end */
    size = 100;
    for (alpha = 0; alpha <= 255; alpha += 20) {
        co_await frame();
    }
    //	while(tonto_el_que_lo_lea<120) frame; end
    timer[4] = 0;
    z = -512;
    while (!key(_enter) && !mouse.left) {
        if (key(_esc)) fx::exit(0, 0);
        if (timer[4] > 500) {
            let_me_alone();
            spawn<Demo>();
            que_toca = 1;
            for (alpha = 255; alpha >= 0; alpha -= 10) {
                co_await frame();
            }
            co_return;
        }
        co_await frame();
    }
    }  // (online) if (!volver_online)
    timer[0] = 0;
    // while(timer[0]<300) frame; end
    spawn<Int3titulo2>();
    alpha = 32;
    co_await frame(200);
    delete_text(all_text);
    let_me_alone();
    while (key(_enter)) co_await frame();
    if (volver_online) {
        volver_online = 0;
        if (odd(ops.op_sombras)) retraso = 200;
        else retraso = 6000;
        spawn<Musica>(5);
        spawn<Int3unirse>();
        co_return;
    }
    if (odd(primerapartida)) {
        spawn<Int3_tutorial>();
        co_return;
    }
    if (odd(op_guardar)) {
        if (odd(pixpangcd)) {
            existepartida = file_exists("c:/PiXPang/partida.dat");
        } else {
            existepartida = file_exists("./partida.dat");
        }
    }
    if (existepartida == 1) {
        if (odd(op_guardar)) {
            if (odd(pixpangcd)) {
                load("c:/PiXPang/partida.dat", partidaguardada);
                if (partidaguardada.pgmundo != 0) {
                    graph = load_png("c:/PiXPang/partida.png");
                }
            } else {
                load("./partida.dat", partidaguardada);
                if (partidaguardada.pgmundo != 0) {
                    graph = load_png("./partida.png");
                }
            }
        }
        if (partidaguardada.pgmundo != 0) {
            size = 75;
            alpha = 200;
            write(fnt1, 400, 40, 4, textos[64]);
            write(fnt1, 400, 80, 4, textos[65]);
            write(fnt1, 400, 400, 4, "(Y) " + textos[33] + "  (N) " + textos[34]);
            while (!key(_n)) {
                if (key(_y)) {
                    modo_juego = 2;
                    p1_puntos = partidaguardada.pgpuntos[0];
                    p2_puntos = partidaguardada.pgpuntos[1];
                    players = partidaguardada.pgplayers;
                    mundo = partidaguardada.pgmundo;
                    p1_vidas = partidaguardada.pgvidas[0];
                    p2_vidas = partidaguardada.pgvidas[1];
                    let_me_alone();
                    spawn<Inicio>();
                    co_return;
                }
                co_await frame();
            }
            /*			If(op_guardar)
                            If(pixpangcd)
                            partidaguardada.pgmundo=0;
                                    save("c:\PiXPang\partida.dat",partidaguardada);
                            Else
                            partidaguardada.pgmundo=0;
                                    save(".\partida.dat",partidaguardada);
                            End
                        End
            */
            graph = 0;
            delete_text(all_text);
        }
    }
    if (odd(ops.op_sombras)) retraso = 200;
    else retraso = 6000;
    spawn<Int3_cuadro1>();
    spawn<Int3_cuadro2>();
    spawn<Int3_cuadro3>();
    spawn<Int3_cuadro4>();
    spawn<Int3_cuadrosalir>();
    if (!fx::net::active()) spawn<Int3_cuadroonline>();  // (online) not while playing online
    spawn<Ratonera>();
    spawn<Musica>(5);
    write_string(fnt1, 400, 600, 7, &texto_menu);
    for (;;) {
        texto_menu_anterior = texto_menu;
        while (texto_menu_anterior == texto_menu) {
            co_await frame();
        }
        restore_type = 1;
        dump_type = 1;
        co_await frame();
        restore_type = 0;
        dump_type = 0;
    }
}

fx::Task Int3titulo2::run() {
    int tiempo = 0;

    ahora_toca++;
    if (ahora_toca == 3) ahora_toca = 0;
    players = 1;
    x = 400;
    y = 300;
    // graph=load_png(".\cosas\titulo.png");
    size_x = 10;
    size_y = 10;
    angle = 30000;
    z = -512;
    tonto_el_que_lo_lea = 0;
    /*if(ops.op_sombras)
        from alpha=0 to 255 step 3; size_x++; size_y++; tonto_el_que_lo_lea++; angle-=25000; frame; end
        while(tonto_el_que_lo_lea<120)
            tonto_el_que_lo_lea++;
            angle-=25000;
            size_x++;
            size_y++;
            frame;
        end
    else
        tonto_el_que_lo_lea=120;
        size_x=130;
        size_y=130;
    end*/
    tonto_el_que_lo_lea = 120;
    size_x = 130;
    size_y = 130;
    angle = 15000;
    tiempo = 300;
    /*	while(!key(_enter) and mouse.left)
            if(key(_t))
                torneo=1;
                ops.p1_personaje=1;
                musica(0);
                inicio();
                return;
            end
            p1_muere=0;
            p2_muere=0;
            ganando=0;
            players=0;
            modo_juego=0;
            tiempo--;
            If(tiempo<0)
                let_me_alone();
    //			if(ahora_toca<2) demo(); else if(ops.records) records(); else demo(); end end
                if(ahora_toca<2) demo(); else demo(); end
                Return;
            End
            frame;
        end
    */
    graph = load_png("./cosas/titulo.png");
    x = 400;
    y = 70;
    angle = 0;
    size_x = 100;
    size_y = 100;
    delete_text(all_text);
    co_await frame();
    p1_muere = 0;
    p2_muere = 0;
    //	players=1;
    ganando = 0;
    modo_juego = 1;
    put_screen(0, get_screen());
}

fx::Task Ratonera::run() {
    mouse.graph = 517;
    graph = 517;
    mouse.x = 400;
    mouse.y = 300;
    if (odd(ops.op_sombras)) alpha = 0;
    mouse.angle = 110000;
    mouse.x = 400;
    mouse.y = 300;
    z = -512;
    size = 10;
    for (;;) {
        // En Fénix el OR no corta: se evalúan siempre todas las collision().
        if ((key(_enter) || mouse.left) &
            ((collision<Int3_cuadrosalir>() != 0) | (collision<Int3_cuadro1>() != 0) |
             (collision<Int3_cuadro2>() != 0) | (collision<Int3_cuadro3>() != 0) |
             (collision<Int3_cuadro4>() != 0) | (collision<Int3_cuadro5>() != 0) |
             (collision<Int3_cuadro6>() != 0) | (collision<Int3_cuadro7>() != 0) |
             (collision<Int3_cuadro8>() != 0) | (collision<Int3_cuadro9>() != 0) |
             (collision<Int3_cuadro10>() != 0) | (collision<Int3_cuadro11>() != 0) |
             (collision<Int3_cuadro12>() != 0) | (collision<Int3_volver1>() != 0) |
             (collision<Int3_cuadroonline>() != 0))) {  // (online)
            spawn<Suena>(s7);
            elegido = eligiendo;
            eligiendo = 0;
        }
        if (key(_esc)) {
            let_me_alone();
            spawn<Titulo>();
            co_return;
        }
        if (key(_up)) mouse.y -= 10;
        if (key(_down)) mouse.y += 10;
        if (key(_left)) mouse.x -= 10;
        if (key(_right)) mouse.x += 10;
        while (elegido != 0) co_await frame();
        x = mouse.x - 5;
        y = mouse.y - 15;
        co_await frame();
    }
}

/* Jugar - Opciones
Crear pantalla - Creditos
         salir */

fx::Task Int3_cuadro1::run() {  // Jugar
    x = 200;
    y = 240;
    z = -1;
    graph = 100;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        angle = 51000;
        for (size_x = 0; size_x <= 100; size_x += 3) {
            angle -= 1500;
            co_await frame();
        }
    } else {
        size_x = 80;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 1) {
                texto_menu = textos[59];
                spawn<Suena>(s9);
            }
            eligiendo = 1;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            if (elegido == 1) {
                size_x++;
                size_y++;
            }
            co_await frame();
        }
    }
    if (elegido != 1) co_return;
    co_await frame(retraso);
    elegido = 0;
    spawn<Int3_volver1>();
    spawn<Int3_cuadro5>();
    spawn<Int3_cuadro6>();
    //	int3_cuadro7();
    spawn<Int3_cuadro8>();
}

fx::Task Int3_volver1::run() {
    size_x = 30;
    size_y = 30;
    x = 70;
    y = 93;
    graph = 100;
    if (odd(ops.op_sombras)) {
        for (alpha = 0; alpha <= 150; alpha += 5) {
            co_await frame();
        }
    } else {
        alpha = 150;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            eligiendo = -2;
            alpha = 255;
            size_x = 40;
            size_y = 40;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 30;
                size_y = 30;
            }
            if (size_x > 30) size_x--;
            if (size_y > 30) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            size_x++;
            size_y++;
            co_await frame();
        }
    }
    if (elegido != -2) co_return;
    co_await frame(retraso);
    elegido = 0;
    spawn<Int3_cuadro1>();
    spawn<Int3_cuadro2>();
    spawn<Int3_cuadro3>();
    spawn<Int3_cuadro4>();
    if (!fx::net::active()) spawn<Int3_cuadroonline>();  // (online) back in the main menu, as int3titulo puts it
}

fx::Task Int3_cuadro2::run() {  // Opciones
    x = 600;
    y = 240;
    z = -1;
    graph = 101;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        angle = -51000;
        for (size_x = 0; size_x <= 100; size_x += 3) {
            angle += 1500;
            co_await frame();
        }
    } else {
        size_x = 80;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 2) {
                spawn<Suena>(s9);
                texto_menu = textos[54];
            }
            eligiendo = 2;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 2) co_return;
    spawn<Int3ops>();
}

fx::Task Int3_cuadro3::run() {  // Crear pantalla
    x = 200;
    y = 460;
    z = -1;
    graph = 102;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        angle = -51000;
        for (size_x = 0; size_x <= 100; size_x += 3) {
            angle += 1500;
            co_await frame();
        }
    } else {
        size_x = 80;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 3) {
                spawn<Suena>(s9);
                texto_menu = textos[55];
            }
            eligiendo = 3;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 3) co_return;
    let_me_alone();
    modo_juego = 2;
    spawn<Crear_pantalla>();
    co_return;
}

fx::Task Int3_cuadro4::run() {  // Creditos
    x = 600;
    y = 460;
    z = -1;
    graph = 103;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        angle = 51000;
        for (size_x = 0; size_x <= 100; size_x += 3) {
            angle -= 1500;
            co_await frame();
        }
    } else {
        size_x = 80;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 4) spawn<Suena>(s9);
            eligiendo = 4;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 4) co_return;
    clear_screen();
    spawn<Creditos2>();
}

fx::Task Int3_cuadrosalir::run() {
    x = 742;
    y = 93;
    graph = 108;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    z = -1;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 100; size_x += 3) {
            co_await frame();
        }
    } else {
        size_x = 100;
    }
    for (;;) {
        if (elegido == -1) {
            if (odd(op_guardar)) {
                if (odd(pixpangcd)) {
                    save("c:/PiXPang/opciones.dat", ops);
                } else {
                    save("./opciones.dat", ops);
                }
            }
            if (is_playing_cd()) stop_cd();
            fx::exit(0, 0);
        }
        if (collision<Ratonera>()) {
            eligiendo = -1;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
}

/*Menu jugar:
Modo de juego - Jugadores
Cargar juego - Jugar
        volver*/

fx::Task Int3_cuadro5::run() {  // modo de juego
    x = 200;
    y = 240;
    z = -1;
    graph = 104;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        angle = 51000;
        for (size_x = 0; size_x <= 100; size_x += 3) {
            angle -= 1500;
            co_await frame();
        }
    } else {
        size_x = 80;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 1) {
                spawn<Suena>(s9);
                texto_menu = textos[57];
            }
            eligiendo = 1;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 1) co_return;
    co_await frame(retraso);
    elegido = 0;
    spawn<Int3_cuadro9>();
    spawn<Int3_cuadro10>();
    spawn<Int3_cuadro11>();
    spawn<Int3_cuadro12>();
}

fx::Task Int3_cuadro6::run() {  // jugadores
    if (modo_juego == 3) co_return;
    x = 600;
    y = 240;
    z = -1;
    graph = 105;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        angle = -51000;
        for (size_x = 0; size_x <= 100; size_x += 3) {
            angle += 1500;
            co_await frame();
        }
    } else {
        size_x = 80;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 2) {
                spawn<Suena>(s9);
                texto_menu = textos[58];
            }
            eligiendo = 2;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 2) co_return;
    co_await frame(retraso);
    elegido = 0;
    dump_type = 1;
    restore_type = 1;
    spawn<Int3_cuadro13>();
    spawn<Int3_cuadro14>();
    spawn<Int3_cuadro15>();
    spawn<Int3_cuadro16>();
    // Este mismo proceso hace ahora de botón "volver" (sigue con graph=105).
    size_x = 30;
    size_y = 30;
    x = 70;
    y = 93;
    if (odd(ops.op_sombras)) {
        for (alpha = 0; alpha <= 150; alpha += 5) {
            co_await frame();
        }
    } else {
        alpha = 255;
    }
    while (elegido != -2) {
        if (collision<Ratonera>()) {
            eligiendo = -2;
            alpha = 255;
            size_x = 40;
            size_y = 40;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 30;
                size_y = 30;
            }
            if (size_x > 30) size_x--;
            if (size_y > 30) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            size_x++;
            size_y++;
            co_await frame();
        }
    }
    co_await frame(retraso);
    elegido = 0;
    dump_type = 0;
    restore_type = 0;
    spawn<Int3_cuadro5>();
    spawn<Int3_cuadro6>();
    //	int3_cuadro7();
    spawn<Int3_cuadro8>();
    spawn<Int3_volver1>();
}

fx::Task Int3_cuadro7::run() {  // cargar juego - NO UTILIZADO
    /*	x=200;
        y=460;
        z=-1;
        graph=106;
        size_y=100;
        size_x=0;
        alpha=150;
        from size_x=0 to 100 step 3; frame; end
        while(elegido==0)
            if(collision(type ratonera)) if(eligiendo!=3) suena(s9); end eligiendo=3; alpha=255; size_x=110; size_y=110; end
            if(!collision(type ratonera) and alpha>200)
                alpha-=2;
                if(size_x>100) size_x--; end
                if(size_y>100) size_y--; end
            end
            frame;
        end
        from alpha=255 to 0 step -5; frame; end
        if(elegido!=3) return; end*/
    co_return;
}

fx::Task Int3_cuadro8::run() {  // jugar!
    x = 600;
    y = 460;
    z = -1;
    graph = 107;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        angle = -51000;
        for (size_x = 0; size_x <= 100; size_x += 3) {
            angle += 1500;
            co_await frame();
        }
    } else {
        size_x = 80;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 4) {
                spawn<Suena>(s9);
                texto_menu = textos[59];
            }
            eligiendo = 4;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 4) co_return;
    ganando = 0;
    if (ops.p1_personaje != 0 && ops.p2_personaje == 0) players = 1;
    if (ops.p1_personaje != 0 && ops.p2_personaje != 0) players = 3;
    // (online) with player 2 online, JUGAR first waits for the other player
    // (Int3online starts the game once they joined); in a session it just
    // plays. Online is not the helper.
    if (p2_online && !fx::net::active()) {
        if (players == 3) {
            spawn<Int3online>();
            co_return;
        }
        p2_online = 0;
    }
    empieza_partida(*this);
}

// (online) The end of Int3_cuadro8, also reached from Int3online.
void empieza_partida(Proc& self) {
    if (ops.p2_control == 3 && players == 3 && !p2_online) {
        cheto_ayudante = 1;
        players = 1;
    }
    if (ops.p2_control != 3 || p2_online) cheto_ayudante = 0;
    if (modo_juego == 1 || modo_juego == 3) {
        timer[8] = 0;
        spawn<Musica>(0);
    }
    if (modo_juego != 3) {
        spawn<Inicio>();
    } else {
        scheduler().kill_all_except(&self);  // let_me_alone()
        spawn<Modo_safari>();
    }
}

/*Menu modo de juego:
Locura, Aventura, Safari, Personalizado, Inglaterra*/

fx::Task Int3_cuadro9::run() {  // modo locura
    x = 200;
    y = 240;
    z = -1;
    graph = 109;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 100; size_x += 3) {
            co_await frame();
        }
    } else {
        size_x = 100;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 1) {
                spawn<Suena>(s9);
                texto_menu = textos[7];
            }
            eligiendo = 1;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 1) co_return;
    modo_juego = 1;
    co_await frame(retraso);
    elegido = 0;
    spawn<Int3_cuadro5>();
    spawn<Int3_cuadro6>();
    //	int3_cuadro7();
    spawn<Int3_cuadro8>();
    spawn<Int3_volver1>();
}

fx::Task Int3_cuadro10::run() {  // modo aventura
    x = 600;
    y = 240;
    z = -1;
    graph = 110;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 100; size_x += 3) {
            co_await frame();
        }
    } else {
        size_x = 100;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 2) {
                spawn<Suena>(s9);
                texto_menu = textos[8];
            }
            eligiendo = 2;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 2) co_return;
    modo_juego = 2;
    //	if(key(_alt)) mod_england=1; mundo=100; suena(s6); end
    co_await frame(retraso);
    elegido = 0;
    spawn<Int3_cuadro5>();
    spawn<Int3_cuadro6>();
    //	int3_cuadro7();
    spawn<Int3_cuadro8>();
    spawn<Int3_volver1>();
}

fx::Task Int3_cuadro11::run() {  // modo safari
    x = 200;
    y = 460;
    z = -1;
    graph = 111;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 100; size_x += 3) {
            co_await frame();
        }
    } else {
        size_x = 100;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 3) {
                spawn<Suena>(s9);
                texto_menu = textos[10];
            }
            eligiendo = 3;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 3) co_return;
    modo_juego = 3;
    players = 1;
    co_await frame(retraso);
    elegido = 0;
    spawn<Int3_cuadro5>();
    spawn<Int3_cuadro6>();
    //	int3_cuadro7();
    spawn<Int3_cuadro8>();
    spawn<Int3_volver1>();
}

fx::Task Int3_cuadro12::run() {  // modo personalizado
    x = 600;
    y = 460;
    z = -1;
    graph = 112;
    size_y = 100;
    size_x = 0;
    alpha = 150;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 100; size_x += 3) {
            co_await frame();
        }
    } else {
        size_x = 100;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != 4) {
                spawn<Suena>(s9);
                texto_menu = textos[11];
            }
            eligiendo = 4;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != 4) co_return;
    modo_juego = 2;
    mod_custom = 1;
    mundo = 100;
    if (odd(pixpangcd)) {
        i = 1;
        cus_levels = 100;
        while (file_exists("c:/PiXPang/custom/tour/" + itoa(i) + ".pang")) {
            i++;
            cus_levels++;
            co_await frame();
        }
        i = 0;
    } else {
        i = 1;
        cus_levels = 100;
        while (file_exists("./custom/tour/" + itoa(i) + ".pang")) {
            i++;
            cus_levels++;
            co_await frame();
        }
        i = 0;
    }
    co_await frame(retraso);
    elegido = 0;
    spawn<Int3_cuadro5>();
    spawn<Int3_cuadro6>();
    //	int3_cuadro7();
    spawn<Int3_cuadro8>();
    spawn<Int3_volver1>();
}

/*	Jugador 1 - [X, PiX Pang, Super Pang, DaniGM]
    Jugador 2 - [X, PiX Pang, Super Pang, DaniGM]
*/

fx::Task Int3_cuadro13::run() {  // jugador1
    write(fnt1, 200, 220, 4, textos[0]);
    graph = 507;
    if (ops.p1_personaje == 8) ops.p1_personaje = 1;
    if (ops.p1_personaje == 1) file = load_fpg("./fpg/chars1.fpg");
    if (ops.p1_personaje == 2) file = load_fpg("./fpg/chars2.fpg");
    if (ops.p1_personaje == 3) file = load_fpg("./fpg/chars3.fpg");
    if (ops.p1_personaje == 4) file = load_fpg("./fpg/chars4.fpg");
    if (ops.p1_personaje == 5) file = load_fpg("./fpg/chars5.fpg");
    if (ops.p1_personaje == 6) file = load_fpg("./fpg/chars6.fpg");
    if (ops.p1_personaje == 7) file = load_fpg("./fpg/chars7.fpg");
    x = 200;
    y = 280;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 100; size_x += 3) {
            co_await frame();
        }
    } else {
        size_x = 100;
    }
    while (elegido != -2) {
        if (collision<Ratonera>()) {
            if (eligiendo != 1) spawn<Suena>(s9);
            eligiendo = 1;
            alpha = 255;
            size_x = 140;
            size_y = 140;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x -= 2;
            if (size_y > 100) size_y -= 2;
        }
        if (collision<Ratonera>() && (mouse.left || key(_enter))) {
            while (mouse.left || key(_enter)) co_await frame();
            ops.p1_personaje++;
            if (ops.p1_personaje == 8) ops.p1_personaje = 1;
            if (ops.p1_personaje == 1) file = load_fpg("./fpg/chars1.fpg");
            if (ops.p1_personaje == 2) file = load_fpg("./fpg/chars2.fpg");
            if (ops.p1_personaje == 3) file = load_fpg("./fpg/chars3.fpg");
            if (ops.p1_personaje == 4) file = load_fpg("./fpg/chars4.fpg");
            if (ops.p1_personaje == 5) file = load_fpg("./fpg/chars5.fpg");
            if (ops.p1_personaje == 6) file = load_fpg("./fpg/chars6.fpg");
            if (ops.p1_personaje == 7) file = load_fpg("./fpg/chars7.fpg");
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    delete_text(all_text);
    co_return;
}

fx::Task Int3_cuadro14::run() {  // jugador2
    write(fnt1, 600, 220, 4, textos[1]);
    if (ops.p2_personaje == 8) ops.p2_personaje = 0;
    if (ops.p2_personaje == 0) {
        players = 1;
        file = 0;
        graph = 500;
    }
    if (ops.p2_personaje == 1) {
        players = 3;
        file = load_fpg("./fpg/chars1.fpg");
        graph = 557;
    }
    if (ops.p2_personaje == 2) {
        players = 3;
        file = load_fpg("./fpg/chars2.fpg");
        graph = 557;
    }
    if (ops.p2_personaje == 3) ops.p2_personaje = 5;
    if (ops.p2_personaje == 5) {
        players = 3;
        file = load_fpg("./fpg/chars5.fpg");
        graph = 557;
    }
    if (ops.p2_personaje == 6) ops.p2_personaje = 7;
    if (ops.p2_personaje == 7) {
        players = 3;
        file = load_fpg("./fpg/chars7.fpg");
        graph = 557;
    }
    if (modo_juego == 3) {
        players = 1;
        file = 0;
        graph = 500;
    }
    x = 600;
    y = 280;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 100; size_x += 3) {
            co_await frame();
        }
    } else {
        size_x = 100;
    }
    while (elegido != -2) {
        if (collision<Ratonera>()) {
            if (eligiendo != 1) spawn<Suena>(s9);
            eligiendo = 1;
            alpha = 255;
            size_x = 140;
            size_y = 140;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x -= 2;
            if (size_y > 100) size_y -= 2;
        }
        if (collision<Ratonera>() && (mouse.left || key(_enter))) {
            while (mouse.left || key(_enter)) co_await frame();
            ops.p2_personaje++;
            if (ops.p2_personaje == 8) ops.p2_personaje = 0;
            if (ops.p2_personaje == 0) {
                players = 1;
                file = 0;
                graph = 500;
            }
            if (ops.p2_personaje == 1) {
                players = 3;
                file = load_fpg("./fpg/chars1.fpg");
                graph = 557;
            }
            if (ops.p2_personaje == 2) {
                players = 3;
                file = load_fpg("./fpg/chars2.fpg");
                graph = 557;
            }
            if (ops.p2_personaje == 3) ops.p2_personaje = 5;
            if (ops.p2_personaje == 5) {
                players = 3;
                file = load_fpg("./fpg/chars5.fpg");
                graph = 557;
            }
            if (ops.p2_personaje == 6) ops.p2_personaje = 7;
            if (ops.p2_personaje == 7) {
                players = 3;
                file = load_fpg("./fpg/chars7.fpg");
                graph = 557;
            }
            if (modo_juego == 3) {
                players = 1;
                file = 0;
                graph = 500;
            }
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    delete_text(all_text);
    co_return;
}

fx::Task Int3_cuadro15::run() {  // jugador1
    if (ops.p1_control > 2) ops.p1_control = 0;
    if (ops.p1_control == 0) graph = 450;
    if (ops.p1_control == 1) graph = 451;
    if (ops.p1_control == 2) graph = 452;
    x = 200;
    y = 400;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 130; size_x += 5) {
            co_await frame();
        }
    } else {
        size_x = 130;
    }
    while (elegido != -2) {
        if (collision<Ratonera>()) {
            if (eligiendo != 3) spawn<Suena>(s9);
            eligiendo = 3;
            alpha = 255;
            size_x = 180;
            size_y = 180;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 130) size_x -= 2;
            if (size_y > 130) size_y -= 2;
        }
        if (collision<Ratonera>() && (mouse.left || key(_enter))) {
            while (mouse.left || key(_enter)) co_await frame();
            ops.p1_control++;
            //			if(ops.p1_control==ops.p2_control) ops.p1_control++; end
            //			if(ops.p1_control>2) ops.p1_control=0; if(ops.p1_control==ops.p2_control) ops.p1_control++; end end
            if (ops.p1_control > 2) ops.p1_control = 0;
            if (ops.p1_control == 0) graph = 450;
            if (ops.p1_control == 1) graph = 451;
            if (ops.p1_control == 2) graph = 452;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    delete_text(all_text);
    co_return;
}

fx::Task Int3_cuadro16::run() {  // jugador2
    if (ops.p2_control == ops.p1_control) ops.p2_control++;
    if (ops.p2_control > 3) ops.p2_control = 0;
    if (ops.p2_control == 0) graph = 450;
    if (ops.p2_control == 1) graph = 451;
    if (ops.p2_control == 2) graph = 452;
    if (ops.p2_control == 3) graph = 453;
    if (p2_online) graph = online_graph();  // (online)
    x = 600;
    y = 400;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 130; size_x += 5) {
            co_await frame();
        }
    } else {
        size_x = 130;
    }
    while (elegido != -2) {
        if (players == 3 && ops.p2_personaje != 0) {
            if (collision<Ratonera>()) {
                if (eligiendo != 4) spawn<Suena>(s9);
                eligiendo = 4;
                alpha = 255;
                size_x = 180;
                size_y = 180;
            }
            if (!collision<Ratonera>() && alpha > 200) {
                if (odd(ops.op_sombras)) {
                    alpha -= 2;
                } else {
                    alpha = 255;
                    size_x = 100;
                    size_y = 100;
                }
                if (size_x > 130) size_x -= 2;
                if (size_y > 130) size_y -= 2;
            }
            if (collision<Ratonera>() && (mouse.left || key(_enter))) {
                while (mouse.left || key(_enter)) co_await frame();
                const int control_before = ops.p2_control;  // (online)
                ops.p2_control++;
                //				if(ops.p2_control==ops.p1_control) ops.p2_control++; end
                //				if(ops.p2_control>3) ops.p2_control=0; if(ops.p2_control==ops.p1_control) ops.p2_control++; end end
                if (ops.p2_control > 3) ops.p2_control = 0;
                // (online) after the helper comes online play, then the keyboard
                // again; during a session player 2 stays online.
                if (fx::net::active()) {
                    ops.p2_control = control_before;
                } else if (p2_online) {
                    p2_online = 0;
                } else if (control_before == 3) {
                    p2_online = 1;
                    ops.p2_control = 3;
                }
                if (ops.p2_control == 0) {
                    players = 3;
                    graph = 450;
                }
                if (ops.p2_control == 1) {
                    players = 3;
                    graph = 451;
                }
                if (ops.p2_control == 2) {
                    players = 3;
                    graph = 452;
                }
                if (ops.p2_control == 3) {
                    players = 3;
                    graph = 453;
                }
                if (p2_online) graph = online_graph();  // (online)
            }
            if (ancho == 1) {
                ancho = 0;
                if (ops.p2_control == 0) {
                    players = 3;
                    graph = 450;
                }
                if (ops.p2_control == 1) {
                    players = 3;
                    graph = 451;
                }
                if (ops.p2_control == 2) {
                    players = 3;
                    graph = 452;
                }
                if (ops.p2_control == 3) {
                    players = 3;
                    graph = 453;
                }
                if (p2_online) graph = online_graph();  // (online)
            }
        } else {
            ancho = 1;
            graph = 0;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    delete_text(all_text);
    co_return;
}

/* Menu opciones:
        Pantalla completa: Si/No
        Sombras: Si/No
        Sonidos: Si/No
        Música: Si/No
        Musica de CD: Si/No
        Lenguaje
        Dificultad
*/

fx::Task Int3ops::run() {
    int testox[10 + 1] = {};

    let_me_alone();
    stop_song();
    mouse.graph = 0;
    // pantalla completa
    write(fnt1, 50, 200, 0, textos[61]);
    // sombras
    write(fnt1, 50, 240, 0, textos[30]);
    // sonido
    write(fnt1, 50, 280, 0, textos[31]);
    // musica
    write(fnt1, 50, 320, 0, textos[29]);
    // musica cd
    write(fnt1, 50, 360, 0, textos[60]);
    // lenguaje
    write(fnt1, 50, 400, 0, textos[62]);
    // dificultad
    write(fnt1, 50, 440, 0, textos[63]);
    write_int(fnt1, 600, 440, 0, &ops.dificultad);
    // (port) colores de 16 bits
    write(fnt1, 50, 480, 0, colors16_label());
    // volver (port: una fila más abajo)
    write(fnt1, 300, 520, 0, textos[56]);
    testox[0] = write(fnt1, 600, 480, 0, fx::colors16() ? textos[33] : textos[34]);
    if (ops.ventana == 0) {
        testox[2] = write(fnt1, 600, 200, 0, textos[33]);
    } else {
        testox[2] = write(fnt1, 600, 200, 0, textos[34]);
    }
    if (ops.op_sombras == 1) {
        testox[4] = write(fnt1, 600, 240, 0, textos[33]);
    } else {
        testox[4] = write(fnt1, 600, 240, 0, textos[34]);
    }
    if (ops.op_sonido == 1) {
        testox[6] = write(fnt1, 600, 280, 0, textos[33]);
    } else {
        testox[6] = write(fnt1, 600, 280, 0, textos[34]);
    }
    if (ops.op_music == 1) {
        testox[8] = write(fnt1, 600, 320, 0, textos[33]);
    } else {
        testox[8] = write(fnt1, 600, 320, 0, textos[34]);
    }
    if (ops.cd_audio == 1) {
        testox[10] = write(fnt1, 600, 360, 0, textos[33]);
    } else {
        testox[10] = write(fnt1, 600, 360, 0, textos[34]);
    }
    graph = 702;
    eligiendo = 1;
    elegido = 0;
    for (size = 0; size <= 100; size += 5) {
        co_await frame();
    }
    for (;;) {
        y = 180 + (40 * eligiendo);
        x = 25;
        if (key(_up) && eligiendo > 1) {
            while (key(_up)) co_await frame();
            eligiendo--;
        }
        if (key(_down) && eligiendo < 9) {
            while (key(_down)) co_await frame();
            eligiendo++;
        }
        if (eligiendo == 1 && (key(_enter) || key(_left) || key(_right))) {
            while (key(_enter) || key(_left) || key(_right)) co_await frame();
            if (ops.ventana == 0) {
                ops.ventana = 1;
                full_screen = 0;
                set_mode(800, 600, 16);
            } else {
                ops.ventana = 0;
                full_screen = 1;
                set_mode(800, 600, 16);
            }
            delete_text(testox[2]);
            if (ops.ventana == 0) {
                set_text_color(color_texto[0]);
                testox[2] = write(fnt1, 600, 200, 0, textos[33]);
            } else {
                set_text_color(color_texto[0]);
                testox[2] = write(fnt1, 600, 200, 0, textos[34]);
            }
        }
        if (eligiendo == 2 && (key(_enter) || key(_left) || key(_right))) {
            while (key(_enter) || key(_left) || key(_right)) co_await frame();
            if (ops.op_sombras == 0) ops.op_sombras = 1;
            else ops.op_sombras = 0;
            delete_text(testox[4]);
            if (ops.op_sombras == 1) {
                set_text_color(color_texto[0]);
                testox[4] = write(fnt1, 600, 240, 0, textos[33]);
            } else {
                set_text_color(color_texto[0]);
                testox[4] = write(fnt1, 600, 240, 0, textos[34]);
            }
        }
        if (eligiendo == 3 && (key(_enter) || key(_left) || key(_right))) {
            while (key(_enter) || key(_left) || key(_right)) co_await frame();
            if (ops.op_sonido == 0) ops.op_sonido = 1;
            else ops.op_sonido = 0;
            delete_text(testox[6]);
            if (ops.op_sonido == 1) {
                set_text_color(color_texto[0]);
                testox[6] = write(fnt1, 600, 280, 0, textos[33]);
            } else {
                set_text_color(color_texto[0]);
                testox[6] = write(fnt1, 600, 280, 0, textos[34]);
            }
        }
        if (eligiendo == 4 && (key(_enter) || key(_left) || key(_right))) {
            while (key(_enter) || key(_left) || key(_right)) co_await frame();
            if (ops.op_music == 0) ops.op_music = 1;
            else ops.op_music = 0;
            delete_text(testox[8]);
            if (ops.op_music == 1) {
                set_text_color(color_texto[0]);
                testox[8] = write(fnt1, 600, 320, 0, textos[33]);
            } else {
                set_text_color(color_texto[0]);
                testox[8] = write(fnt1, 600, 320, 0, textos[34]);
            }
        }
        if (eligiendo == 5 && (key(_enter) || key(_left) || key(_right))) {
            while (key(_enter) || key(_left) || key(_right)) co_await frame();
            if (ops.cd_audio == 0) ops.cd_audio = 1;
            else ops.cd_audio = 0;
            delete_text(testox[10]);
            if (ops.cd_audio == 1) {
                set_text_color(color_texto[0]);
                testox[10] = write(fnt1, 600, 360, 0, textos[33]);
            } else {
                set_text_color(color_texto[0]);
                testox[10] = write(fnt1, 600, 360, 0, textos[34]);
            }
        }
        if (eligiendo == 6 && key(_enter)) {
            while (key(_enter)) co_await frame();
            let_me_alone();
            delete_text(all_text);
            clear_screen();
            ops.op_lang = -1;
            id_lang = spawn<Elige_lenguaje>();
            co_return;
        }
        // `eligiendo==7 and key(_left) or key(_right)`: en Fénix AND y OR asocian
        // a la derecha, así que es eligiendo==7 AND (key(_left) OR key(_right)).
        if (eligiendo == 7 && (key(_left) || key(_right))) {
            if (key(_left) && ops.dificultad > 0) ops.dificultad--;
            if (key(_right) && ops.dificultad < 3) ops.dificultad++;
            while (key(_left) || key(_right)) co_await frame();
        }
        if (eligiendo == 8 && (key(_enter) || key(_left) || key(_right))) {  // (port)
            while (key(_enter) || key(_left) || key(_right)) co_await frame();
            toggle_colors16();
            delete_text(testox[0]);
            set_text_color(color_texto[0]);
            testox[0] = write(fnt1, 600, 480, 0, fx::colors16() ? textos[33] : textos[34]);
        }
        if (eligiendo == 9 && key(_enter)) {
            while (key(_enter)) co_await frame();
            let_me_alone();
            delete_text(all_text);
            spawn<Titulo>();
            co_return;
        }
        co_await frame();
    }
}

fx::Task Int3_tutorial::run() {
    int subids[10 + 1] = {};

    spawn<Musica>(10);
    velocidad = 300;
    modo_juego = 2;
    players = 1;
    ops.p1_personaje = 1;
    ready = 0;
    p1_muere = 0;
    p1_arma = 1;
    ganando = 0;
    dinamita = 0;
    bola_estrella = 0;
    relojarena = 0;
    p1_proteccion = 0;
    prisa = 0;
    raton = 0;
    matabolas = 0;
    delete_text(all_text);
    timer[9] = 0;
    spawn<Faderaro>(0);
    while (timer[9] < 150) co_await frame();
    p1_disparos[1] = 0;
    p1_disparos[2] = 0;  // reinicia p1_disparos
    bolas = 0;           // indica q no hay bolas en pantalla
    cheto_diox = 1;
    file_muneco1 = load_fpg("./fpg/chars1.fpg");
    file_muneco2 = load_fpg("./fpg/chars1.fpg");
    id_p1 = spawn<Muneco1>();
    spawn<Anim_global>();
    //	marcadores();
    timer[9] = 0;
    while (key(_enter) || mouse.middle) co_await frame();
    while (timer[9] < 70 && !key(_enter)) co_await frame();
    iniciando = 0;
    reloj = 0;
    put_screen(0, load_png("cosas/titulo.png"));
    transicion = 0;
    ready = 1;
    timer[7] = 0;
    co_await frame(3000);
    write(fnt1, 30, 30, 0, textos[66]);
    write(fnt3, 30, 90, 0, textos[67]);
    write(fnt3, 30, 130, 0, textos[68]);
    for (;;) {
        if (key(_enter)) break;
        if (key(_esc)) {
            primerapartida = 0;
            spawn<Titulo>();
            delete_text(all_text);
            co_return;
        }
        co_await frame();
    }
    delete_text(all_text);
    spawn<Grafico>(400, 300, 1, 2, 0, 0);
    while (key(_enter)) co_await frame();
    write(fnt3, 30, 30, 0, textos[69]);
    write(fnt3, 30, 70, 0, textos[70]);
    write(fnt3, 30, 100, 0, textos[71]);  // pulsa intro
    while (!key(_enter)) co_await frame();
    delete_text(all_text);
    while (key(_enter)) co_await frame();
    write(fnt3, 30, 30, 0, textos[72]);
    write(fnt3, 30, 70, 0, textos[73]);
    write(fnt3, 30, 100, 0, textos[74]);
    write(fnt3, 30, 130, 0, textos[75]);
    write(fnt3, 30, 160, 0, textos[76]);
    while (!key(_enter)) co_await frame();
    signal(id_p1, s_kill);
    delete_text(all_text);
    while (key(_enter)) co_await frame();
    write(fnt3, 30, 30, 0, textos[77]);
    write(fnt3, 30, 70, 0, textos[78]);
    write(fnt3, 30, 100, 0, textos[76]);
    p2_arma = 1;
    id_p2 = spawn<Muneco2>();
    while (!key(_enter)) co_await frame();
    signal(id_p2, s_kill);
    delete_text(all_text);
    while (key(_enter)) co_await frame();
    write(fnt3, 30, 30, 0, textos[79]);
    write(fnt3, 30, 70, 0, textos[80]);
    write(fnt3, 30, 100, 0, textos[81]);
    write(fnt3, 30, 130, 0, textos[82]);
    write(fnt3, 30, 160, 0, textos[71]);
    id_p1 = spawn<Muneco1>();
    while (!key(_enter)) co_await frame();
    delete_text(all_text);
    while (key(_enter)) co_await frame();
    write(fnt3, 30, 30, 0, textos[83]);
    write(fnt3, 30, 70, 0, textos[84]);
    write(fnt3, 30, 100, 0, textos[85]);
    spawn<Bola>(rand(30, 770), 200, 1, 0);
    spawn<Itemreloj>(3);
    while (bolas != 0) {
        if (p1_muere == 3) {
            delete_text(all_text);
            spawn<Musica>(8);
            write(fnt3, 30, 30, 0, textos[86]);
            co_await frame(30000);
            write(fnt3, 30, 70, 0, textos[87]);
            write(fnt3, 30, 100, 0, textos[85]);
            p1_muere = 0;
            spawn<Musica>(10);
            id_p1 = spawn<Muneco1>();
            ready = 1;
            spawn<Itemreloj>(3);
        }
        co_await frame();
    }
    delete_text(all_text);
    write(fnt3, 30, 30, 0, textos[88]);
    ganando = 1;
    co_await frame(10000);
    write(fnt3, 30, 70, 0, textos[89]);
    write(fnt3, 30, 100, 0, textos[90]);
    spawn<Bola>(200, 200, 5, 0);
    spawn<Bola>(600, 200, 5, 0);
    spawn<Itemreloj>(2);
    ganando = 0;
    spawn<Armap1>();
    while (bolas != 0) {
        if (p1_muere == 3) {
            delete_text(all_text);
            write(fnt3, 30, 70, 0, textos[91]);
            co_await frame(10000);
            // switch(p1_arma)
            if (p1_arma == 4) {
                delete_text(all_text);
                write(fnt3, 30, 100, 0, textos[92]);
                co_await frame(10000);
                matabolas = 1;
                p1_arma = 4;
            } else if (p1_arma == 2) {
                write(fnt3, 30, 100, 0, textos[93]);
                co_await frame(10000);
                p1_arma = 4;
            } else if (p1_arma == 1) {
                write(fnt3, 30, 100, 0, textos[94]);
                co_await frame(10000);
                p1_arma = 2;
            }
            p1_muere = 0;
            if (matabolas == 0) write(fnt3, 30, 130, 0, textos[90]);
            id_p1 = spawn<Muneco1>();
            ready = 1;
            spawn<Itemreloj>(5);
        }
        co_await frame();
    }
    delete_text(all_text);
    if (matabolas == 0) write(fnt3, 30, 30, 0, textos[95]);
    matabolas = 0;
    ganando = 1;
    co_await frame(20000);
    ready = 0;
    delete_text(all_text);
    co_await frame();
    p1_arma = 2;
    write(fnt3, 30, 70, 0, textos[96]);
    write(fnt3, 30, 100, 0, textos[97]);
    write(fnt3, 30, 130, 0, textos[71]);
    spawn<Bola>(150, 350, 1, 1);
    spawn<Bola>(220, 350, 6, 1);
    spawn<Bola>(290, 350, 10, 1);
    spawn<Bola>(360, 350, 13, 1);
    spawn<Bola>(440, 350, 17, 0);
    spawn<Bola>(520, 350, 19, 0);
    spawn<Bola>(600, 350, 20, 0);
    spawn<Bola>(680, 350, 21, 0);
    while (!key(_enter)) co_await frame();
    ready = 1;
    delete_text(all_text);
    write(fnt3, 30, 40, 0, textos[98]);
    ganando = 1;
    co_await frame(50000);
    delete_text(all_text);
    matabolas = 1;
    co_await frame(300);
    matabolas = 0;
    delete_text(all_text);
    spawn<Bola>(150, 350, 1, 1);
    write(fnt3, 30, 30, 0, textos[99]);
    co_await frame(40000);
    matabolas = 1;
    co_await frame(300);
    matabolas = 0;
    delete_text(all_text);
    write(fnt3, 30, 30, 0, textos[100]);
    spawn<Bola>(220, 350, 6, 1);
    co_await frame(40000);
    matabolas = 1;
    co_await frame(300);
    matabolas = 0;
    delete_text(all_text);
    write(fnt3, 30, 30, 0, textos[101]);
    spawn<Bola>(290, 350, 10, 1);
    co_await frame(40000);
    matabolas = 1;
    co_await frame(300);
    matabolas = 0;
    delete_text(all_text);
    write(fnt3, 30, 30, 0, textos[102]);
    spawn<Bola>(360, 350, 13, 1);
    co_await frame(40000);
    matabolas = 1;
    co_await frame(300);
    matabolas = 0;
    delete_text(all_text);
    write(fnt3, 30, 30, 0, textos[103]);
    spawn<Bola>(440, 350, 17, 0);
    co_await frame(40000);
    matabolas = 1;
    co_await frame(300);
    matabolas = 0;
    delete_text(all_text);
    write(fnt3, 30, 30, 0, textos[104]);
    spawn<Bola>(520, 350, 19, 0);
    co_await frame(40000);
    matabolas = 1;
    co_await frame(300);
    matabolas = 0;
    delete_text(all_text);
    write(fnt3, 30, 30, 0, textos[105]);
    spawn<Bola>(600, 350, 20, 0);
    co_await frame(40000);
    matabolas = 1;
    co_await frame(300);
    matabolas = 0;
    delete_text(all_text);
    write(fnt3, 30, 30, 0, textos[106]);
    write(fnt3, 30, 70, 0, textos[107]);
    spawn<Bola>(680, 350, 21, 0);
    co_await frame(40000);
    matabolas = 1;
    co_await frame(300);
    matabolas = 0;
    delete_text(all_text);
    ready = 0;
    write(fnt3, 30, 70, 0, textos[108]);
    write(fnt3, 30, 100, 0, textos[109]);
    subids[0] = spawn<Items>(200, 350, 1);
    subids[1] = spawn<Items>(240, 350, 2);
    subids[2] = spawn<Items>(280, 350, 3);
    subids[3] = spawn<Items>(320, 350, 4);
    subids[4] = spawn<Items>(360, 350, 5);
    subids[5] = spawn<Items>(400, 350, 6);
    subids[6] = spawn<Items>(440, 350, 7);
    subids[7] = spawn<Items>(480, 350, 8);
    subids[8] = spawn<Items>(520, 350, 9);
    while (!key(_enter)) co_await frame();
    delete_text(all_text);
    write(fnt3, 30, 70, 0, textos[110]);
    write(fnt3, 30, 100, 0, textos[71]);
    while (subids[9] < 9) {
        signal(subids[subids[9]], s_kill);
        subids[9]++;
        co_await frame();
    }
    spawn<Items>(520, 350, 9);
    co_await frame(20000);
    delete_text(all_text);
    p1_muere = 0;
    ganando = 0;
    ready = 1;
    write(fnt3, 30, 70, 0, textos[111]);
    while (exists<Items>()) co_await frame();
    ready = 0;
    delete_text(all_text);
    co_await frame();
    write(fnt3, 30, 70, 0, textos[112]);
    write(fnt3, 30, 100, 0, textos[113]);
    write(fnt3, 30, 130, 0, textos[71]);
    while (!key(_enter)) co_await frame();
    delete_text(all_text);
    write(fnt3, 30, 70, 0, textos[114]);
    p1_arma = 0;
    ready = 1;
    spawn<Bola>(200, 200, 5, 0);
    spawn<Bola>(600, 200, 16, 1);
    cheto_diox = 1;
    while (bolas > 0) {
        if (p1_estrella == 0) spawn<Estrella>();
        co_await frame();
    }
    ready = 0;
    delete_text(all_text);
    write(fnt3, 30, 70, 0, textos[115]);
    co_await frame(20000);
    delete_text(all_text);
    write(fnt3, 30, 70, 0, textos[116]);
    write(fnt3, 30, 100, 0, textos[117]);
    co_await frame(20000);
    write(fnt3, 30, 220, 0, textos[71]);
    while (!key(_enter)) co_await frame();
    primerapartida = 0;
    p1_estrella = 0;
    p2_estrella = 0;
    cheto_diox = 0;
    cheto_salto = 0;
    cheto_epilepsia = 0;
    let_me_alone();
    spawn<Titulo>();
}
