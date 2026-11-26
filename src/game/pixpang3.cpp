// PiX Pang 2.0: procesos de pixpang.prg, líneas 2309-3368
// (inicio, gameover, panic_mode, tour_mode, intro, elige_mod, grafico_alpha,
// texto_intro, texto_fondos, readyando, titulo, items, creditos, pa_largar,
// col_hielo, bloques).
//
// Nota sobre el orden de evaluación: Fénix evalúa siempre todos los operandos de
// AND/OR, y los argumentos de un proceso, de izquierda a derecha. En C++ el orden
// de los operandos de `|`/`&` y de los argumentos de una función no está definido,
// así que cuando hay varias llamadas con efectos (collision(), rand()) en la misma
// expresión se evalúan antes, en orden, en variables locales (una declaración con
// varios declaradores se evalúa de izquierda a derecha). collision() importa mucho:
// cada llamada sigue el recorrido de la anterior si es del mismo tipo.
#include "game/game.hpp"

// pixpang.prg:2309  inicio()
fx::Task Inicio::run() {
    partida_empieza();  // (online) a game starts (on its first level; later ones do nothing)
    p1_puntos += p1_bonus;
    p1_bonus = 0;
    p2_puntos += p2_bonus;
    p2_bonus = 0;
    // frame;
    let_me_alone();
    // faderaro(0);
    if (modo_juego == 2 && mundo != 0) spawn<Faderaro>(-1);
    else spawn<Faderaro>(0);
    iniciando = 1;
    ready = 0;
    p1_muere = 0;
    p2_muere = 0;
    p1_arma = 1;
    p2_arma = 1;
    ganando = 0;
    dinamita = 0;
    bola_estrella = 0;
    if (modo_juego == 2) prisa = 0;
    relojarena = 0;
    p1_proteccion = 0;
    p2_proteccion = 0;
    if (file_muneco1 > 1) unload_fpg(file_muneco1);
    if (file_muneco2 > 1) unload_fpg(file_muneco2);
    if (classic == 0) {
        if (ops.p1_personaje == 0) ops.p1_personaje = 1;
        if (ops.p1_personaje == 1) {
            p1_arma = 2;
            if ((atoi(ftime("%d", time())) > 23 && atoi(ftime("%m", time())) == 12) ||
                (atoi(ftime("%d", time())) < 8 && atoi(ftime("%m", time())) == 1))
                file_muneco1 = load_fpg("./fpg/charsxmas.fpg");
            else
                file_muneco1 = load_fpg("./fpg/chars1.fpg");
        }
        if (ops.p1_personaje == 2) {
            p1_arma = 3;
            file_muneco1 = load_fpg("./fpg/chars2.fpg");
        }
        if (ops.p1_personaje == 3) {
            p1_arma = 2;
            file_muneco1 = load_fpg("./fpg/chars3.fpg");
        }
        if (ops.p1_personaje == 4) {
            p1_arma = 2;
            file_muneco1 = load_fpg("./fpg/chars4.fpg");
        }
        if (ops.p1_personaje == 5) {
            p1_arma = 4;
            file_muneco1 = load_fpg("./fpg/chars5.fpg");
        }
        if (ops.p1_personaje == 6) {
            p1_arma = 2;
            file_muneco1 = load_fpg("./fpg/chars6.fpg");
        }
        if (ops.p1_personaje == 7) {
            p1_arma = 2;
            file_muneco1 = load_fpg("./fpg/chars7.fpg");
        }
        if (ops.p2_personaje == 0 && players != 1) ops.p2_personaje = 1;
        if (ops.p2_personaje == 1) {
            p2_arma = 2;
            if ((atoi(ftime("%d", time())) > 23 && atoi(ftime("%m", time())) == 12) ||
                (atoi(ftime("%d", time())) < 8 && atoi(ftime("%m", time())) == 1))
                file_muneco2 = load_fpg("./fpg/charsxmas.fpg");
            else
                file_muneco2 = load_fpg("./fpg/chars1.fpg");
        }
        if (ops.p2_personaje == 2) {
            p2_arma = 3;
            file_muneco2 = load_fpg("./fpg/chars2.fpg");
        }
        // (original) a diferencia del jugador 1, los personajes 3 y 4 del jugador 2
        // no reciben p2_arma=2 y se quedan con el arma 1.
        if (ops.p2_personaje == 3) file_muneco2 = load_fpg("./fpg/chars3.fpg");
        if (ops.p2_personaje == 4) file_muneco2 = load_fpg("./fpg/chars4.fpg");
        if (ops.p2_personaje == 5) {
            p2_arma = 4;
            file_muneco2 = load_fpg("./fpg/chars5.fpg");
        }
        if (ops.p2_personaje == 6) {
            p2_arma = 2;
            file_muneco2 = load_fpg("./fpg/chars6.fpg");
        }
        if (ops.p2_personaje == 7) {
            p2_arma = 2;
            file_muneco2 = load_fpg("./fpg/chars7.fpg");
        }
    }
    raton = 0;
    matabolas = 0;
    delete_text(all_text);  // borra textos
    put_screen(0, 0);       // borra fondo
    cont = 0;               // contador fondos
    timer[9] = 0;
    while (timer[9] < 150) co_await frame();
    p1_disparos[1] = 0;
    p1_disparos[2] = 0;  // reinicia p1_disparos
    p2_disparos[1] = 0;
    p2_disparos[2] = 0;  // reinicia p2_disparos
    bolas = 0;           // indica q no hay bolas en pantalla
    if (modo_juego == 1) spawn<Panic_mode>();

    if (modo_juego == 2) {
        spawn<Musica>(-1);
        spawn<Tour_mode>();
    }

    if (p1_vidas >= 0 && p2_vidas < 0 && players == 3) players = 1;
    if (p2_vidas >= 0 && p1_vidas < 0 && players == 3) players = 2;
    if (players == 1) {
        id_p1 = spawn<Muneco1>();
        if (odd(cheto_ayudante)) {
            spawn<Grafico>(751, 547, 922, -3, 0, 0);
            spawn<Personaje_demo2>();
        }
    }
    if (players == 2) {
        id_p2 = spawn<Muneco2>();
        if (odd(cheto_ayudante)) {
            spawn<Grafico>(50, 550, 921, -3, 0, 0);
            spawn<Personaje_demo1>();
        }
    }
    if (players == 3) {
        id_p1 = spawn<Muneco1>();
        id_p2 = spawn<Muneco2>();
    }
    if (modo_juego == 1 && jefe == 0) spawn<Fondos_panic>();
    if (modo_juego == 2) spawn<Pon_pantalla>(mundo);
    spawn<Anim_global>();
    spawn<Marcadores>();
    timer[9] = 0;
    //	While(key(_enter) OR mouse.middle) Frame; End
    //	While(timer[9]<70 AND !key(_enter)) Frame; End
    while (timer[9] < 70) co_await frame();

    if (jefe == 0) {
        spawn<Readyando>();
    } else {
        // switch(jefe)
        if (jefe == 1) {
            spawn<Fantasma>();
            spawn<Musica>(7);
        } else if (jefe == 2) {
            spawn<Fantasma>();
            spawn<Musica>(7);
        } else if (jefe == 3) {
            spawn<Fmars>();
        } else if (jefe == 4) {
            spawn<Jefe_gusano>();
            spawn<Musica>(7);
        } else if (jefe == 5) {
            spawn<Ultraball>();
            spawn<Fondos_tour>();
            spawn<Musica>(7);
        } else if (jefe == 6) {
            spawn<Maskara>();
            spawn<Musica>(7);
        }
    }

    p1_muere = 0;
    p2_muere = 0;
    p1_disparos[1] = 0;
    p1_disparos[2] = 0;  // reinicia p1_disparos
    p2_disparos[1] = 0;
    p2_disparos[2] = 0;  // reinicia p2_disparos
    ganando = 0;
    iniciando = 0;
    reloj = 0;
    transicion = 0;
}

// pixpang.prg:2407  gameover()
fx::Task Gameover::run() {
    [[maybe_unused]] int id_input = 0;
    [[maybe_unused]] int otro_texto = 0;
    [[maybe_unused]] int tupapa = 0;
    // (original) el let_me_alone() de abajo mata también el faderaro() recién lanzado.
    spawn<Faderaro>(img_pixpang);
    clear_screen();
    spawn<Musica>(-1);
    delete_text(all_text);
    let_me_alone();
    timer[9] = 0;
    while (timer[9] < 100) co_await frame();
    transicion = 0;
    p1_muere = 0;
    p2_muere = 0;
    timer[9] = 0;
    put_screen(0, img_pixpang);
    if (mundo < tour_levels) {
        write(fnt1, 400, 280, 4, "¿Continuar?");
        write(fnt1, 400, 320, 4, "(Y) Si    (N) No");
        while (!key(_n) && modo_juego == 2) {
            if (key(_y)) {
                p1_vidas = 10;
                p2_vidas = 10;
                p1_puntos = 0;
                p2_puntos = 0;
                let_me_alone();
                co_await frame();
                spawn<Inicio>();
                co_return;
            }
            co_await frame();
        }
    }
    spawn<Musica>(9);
    delete_text(all_text);
    while (key(_enter)) co_await frame();
    /*if(ops.records)
        if(p1_puntos>0)
            write(fnt1,400,300,4,TExtos[0]);
            write(fnt1,400,345,4,TExtos[2]);
            Set_text_color(color_texto[0]);
            id_input=Input(15,548,96,"AAAAA");
            write_int(fnt1,15,500,0,OFFSET p1_puntos);
            While(!key(_enter)) Frame; End
            nombrep1=entry;
            //enviarecords(p1_puntos,nombrep1,modo_juego);
            delete_text(all_text);
            signal(id_input,s_kill);
            suena(s2);
            While(key(_enter)) Frame; End
            timer[9]=0;
            while(timer[9]<300) frame; end
        end
        if(p2_puntos>0)
            write(fnt1,400,300,4,TExtos[1]);
            write(fnt1,400,345,4,TExtos[2]);
            Set_text_color(color_texto[0]);
            id_input=Input(15,548,96,"AAAAAA");
            write_int(fnt1,15,500,0,OFFSET p2_puntos);
            While(!key(_enter)) Frame; End
            nombrep2=entry;
            //enviarecords(p2_puntos,nombrep2,modo_juego);
            delete_text(all_text);
            signal(id_input,s_kill);
            timer[9]=0;
            While(timer[9]<300) Frame; End
        end
    End
    */
    spawn<Musica>(8);
    set_text_color(color_texto[0]);
    write(fnt1, 400, 300, 4, textos[4]);
    timer[9] = 0;
    while (torneo != 0 && !key(_esc)) co_await frame();
    while (timer[9] < 500 && !key(_space)) co_await frame();
    delete_text(all_text);
    entry = nombrep1;
    if (entry == "DIOX") {
        cheto_diox = 1;
        spawn<Suena>(s2);
    }
    if (entry == "EPI") {
        cheto_epilepsia = 1;
        spawn<Suena>(s2);
    }
    if (entry == "BARNEY") {
        cheto_borracho = 1;
        spawn<Suena>(s2);
    }
    if (entry == "HELP") {
        cheto_ayudante = 1;
        spawn<Suena>(s2);
    }
    delete_text(all_text);
    modo_juego = 0;
    // if(ops.records) records(); else titulo(); end
    spawn<Titulo>();
}

// pixpang.prg:2499  panic_mode()
fx::Task Panic_mode::run() {
    [[maybe_unused]] int txt_pausa = 0;
    int txt_fps = 0;
    int kindabolas = 0;
    dump_type = 0;
    restore_type = 0;
    p1_arma = 2;
    p2_arma = 2;
    modo_juego = 1;
    if (cont == 12) cont = 11;
    for (;;) {
        if (pixel_mola == 1 && ready == 1) {
            if (key(_m) && raton == 0) spawn<Coloca_raton>();
            if (key(_x)) matabolas = 1;
            else matabolas = 0;
            if (key(_r) && reloj == 0) {
                reloj = 1;
                spawn<Itemreloj>(5);
            }
            if (key(_f) && txt_fps == 0) txt_fps = write_int(fnt1, 0, 0, 0, &fps);
            if (key(_n)) spawn<Nube>();
            if (key(_q)) spawn<Personaje_demo1>();
            if (key(_w)) spawn<Personaje_demo2>();
        }
        if ((key(_alt) || key(_esc) || key(_p) || key(_enter) || key(95)) && !exists<Opciones>() && ready == 1) {
            spawn<Opciones>();
            ready = 0;
        }
        // rand() se ejecuta siempre (sin cortocircuito).
        if (((p1_bolas + p2_bolas) > 100) & (rand(0, 200) == 0) & (classic == 0)) spawn<Nube>();
        if (bolas >= 13 && prisa == 0) {
            prisa = 1;
            spawn<Hayprisa>();
        }
        if (bolas < 8 && prisa == 1) {
            prisa = 0;
            timer[8] = 0;
            spawn<Musica>(0);
        }
        if (key(_d) && key(_b) && key(_g) && torneo == 0) pixel_mola = 1;
        if (cont == 12 && ganando == 0 && bolas == 0 && ready == 1) {
            spawn<Ganar>();
            co_return;
        }
        if ((timer[7] > 1500 || bolas < 1) && jefe == 0 &&
            (ganando == 0 && ready == 1 && p1_bolas + p2_bolas < 550 && bola_estrella == 0 && matabolas == 0)) {
            timer[7] = 0;
            if (prisa == 1) {
                prisa = 0;
                timer[8] = 0;
                spawn<Musica>(0);
            }
            if (p1_bolas + p2_bolas < 200) kindabolas = rand(0, 2);
            else kindabolas = rand(0, 4);
            // (los rand() de los argumentos, en orden de izquierda a derecha)
            if (kindabolas == 0) {
                const int a1 = rand(60, 740), a4 = rand(0, 1);
                spawn<Bola>(a1, 150, 5, a4);
            }
            if (kindabolas == 1) {
                const int a1 = rand(60, 740), a4 = rand(0, 1);
                spawn<Bola>(a1, 150, 12, a4);
            }
            if (kindabolas == 2) {
                const int a1 = rand(60, 740), a4 = rand(0, 1);
                spawn<Bola>(a1, 150, 9, a4);
            }
            if (kindabolas == 3) {
                const int a1 = rand(60, 740), a4 = rand(0, 1);
                spawn<Bola>(a1, 150, 16, a4);
            }
            if (kindabolas == 4) {
                spawn<Bola>(-100, 150, 19, rand(0, 1));
                const int a3 = rand(19, 22), a4 = rand(0, 1);
                spawn<Bola>(900, 150, a3, a4);
            }
        }
        if (key(_alt) && key(_x)) {
            if (is_playing_cd()) stop_cd();
            fx::exit(0, 0);
        }
        if (zbolas < -200) zbolas = -1;
        if (players == 3) {
            if (p1_muere == 2 && p2_muere == 0) {
                p1_muere = 0;
                if (p1_vidas < 0) {
                    spawn<Inicio>();
                } else {
                    spawn<Vidasp1>();
                    id_p1 = spawn<Muneco1>();
                }
            }
            if (p2_muere == 2 && p1_muere == 0) {
                p2_muere = 0;
                if (p2_vidas < 0) {
                    spawn<Inicio>();
                } else {
                    spawn<Vidasp2>();
                    id_p2 = spawn<Muneco2>();
                }
            }
            if (p1_muere == 2 && p2_muere == 2 && (p1_vidas >= 0 || p2_vidas >= 0)) spawn<Inicio>();
            if (p1_muere == 2 && p1_vidas < 0 && p2_muere == 2 && p2_vidas < 0) spawn<Gameover>();
        }
        if (players == 2) {
            if (p2_muere == 2 && p2_vidas >= 0 && iniciando == 0) spawn<Inicio>();
            if (p2_muere == 2 && p2_vidas < 0) spawn<Gameover>();
        }
        if (players == 1) {
            if (p1_muere == 2 && p1_vidas >= 0 && iniciando == 0) spawn<Inicio>();
            if (p1_muere == 2 && p1_vidas < 0) spawn<Gameover>();
        }
        if (pixpangcd == 1 && ops.op_music == 1 && timer[8] > 13100 && jefe != 0) {
            timer[8] = 0;
            spawn<Musica>(0);
        }
        if (relojarena == 0 && jefe == 0) {
            // switch(ops.dificultad)
            if (ops.dificultad == 0) {
                velocidad = 600 - (p1_bolas / 3 + p2_bolas / 3);
            } else if (ops.dificultad == 1) {
                velocidad = 550 - (p1_bolas / 3 + p2_bolas / 3);
            } else if (ops.dificultad == 2) {
                velocidad = 500 - (p1_bolas / 3 + p2_bolas / 3);
            } else if (ops.dificultad == 3) {
                velocidad = 400 - (p1_bolas / 3 + p2_bolas / 3);
            }
        }
        co_await frame();
    }
}

// pixpang.prg:2574  tour_mode()
fx::Task Tour_mode::run() {
    [[maybe_unused]] int txt_pausa = 0;
    int txt_fps = 0;
    dump_type = 0;
    restore_type = 0;
    p1_bolas = 0;
    p2_bolas = 0;
    modo_juego = 2;
    cocos = 0;
    for (;;) {
        if (pixel_mola == 1 && ready == 1) {
            if (key(_m) && raton == 0) spawn<Coloca_raton>();
            if (key(_x)) matabolas = 1;
            else matabolas = 0;
            if (key(_r) && reloj == 0) {
                reloj = 1;
                spawn<Itemreloj>(5);
            }
            if (key(_e) && p1_estrella == 0) {
                while (key(_e)) co_await frame();
                spawn<Estrella>();
            }
            if (cocos < 3 && key(_c)) spawn<Cocodrilo>(rand(0, 1));
            if (cocos < 3 && key(_v)) spawn<Volador>();
            if (key(_f) && txt_fps == 0) txt_fps = write_int(fnt1, 0, 0, 0, &fps);
            if (key(_q)) spawn<Personaje_demo1>();
            if (key(_w)) spawn<Personaje_demo2>();
        }
        if (key(_g)) {
            p1_arma = 1;
            p2_arma = 1;
        }
        if ((key(_alt) || key(_esc) || key(_p) || key(_enter) || key(95)) && !exists<Opciones>() && ready == 1) {
            spawn<Opciones>();
            ready = 0;
        }
        // (online) the player on the other machine joins with their own 2
        if (players == 1 && (key(_2) || key_p2(_2)) && !cheto_ayudante) {
            players = 3;
            spawn<Suena>(s6);
            p2_vidas = 10;
            spawn<Faderaro>(-2);
            co_await frame();
            spawn<Inicio>();
        }
        if (players == 2 && key(_1)) {
            players = 3;
            spawn<Suena>(s6);
            p1_vidas = 10;
            spawn<Inicio>();
        }
        if (key(_d) && key(_b) && key(_g) && torneo == 0) pixel_mola = 1;
        if (bolas == 0 && ready == 1 && jefe == 0) {
            spawn<Ganar>();
            break;
        }
        if (key(_alt) && key(_x)) {
            if (is_playing_cd()) stop_cd();
            fx::exit(0, 0);
        }
        if (zbolas < -200) zbolas = -1;
        // rand() se ejecuta siempre (sin cortocircuito).
        if ((cocos < 3) & (rand(0, 2000) == 0) & (torneo == 0) & (jefe == 0)) {
            if (rand(0, 1) == 0) spawn<Cocodrilo>(rand(0, 1));
            else spawn<Volador>();
        }
        if (players == 3) {
            if (p1_muere == 2 && p2_muere == 2 && (p1_vidas >= 0 || p2_vidas >= 0) && iniciando == 0) {
                spawn<Musica>(-1);
                spawn<Faderaro>(-2);
                co_await frame();
                spawn<Inicio>();
            }
            if (p1_muere == 2 && p1_vidas < 0 && p2_muere == 2 && p2_vidas < 0) spawn<Gameover>();
        }
        if (players == 2) {
            if (p2_muere == 2 && p2_vidas >= 0 && iniciando == 0) {
                spawn<Musica>(-1);
                spawn<Faderaro>(-2);
                co_await frame();
                spawn<Inicio>();
            }
            if (p2_muere == 2 && p2_vidas < 0) spawn<Gameover>();
        }
        if (players == 1) {
            if (p1_muere == 2 && p1_vidas >= 0 && iniciando == 0) {
                spawn<Musica>(-1);
                spawn<Faderaro>(-2);
                co_await frame();
                spawn<Inicio>();
            }
            if (p1_muere == 2 && p1_vidas < 0) spawn<Gameover>();
        }
        if (relojarena == 0) {
            if (odd(p1_estrella)) {
                velocidad = 100;
            } else {
                // switch(ops.dificultad)
                if (ops.dificultad == 0) {
                    velocidad = 400;
                } else if (ops.dificultad == 1) {
                    velocidad = 300;
                } else if (ops.dificultad == 2) {
                    velocidad = 250;
                } else if (ops.dificultad == 3) {
                    velocidad = 200;
                }
            }
        }
        co_await frame();
    }
}

// pixpang.prg:2642  intro()
fx::Task Intro::run() {
    int id_panic = 0;
    int id_tour = 0;
    [[maybe_unused]] int id_elegido = 0;
    int txt_modo[1 + 1] = {};
    int txt_teclas[1 + 1] = {};
    [[maybe_unused]] int teclasp1 = 0;
    int id_graph1 = 0;
    int id_graph2 = 0;
    int mods = 0;
    players = 1;
    if (odd(op_guardar)) {
        if (odd(pixpangcd)) {
            if (file_exists("C:/PiXPang/tour.sav")) load("C:/PiXPang/tour.sav", mundo_alcanzado);
        } else {
            if (file_exists("./tour.sav")) load("./tour.sav", mundo_alcanzado);
        }
    }
    if (file_exists("./england/tour/eng1.pang")) {
        mod_england = 1;
        mod_england_png = load_image("./england/england.jpg");
    }
    if (file_exists("./andorra/tour/and1.pang")) {
        mod_andorra = 1;
        mod_andorra_png = load_image("./andorra/andorra.jpg");
    }
    if (odd(pixpangcd)) {
        if (file_exists("c:/PiXPang/custom/tour/cus1.pang")) {
            mod_custom = 1;
            mod_custom_png = load_image("c:/PiXPang/custom/custom.jpg");
            i = 1;
            cus_levels = 100;
            while (file_exists("c:/PiXPang/custom/tour/" + itoa(i) + ".pang")) {
                i++;
                cus_levels++;
                co_await frame();
            }
            i = 0;
        }
    } else {
        // (original) aquí no se carga mod_custom_png.
        if (file_exists("./custom/tour/cus1.pang")) {
            mod_custom = 1;
            i = 1;
            cus_levels = 100;
            while (file_exists("./custom/tour/" + itoa(i) + ".pang")) {
                i++;
                cus_levels++;
                co_await frame();
            }
            i = 0;
        }
    }
    while (key(_enter) || mouse.middle) co_await frame();
    spawn<Musica>(5);
    put_screen(0, 919);
    z = -1;
    alpha = 0;
    modo_juego = 1;
    x = 200;
    y = 200;
    graph = 910;
    spawn<Texto_intro>(textos[27], 0);
    id_tour = spawn<Grafico_alpha>(600, y, 913, 0);
    id_panic = spawn<Grafico_alpha>(200, y + 1, 911, 0);
    set_text_color(color_texto[0]);
    txt_modo[0] = write(fnt1, x, y + 120, 4, textos[7]);
    set_text_color(color_texto[0]);
    txt_teclas[0] = write(fnt1, 200, 480, 0, textos[5]);
    id_graph1 = spawn<Grafico>(80, 500, 501, -1, 0, 0);
    // (original) txt_modo[1] y txt_teclas[1] nunca se asignan: valen 0, y
    // delete_text(0) borra todos los textos.
    while (!key(_enter)) {
        if (alpha < 255 && ops.op_sombras == 1) alpha += 5;
        else alpha = 255;
        if (key(_left)) {
            delete_text(txt_modo[0]);
            delete_text(txt_modo[1]);
            modo_juego = 1;
            x = 200;
            y = 200;
            graph = 910;
            set_text_color(color_texto[0]);
            txt_modo[0] = write(fnt1, x, y + 120, 4, textos[7]);
        }
        if (key(_right)) {
            delete_text(txt_modo[0]);
            delete_text(txt_modo[1]);
            modo_juego = 2;
            x = 600;
            y = 200;
            graph = 912;
            set_text_color(color_texto[0]);
            txt_modo[0] = write(fnt1, x, y + 120, 4, textos[8]);
        }
        // If(key(_down) AND modo_juego==2 AND (mod_england==1 OR mod_andorra==1 OR mod_custom==1)) delete_text(txt_modo[0]); delete_text(txt_modo[1]); set_text_color(color_texto[0]); txt_modo[0]=write(fnt1,x,y+120,4,TExtos[9]); Else End
        // If(key(_up)) delete_text(txt_modo[0]); delete_text(txt_modo[1]); If(players==2) signal(id_graph2,s_kill); id_graph1=grafico(80,500,501,-1,0,0); End If(players==3) signal(id_graph2,s_kill); End players=1; delete_text(txt_teclas[0]); delete_text(txt_teclas[1]); set_text_color(color_texto[0]); txt_teclas[0]=write(fnt1,200,480,0,TEXTos[5]); modo_juego=3; x=400; y=250; graph=916; set_text_color(color_texto[0]); txt_modo[0]=write(fnt1,400,400,4,TExtos[10]); End
        if (key(_space)) {
            let_me_alone();
            modo_juego = 2;
            spawn<Crear_pantalla>();
        }
        if (key(_1) && modo_juego != 3) {
            if (players == 2) {
                signal(id_graph2, s_kill);
                id_graph1 = spawn<Grafico>(80, 500, 501, -1, 0, 0);
            }
            if (players == 3) signal(id_graph2, s_kill);
            players = 1;
            delete_text(txt_teclas[0]);
            delete_text(txt_teclas[1]);
            set_text_color(color_texto[0]);
            txt_teclas[0] = write(fnt1, 200, 480, 0, textos[5]);
        }
        if (key(_2) && modo_juego != 3) {
            if (players == 1) {
                signal(id_graph1, s_kill);
                id_graph2 = spawn<Grafico>(150, 500, 551, -1, 0, 0);
            }
            if (players == 3) signal(id_graph1, s_kill);
            players = 2;
            delete_text(txt_teclas[0]);
            delete_text(txt_teclas[1]);
            set_text_color(color_texto[0]);
            txt_teclas[0] = write(fnt1, 200, 480, 0, "1 Jugador (PuX)");
        }
        if (key(_3) && modo_juego != 3) {
            if (players == 1) id_graph2 = spawn<Grafico>(150, 500, 551, -1, 0, 0);
            if (players == 2) id_graph1 = spawn<Grafico>(80, 500, 501, -1, 0, 0);
            players = 3;
            delete_text(txt_teclas[0]);
            delete_text(txt_teclas[1]);
            set_text_color(color_texto[0]);
            txt_teclas[0] = write(fnt1, 200, 480, 0, textos[6]);
        }
        co_await frame();
    }
    dump_type = 0;
    restore_type = 0;
    if (key(_down) && modo_juego == 1) {
        p1_bolas = 551;
        spawn<Suena>(s6);
    }
    if (key(_down) && modo_juego == 2 && (mod_england == 1 || mod_andorra == 1 || mod_custom == 1)) {
        mundo = 100;
        mods = 1;
        spawn<Suena>(s6);
    }
    if (key(_alt) && modo_juego == 2) {
        mundo = mundo_alcanzado;
        spawn<Suena>(s6);
    }
    if (!key(_down) || (key(_down) && modo_juego == 2 && (mod_england != 1 && mod_andorra != 1 && mod_custom != 1))) {
        spawn<Suena>(s2);
    }
    delete_text(txt_modo[0]);
    delete_text(txt_modo[1]);
    while (x != 400) {
        if (x < 400) x += 5;
        else x -= 5;
        if (modo_juego == 2) {
            if (odd(mods)) {
                set_text_color(color_texto[0]);
                txt_modo[0] = write(fnt1, x, y + 120, 4, textos[9]);
            } else {
                set_text_color(color_texto[0]);
                txt_modo[0] = write(fnt1, x, y + 120, 4, textos[8]);
            }
        }
        if (modo_juego == 1) {
            set_text_color(color_texto[0]);
            txt_modo[0] = write(fnt1, x, y + 120, 4, textos[7]);
        }
        if (modo_juego == 3) {
            set_text_color(color_texto[0]);
            txt_modo[0] = write(fnt1, 400, 400, 4, textos[10]);
        }
        co_await frame();
        delete_text(txt_modo[0]);
        delete_text(txt_modo[1]);
    }
    while (alpha > 10 && ops.op_sombras == 1) {
        alpha -= 5;
        size++;
        co_await frame();
    }
    graph = borrar;
    if (odd(mods)) {
        spawn<Elige_mod>();
        co_return;
    } else {
        mod_custom = 0;
        mod_andorra = 0;
        mod_england = 0;
    }
    timer[0] = 0;
    if (modo_juego == 2) spawn<Faderaro>(img_pixpang);
    if (modo_juego == 1) spawn<Faderaro>(img_pixpang);
    if (modo_juego == 3) {
        spawn<Faderaro>(img_pixpang);
        signal(id_graph1, s_kill);
        dump_type = 1;
        restore_type = -1;
    }
    while (timer[0] < 300) {
        co_await frame();
    }
    timer[5] = 0;
    if (modo_juego == 1 || modo_juego == 3) {
        timer[8] = 0;
        spawn<Musica>(0);
    }
    if (modo_juego != 3) spawn<Inicio>();
    else spawn<Modo_safari>();
}

// pixpang.prg:2776  elige_mod()
fx::Task Elige_mod::run() {
    int opcion = 0;
    let_me_alone();
    delete_text(all_text);
    while (key(_enter)) co_await frame();
    write(fnt1, 400, 400, 4, textos[11]);
    opcion = 3;
    graph = mod_custom_png;
    x = 400;
    y = 300;
    if (ops.op_sombras == 1) alpha = 255;
    do {
        if (key(_left) && mod_england == 1) {
            opcion = 1;
            x = 200;
            y = 200;
            graph = mod_england_png;
            delete_text(all_text);
            write(fnt1, 200, 320, 4, textos[12]);
        }
        if (key(_right) && mod_andorra == 1) {
            opcion = 2;
            x = 600;
            y = 200;
            graph = mod_andorra_png;
            delete_text(all_text);
            write(fnt1, 600, 320, 4, textos[13]);
        }
        if (key(_down) && mod_custom == 1) {
            opcion = 3;
            x = 400;
            y = 300;
            graph = mod_custom_png;
            delete_text(all_text);
            write(fnt1, 400, 400, 4, textos[11]);
        }
        co_await frame();
    } while (!(key(_enter)));
    while (alpha > 10 && ops.op_sombras == 1) {
        alpha -= 5;
        size++;
        co_await frame();
    }
    mod_england = 0;
    mod_andorra = 0;
    mod_custom = 0;
    if (opcion == 1) mod_england = 1;
    if (opcion == 2) mod_andorra = 1;
    if (opcion == 3) mod_custom = 1;
    timer[0] = 0;
    spawn<Faderaro>(img_pixpang);
    while (timer[0] < 300) {
        co_await frame();
    }
    timer[5] = 0;
    spawn<Inicio>();
}

// pixpang.prg:2814  grafico_alpha(x,y,graph,flags)
fx::Task Grafico_alpha::run() {
    if (ops.op_sombras == 1) alpha = 0;
    while (!key(_enter)) {
        if (alpha < 250 && ops.op_sombras == 1) alpha += 5;
        co_await frame();
    }
    while (alpha > 10 && ops.op_sombras == 1) {
        alpha -= 5;
        co_await frame();
    }
}

// pixpang.prg:2827  texto_intro(string txt_intro,int tipo)
fx::Task Texto_intro::run() {
    int texto[1 + 1] = {};
    x = 1100;
    y = 530;
    // (original) texto[1] nunca se asigna: vale 0, y delete_text(0) borra todos
    // los textos (también los de los demás procesos).
    while (x > 5 && !key(_enter)) {
        if (x > 150) x -= 5;
        x -= 5;
        set_text_color(color_texto[0]);
        texto[0] = write(fnt1, x, y, 0, txt_intro);
        co_await frame();
        delete_text(texto[0]);
        delete_text(texto[1]);
    }
    x = 0;
    set_text_color(color_texto[0]);
    texto[0] = write(fnt1, x, y, 0, txt_intro);
    while (tipo == 1) {
        delete_text(texto[0]);
        delete_text(texto[1]);
        co_await frame(3000);
        set_text_color(color_texto[0]);
        texto[0] = write(fnt1, x, y, 0, txt_intro);
        co_await frame(5000);
    }
}

// pixpang.prg:2855  texto_fondos(String creador)
fx::Task Texto_fondos::run() {
    int timr = 0;
    // desactivado por ahora
    co_return;
    // ...
    // (txt_fondos sin índice es txt_fondos[0], como en Fénix)
    x = 1100;
    y = 40;
    if (txt_fondos[0] != 0) delete_text(txt_fondos[0]);
    while (x > 25) {
        if (x > 100) x -= 5;
        x -= 5;
        set_text_color(color_texto[0]);
        txt_fondos[0] = write(fnt1, x, y, 0, creador);
        co_await frame();
        delete_text(txt_fondos[0]);
    }
    timr = 0;
    while (timr < 300) {
        timr++;
        set_text_color(color_texto[0]);
        txt_fondos[0] = write(fnt1, x, y, 0, creador);
        co_await frame();
        delete_text(txt_fondos[0]);
    }
    while (x > -300) {
        x -= 5;
        set_text_color(color_texto[0]);
        txt_fondos[0] = write(fnt1, x, y, 0, creador);
        co_await frame();
        delete_text(txt_fondos[0]);
    }
    delete_text(txt_fondos[0]);
}

// pixpang.prg:2891  readyando()
fx::Task Readyando::run() {
    ready = 0;
    x = 400;
    y = 250;
    z = -256;
    if (torneo == 1) {
        while (!key(_enter)) co_await frame();
    }
    timer[9] = 0;
    if (ops.op_sombras == 0) {
        while (timer[9] < 300) {
            file = fpg_lang;
            graph = 415;
            ready = 0;
            if (animglobal < 30 && timer[9] > 100) graph = borrar;
            co_await frame();
        }
    } else {
        // way to 2.0!!
        file = fpg_lang;
        graph = 415;
        ready = 0;
        for (alpha = 0; alpha <= 255; alpha += 7) co_await frame();
        for (alpha = 255; alpha >= 0; alpha -= 7) co_await frame();
        for (alpha = 0; alpha <= 255; alpha += 7) co_await frame();
        for (alpha = 255; alpha >= 0; alpha -= 7) co_await frame();
        for (alpha = 0; alpha <= 255; alpha += 10) co_await frame();
        co_await frame(2000);
        if (modo_juego == 2 && jefe == 0) {
            spawn<Musica>(1);
        }
        ready = 1;
        for (alpha = 255; alpha >= 0; alpha -= 10) {
            size++;
            co_await frame();
        }
        co_return;
    }
    if (modo_juego == 2 && jefe == 0) {
        spawn<Musica>(1);
    }
    ready = 1;
}

// pixpang.prg:2933  titulo()
fx::Task Titulo::run() {
    [[maybe_unused]] int tamanio = 0;
    int tiempo = 0;
    partida_termina();  // (online) back to the title: the game under way, if any, is over
    i = 0;
    while (i < 400) {
        id_bolas[i] = 0;
        i++;
    }

    while (file_exists("./tour/" + itoa(tour_levels + 1) + ".pang")) {
        tour_levels++;
    }

    let_me_alone();
    spawn<Lee_cadenas>();
    if (fpg_lang == 0 && classic == 0) fpg_lang = load_fpg("./fpg/pixpang_eng.fpg");
    stop_scroll(0);
    delete_text(all_text);
    clear_screen();
    spawn<Pa_largar>();
    while (key(_enter)) co_await frame();
    tiempo = 5 * efepeese;
    p1_vidas = 10;
    p1_bolas = 0;
    p1_bonus = 0;
    p1_puntos = 0;
    p2_vidas = 10;
    p2_bolas = 0;
    p2_bonus = 0;
    p2_puntos = 0;
    matabolas = 0;
    mundo = 0;
    reloj = 0;
    jefe = 0;
    if (classic == 0) {
        spawn<Int3titulo>();
        co_return;
    }
    if (ops.op_sombras == 1) alpha = 155;
    size = 0;
    x = 400;
    y = 300;
    graph = img_pixpang;
    dump_type = 1;
    restore_type = 1;
    spawn<Texto_intro>(textos[35], 1);
    while (size < 100 && !key(_enter) && !key(_esc) && !key(_l) && !key(_space)) {
        size++;
        if (alpha < 255) alpha++;
        co_await frame();
    }
    alpha = 255;
    size = 100;
    while (!key(_enter)) {
        p1_muere = 0;
        p2_muere = 0;
        ganando = 0;
        players = 0;
        modo_juego = 0;
        if (key(_esc) || key(_p) || key(_enter) || key(95)) {
            spawn<Opciones>();
            ready = 0;
            while (ready == 0) co_await frame();
        }
        if (key(_l)) {
            let_me_alone();
            id_lang = spawn<Elige_lenguaje>();
            co_await frame();
            co_return;
        }
        tiempo--;
        if (tiempo < 0) {
            if (que_toca == 0) {
                let_me_alone();
                spawn<Demo>();
                que_toca = 1;
                co_return;
            } else {
                spawn<Creditos>();
                que_toca = 0;
                co_return;
            }
        }
        co_await frame();
    }
    spawn<Suena>(s2);
    while (size < 200) {
        size++;
        if (ops.op_sombras == 1) alpha -= 3;
        co_await frame();
    }
    let_me_alone();
    delete_text(all_text);
    dump_type = 1;
    restore_type = 1;
    co_await frame(200);
    dump_type = 0;
    restore_type = 0;
    co_await frame();
    spawn<Intro>();
}

// pixpang.prg:3014  items(x,y,item)
fx::Task Items::run() {
    int tuerestonto = 0;
    int aleatorio = 0;
    int toca = 0;
    z = 1;
    if (item == 0) graph = 425;  // reloj arena
    if (item == 1) graph = 419;  // reloj
    if (item == 2) {             // piña
        aleatorio = rand(420, 423);
        graph = aleatorio;
    }
    if (item == 3) graph = 411;  // pistola doble
    if (item == 4) graph = 412;  // gancho
    if (item == 5) graph = 413;  // metralleta
    if (item == 6) {             // protector
        graph = 424;
        size = 150;
    }
    if (item == 7) {  // vida
        graph = 400;
        if (rand(0, 2) != 1 && primerapartida == 0) co_return;
    }
    if (item == 8) graph = 426;  // dinamita
    if (item == 9) graph = 519;  // estrella
    if (item == 10) {            // bola!!
        spawn<Bola>(x, y, 19, rand(0, 1));
        bolas--;
        co_return;
    }
    while (tuerestonto < (5 * efepeese)) {
        if (item == 7) {
            // switch(players)
            if (players == 3) {
                if (animglobal < 30) {
                    file = file_muneco1;
                    graph = 400;
                } else {
                    file = file_muneco2;
                    graph = 401;
                }
            } else if (players == 2) {
                file = file_muneco2;
                graph = 401;
            } else if (players == 1) {
                file = file_muneco1;
                graph = 400;
            }
        }
        if (ready == 1) tuerestonto += 3;
        if (aleatorio == 1 && item == 6) {
            size += 3;
            if (size >= 150) aleatorio = 0;
        }
        if (aleatorio == 0 && item == 6) {
            size -= 3;
            if (size <= 50) aleatorio = 1;
        }
        if (aleatorio == 1 && item == 9) {
            size++;
            angle += 15000;
            if (size >= 70) aleatorio = 0;
        }
        if (aleatorio == 0 && item == 9) {
            size--;
            angle += 15000;
            if (size <= 40) aleatorio = 1;
        }
        if (!collision<Grafico>() && ready == 1 && cheto_borracho == 0) {
            if ((toca = collision<Bloques>())) {
                if (P(toca).y < y) {
                    y += 6;
                    tuerestonto = 0;
                }
            } else {
                y += 6;
                tuerestonto = 0;
            }
        }
        // (original) si el collision(Type grafico) de arriba encontró uno, este
        // sigue el recorrido a partir de él.
        if (!collision<Grafico>() && ready == 1 && cheto_borracho == 1) {
            y -= 6;
            tuerestonto = 0;
        }
        if (const int c1 = collision<Dispcab>(), c2 = collision<Dispcab2>(); (c1 || c2) && item == 2) {
            p1_puntos += 2400;
            spawn<Suena>(s10);
            break;
        }
        if (collision<Muneco1>() && p1_muere == 0) {
            if (item == 0) spawn<Relojarena>();  // reloj arena
            if (item == 1 && jefe == 0) {        // reloj
                if (reloj == 0) spawn<Itemreloj>(rand(3, 7));
                else secs += 4 * 60;
            }
            if (item == 2) {  // piña
                p1_puntos += 2400;
                spawn<Suena>(s10);
            }
            if (item == 3) {  // pistola doble
                p1_arma = 2;
                spawn<Suena>(s3);
                signal(p1_disparos[1], s_kill);
                signal(p1_disparos[2], s_kill);
                p1_disparos[1] = 0;
                p1_disparos[2] = 0;
            }
            if (item == 4) {  // gancho
                p1_arma = 3;
                spawn<Suena>(s3);
                signal(p1_disparos[1], s_kill);
                signal(p1_disparos[2], s_kill);
                p1_disparos[1] = 0;
                p1_disparos[2] = 0;
            }
            if (item == 5) {  // metralleta
                p1_arma = 4;
                spawn<Suena>(s3);
                signal(p1_disparos[1], s_kill);
                signal(p1_disparos[2], s_kill);
                p1_disparos[1] = 0;
                p1_disparos[2] = 0;
            }
            if (item == 6 && p1_proteccion == 0) {  // protector
                p1_proteccion = 1;
                if (p1_estrella == 0) spawn<Proteccion>(1);
                spawn<Suena>(s11);
            }
            if (item == 9) spawn<Estrella>();  // estrella!!
            if (item == 7) {                   // vida
                p1_vidas++;
                spawn<Suena>(s6);
            }
            if (item == 8 && dinamita == 0) {  // dinamita
                dinamita = 1;
                spawn<Suena>(s15);
                graph = borrar;
                co_await frame(4000);
                dinamita = 0;
            }
            break;
        }
        if (collision<Muneco2>() && p2_muere == 0) {
            if (item == 0) spawn<Relojarena>();  // reloj arena
            if (item == 1 && jefe == 0) {        // reloj
                if (reloj == 0) spawn<Itemreloj>(rand(3, 7));
                else secs += 4 * 60;
            }
            if (item == 2) {  // piña
                p2_puntos += 2400;
                spawn<Suena>(s10);
            }
            if (item == 3) {  // pistola doble
                p2_arma = 2;
                spawn<Suena>(s3);
                signal(p2_disparos[1], s_kill);
                signal(p2_disparos[2], s_kill);
                p2_disparos[1] = 0;
                p2_disparos[2] = 0;
            }
            if (item == 4) {  // gancho
                p2_arma = 3;
                spawn<Suena>(s3);
                signal(p2_disparos[1], s_kill);
                signal(p2_disparos[2], s_kill);
                p2_disparos[1] = 0;
                p2_disparos[2] = 0;
            }
            if (item == 5) {  // metralleta
                p2_arma = 4;
                spawn<Suena>(s3);
                signal(p2_disparos[1], s_kill);
                signal(p2_disparos[2], s_kill);
                p2_disparos[1] = 0;
                p2_disparos[2] = 0;
            }
            if (item == 6 && p2_proteccion == 0) {  // protector
                p2_proteccion = 1;
                if (p2_estrella == 0) spawn<Proteccion>(2);
                spawn<Suena>(s11);
            }
            if (item == 9) spawn<Estrella>();  // estrella!!
            if (item == 7) {                   // vida
                p2_vidas++;
                spawn<Suena>(s6);
            }
            if (item == 8 && dinamita == 0) {  // dinamita
                // (original) para el jugador 2 no suena s15.
                dinamita = 1;
                graph = borrar;
                co_await frame(4000);
                dinamita = 0;
            }
            break;
        }

        if (tuerestonto > (3 * efepeese)) {
            if (flags == 0) flags = 4;
            else flags = 0;
        }
        co_await frame(200);
    }
}

// pixpang.prg:3106  creditos()
fx::Task Creditos::run() {
    int tiempo = 0;
    int texto1[1 + 1] = {};
    int texto1_x = 0;
    int texto1_y = 0;
    int texto2[1 + 1] = {};
    int texto2_x = 0;
    int texto2_y = 0;
    dump_type = 0;
    restore_type = 0;
    let_me_alone();
    while (key(_enter)) co_await frame();
    spawn<Pa_largar>();
    spawn<Musica>(2);
    put_screen(0, img_pixpang);
    transicion = 0;
    tiempo = 5 * efepeese;
    texto1_x = 400;
    texto1_y = 850;
    texto2_x = 400;
    texto2_y = -200;
    z = -2;
    while (tiempo > 0 && !key(_enter)) {
        if (texto1_y > 350) texto1_y -= 3;
        if (texto2_y < 300) texto2_y += 3;
        if (texto1_y <= 350 && texto2_y >= 300) tiempo--;
        texto2[1] = write(fnt1, texto2_x + 3, texto2_y + 3, 4, textos[14]);
        set_text_color(color_texto[0]);
        texto1[0] = write(fnt1, texto1_x, texto1_y, 4, "[PiXeL] (Pablo A. Navarro)");
        texto2[0] = write(fnt1, texto2_x, texto2_y, 4, textos[14]);
        co_await frame();
        delete_text(all_text);
    }
    tiempo = 5 * efepeese;
    texto1_x = -400;
    texto1_y = 300;
    texto2_x = 1200;
    texto2_y = 350;
    z = -2;
    while (tiempo > 0 && !key(_enter)) {
        if (texto1_x < 400) texto1_x += 5;
        if (texto2_x > 400) texto2_x -= 5;
        if (texto1_x >= 400 && texto2_x <= 400) tiempo--;
        set_text_color(color_texto[0]);
        texto1[0] = write(fnt1, texto1_x, texto1_y, 4, textos[15]);
        texto2[0] = write(fnt1, texto2_x, texto2_y, 4, "Benny Beat");
        co_await frame();
        delete_text(all_text);
    }
    tiempo = 5 * efepeese;
    texto1_x = 400;
    texto1_y = 850;
    texto2_x = 400;
    texto2_y = -200;
    z = -2;
    while (tiempo > 0 && !key(_enter)) {
        if (texto1_y > 350) texto1_y -= 3;
        if (texto2_y < 300) texto2_y += 3;
        if (texto1_y <= 350 && texto2_y >= 300) tiempo--;
        set_text_color(color_texto[1]);
        texto1[1] = write(fnt1, texto1_x + 3, texto1_y + 3, 4, "Carles V. Ginés Muñoz");
        texto2[1] = write(fnt1, texto2_x + 3, texto2_y + 3, 4, textos[16]);
        set_text_color(color_texto[0]);
        texto1[0] = write(fnt1, texto1_x, texto1_y, 4, "Carles V. Ginés Muñoz");
        texto2[0] = write(fnt1, texto2_x, texto2_y, 4, textos[16]);
        co_await frame();
        delete_text(all_text);
    }
    tiempo = 5 * efepeese;
    texto1_x = -400;
    texto1_y = 300;
    texto2_x = 1200;
    texto2_y = 350;
    z = -2;
    while (tiempo > 0 && !key(_enter)) {
        if (texto1_x < 400) texto1_x += 5;
        if (texto2_x > 400) texto2_x -= 5;
        if (texto1_x >= 400 && texto2_x <= 400) tiempo--;
        set_text_color(color_texto[1]);
        texto1[1] = write(fnt1, texto1_x + 3, texto1_y + 3, 4, textos[17]);
        texto2[1] = write(fnt1, texto2_x + 3, texto2_y + 3, 4, textos[18]);
        set_text_color(color_texto[0]);
        texto1[0] = write(fnt1, texto1_x, texto1_y, 4, textos[17]);
        texto2[0] = write(fnt1, texto2_x, texto2_y, 4, textos[18]);
        co_await frame();
        delete_text(all_text);
    }
    tiempo = 5 * efepeese;
    texto1_x = 400;
    texto1_y = 850;
    texto2_x = 400;
    texto2_y = -200;
    z = -2;
    while (tiempo > 0 && !key(_enter)) {
        if (texto1_y > 350) texto1_y -= 3;
        if (texto2_y < 300) texto2_y += 3;
        if (texto1_y <= 350 && texto2_y >= 300) tiempo--;
        set_text_color(color_texto[1]);
        texto1[1] = write(fnt1, texto1_x + 3, texto1_y + 3, 4, "¡¡FCloud & [ICEMAN]!!");
        texto2[1] = write(fnt1, texto2_x + 3, texto2_y + 3, 4, textos[19]);
        set_text_color(color_texto[0]);
        texto1[0] = write(fnt1, texto1_x, texto1_y, 4, "¡¡FCloud & [ICEMAN]!!");
        texto2[0] = write(fnt1, texto2_x, texto2_y, 4, textos[19]);
        co_await frame();
        delete_text(all_text);
    }

    tiempo = 5 * efepeese;
    texto1_x = 400;
    texto1_y = 850;
    texto2_x = 2800;
    texto2_y = -200;
    z = -2;
    while (texto2_x > -1800 && !key(_enter)) {
        if (texto1_y > 300) texto1_y -= 3;
        if (texto2_y < 350) texto2_y += 3;
        if (texto2_y >= 350) texto2_x -= 8;
        set_text_color(color_texto[1]);
        texto1[1] = write(fnt1, texto1_x + 3, texto1_y + 3, 4, textos[20]);
        texto2[1] = write(fnt1, texto2_x + 3, texto2_y + 3, 4,
                          "Laura, Ashura, Nicolás, Carles, Antonio, Sigmar, Cygnus, Alejo, Virginia, Jaheira, MCD, "
                          "Ari, Liane, ...");
        set_text_color(color_texto[0]);
        texto1[0] = write(fnt1, texto1_x, texto1_y, 4, textos[20]);
        texto2[0] = write(fnt1, texto2_x, texto2_y, 4,
                          "Laura, Ashura, Nicolás, Carles, Antonio, Sigmar, Cygnus, Alejo, Virginia, Jaheira, MCD, "
                          "Ari, Liane, ...");
        co_await frame();
        delete_text(all_text);
    }
    tiempo = 5 * efepeese;
    texto1_x = -400;
    texto1_y = 300;
    texto2_x = 1200;
    texto2_y = 350;
    z = -2;
    while (tiempo > 0 && !key(_enter)) {
        if (texto1_x < 400) texto1_x += 10;
        if (texto2_x > 400) texto2_x -= 10;
        if (texto1_x >= 400 && texto2_x <= 400) tiempo--;
        set_text_color(color_texto[1]);
        texto1[1] = write(fnt1, texto1_x + 3, texto1_y + 3, 4, textos[21]);
        texto2[1] = write(fnt1, texto2_x + 3, texto2_y + 3, 4, textos[22]);
        set_text_color(color_texto[0]);
        texto1[0] = write(fnt1, texto1_x, texto1_y, 4, textos[21]);
        texto2[0] = write(fnt1, texto2_x, texto2_y, 4, textos[22]);
        co_await frame();
        delete_text(all_text);
    }
    if (ganando == 1 && modo_juego == 2) {
        tiempo = 5 * efepeese;
        texto1_x = 400;
        texto1_y = 850;
        texto2_x = 400;
        texto2_y = -200;
        z = -2;
        while (tiempo > 0 && !key(_enter)) {
            if (texto1_y > 350) texto1_y -= 3;
            if (texto2_y < 300) texto2_y += 3;
            if (texto1_y <= 350 && texto2_y >= 300) tiempo--;
            set_text_color(color_texto[1]);
            texto1[1] = write(fnt1, texto1_x + 3, texto1_y + 3, 4, textos[23]);
            texto2[1] = write(fnt1, texto2_x + 3, texto2_y + 3, 4, textos[24]);
            set_text_color(color_texto[0]);
            texto1[0] = write(fnt1, texto1_x, texto1_y, 4, textos[23]);
            texto2[0] = write(fnt1, texto2_x, texto2_y, 4, textos[24]);
            co_await frame();
            delete_text(all_text);
        }
    }
    if (ganando == 1 && modo_juego == 3) {
        tiempo = 5 * efepeese;
        texto1_x = 400;
        texto1_y = 850;
        texto2_x = 400;
        texto2_y = -200;
        z = -2;
        while (tiempo > 0 && !key(_enter)) {
            if (texto1_y > 350) texto1_y -= 3;
            if (texto2_y < 300) texto2_y += 3;
            if (texto1_y <= 350 && texto2_y >= 300) tiempo--;
            set_text_color(color_texto[1]);
            texto1[1] = write(fnt1, texto1_x + 3, texto1_y + 3, 4, textos[25]);
            texto2[1] = write(fnt1, texto2_x + 3, texto2_y + 3, 4, textos[26]);
            set_text_color(color_texto[0]);
            texto1[0] = write(fnt1, texto1_x, texto1_y, 4, textos[25]);
            texto2[0] = write(fnt1, texto2_x, texto2_y, 4, textos[26]);
            co_await frame();
            delete_text(all_text);
        }
    }
    clear_screen();
    if (ganando == 1) {
        ganando = 0;
        spawn<Gameover>();
    } else {
        if (odd(ops.records)) spawn<Records>();
        else spawn<Titulo>();
    }
}

// pixpang.prg:3259  pa_largar()
fx::Task Pa_largar::run() {
    for (;;) {
        if (key(_alt) && key(_x)) {
            if (is_playing_cd()) stop_cd();
            fx::exit(0, 0);
        }
        co_await frame();
    }
}

// pixpang.prg:3267  col_hielo(x,y)
fx::Task Col_hielo::run() {
    graph = 438;
    alpha = 0;
    for (;;) {
        co_await frame();
    }
}

// pixpang.prg:3276  bloques(x,y,regalo,tipo)
fx::Task Bloques::run() {
    int id_disp = 0;
    int rompible = 0;
    z = 2;
    if (tipo == 1) {
        graph = 427;
        rompible = 1;
    }
    if (tipo == 2) {
        graph = 428;
        rompible = 1;
    }
    if (tipo == 3) {
        spawn<Escaleras>(x, y);
        co_return;
    }
    if (tipo == 4) {
        graph = 430;
        rompible = 0;
    }
    if (tipo == 5) {
        graph = 431;
        rompible = 0;
    }
    if (tipo == 6) {
        graph = 432;
        rompible = 1;
    }
    if (tipo == 7) {
        graph = 433;
        rompible = 1;
    }
    if (tipo == 8) {
        graph = 434;
        rompible = 1;
    }
    if (tipo == 9) {
        graph = 435;
        rompible = 0;
    }
    if (tipo == 10) {
        graph = 436;
        rompible = 0;
    }
    if (tipo == 11) {
        graph = 437;
        rompible = 1;
    }
    if (tipo == 12) {
        graph = 438;
        z = -1;
        spawn<Col_hielo>(x, y - 10);
        rompible = 0;
    }
    if (regalo == 10 && rompible == 1) bolas++;
    ancho = graphic_info(0, graph, g_wide);
    alto = graphic_info(0, graph, g_height);
    if (cheto_borracho == 1) angle = rand(0, 360) * 1000;
    // Repeat ... Until(...): la condición del Until está al final del cuerpo.
    for (;;) {
        if (x == 0 || y == 0) break;
        if (const int c1 = collision<Cachodisp>(), c2 = collision<Cachodisp2>();
            rompible == 1 && p1_arma == 4 && (c1 || c2)) {
            if (collision<Cachodisp>() && p1_arma == 4) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
            }
            if (collision<Cachodisp2>() && p1_arma == 4) {
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
            }
        }
        if (const int c1 = collision<Cachodisp>(), c2 = collision<Dispcab>(), c3 = collision<Cachodisp2>(),
            c4 = collision<Dispcab2>();
            rompible == 0 && graph != 429 && p1_arma != 3 && ((c1 || c2) || (c3 || c4))) {
            if (const int c5 = collision<Dispcab>(), c6 = collision<Dispcab2>(); c5 && c6) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
            }
            if (const int c5 = collision<Cachodisp>(), c6 = collision<Dispcab>(); (c5 && p1_arma == 4) || c6) {
                signal(p1_disparos[1], s_kill);
                p1_disparos[1] = 0;
            }
            if (const int c5 = collision<Cachodisp2>(), c6 = collision<Dispcab2>(); (c5 && p1_arma == 4) || c6) {
                signal(p1_disparos[2], s_kill);
                p1_disparos[2] = 0;
            }
        }
        if (const int c1 = collision<Cachodisp3>(), c2 = collision<Cachodisp4>();
            rompible == 1 && p2_arma == 4 && (c1 || c2)) {
            if (collision<Cachodisp3>() && p2_arma == 4) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
            }
            if (collision<Cachodisp4>() && p2_arma == 4) {
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
            }
        }
        if (const int c1 = collision<Cachodisp3>(), c2 = collision<Dispcab3>(), c3 = collision<Cachodisp4>(),
            c4 = collision<Dispcab4>();
            rompible == 0 && graph != 429 && p2_arma != 3 && ((c1 || c2) || (c3 || c4))) {
            if (const int c5 = collision<Dispcab3>(), c6 = collision<Dispcab4>(); c5 && c6) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
            }
            if (const int c5 = collision<Cachodisp3>(), c6 = collision<Dispcab3>(); (c5 && p2_arma == 4) || c6) {
                signal(p2_disparos[1], s_kill);
                p2_disparos[1] = 0;
            }
            if (const int c5 = collision<Cachodisp4>(), c6 = collision<Dispcab4>(); (c5 && p2_arma == 4) || c6) {
                signal(p2_disparos[2], s_kill);
                p2_disparos[2] = 0;
            }
        }
        if (regalo == 10 && rompible == 1 && !exists<Bola>() && ready == 1) {
            if (ops.dificultad == 3) {
                spawn<Items>(x, y, regalo);
                break;
            } else {
                bolas--;
                break;
            }
        }
        co_await frame();
        //-------------------------DI00000000000XXXXXXXXXXX
        // Until(
        //     (
        //     (id_disp=collision(Type cachodisp) and p1_arma!=4)
        //     OR ... (los ocho, ver abajo)
        //     )
        // AND rompible==1)
        // Fénix evalúa los ocho términos siempre y en orden. (original) La asignación
        // tiene menos precedencia que AND: id_disp recibe "collision(...) AND
        // p?_arma!=4", que vale 0 ó 1, no el id del disparo; y al final queda el valor
        // del último término (dispcab4).
        int hasta = 0;
        hasta |= (id_disp = collision<Cachodisp>() & (p1_arma != 4));
        hasta |= (id_disp = collision<Cachodisp2>() & (p1_arma != 4));
        hasta |= (id_disp = collision<Cachodisp3>() & (p2_arma != 4));
        hasta |= (id_disp = collision<Cachodisp4>() & (p2_arma != 4));
        hasta |= (id_disp = collision<Dispcab>() & (p1_arma != 4));
        hasta |= (id_disp = collision<Dispcab2>() & (p1_arma != 4));
        hasta |= (id_disp = collision<Dispcab3>() & (p2_arma != 4));
        hasta |= (id_disp = collision<Dispcab4>() & (p2_arma != 4));
        if (odd(hasta & (rompible == 1))) break;
        //-------------------------DI00000000000XXXXXXXXXXX
    }

    if (const int c1 = collision<Cachodisp>(), c2 = collision<Dispcab>(), c3 = collision<Cachodisp2>(),
        c4 = collision<Dispcab2>();
        (c1 || c2) && (c3 || c4)) {
        signal(p1_disparos[1], s_kill);
        p1_disparos[1] = 0;
        signal(p1_disparos[2], s_kill);
        p1_disparos[2] = 0;
        if (x != 0 && y > 50) spawn<Items>(x, y, regalo);
    }
    if (const int c1 = collision<Cachodisp>(), c2 = collision<Dispcab>(), c3 = collision<Cachodisp2>(),
        c4 = collision<Dispcab2>();
        c1 || c2 || c3 || c4) {
        // (original) id_disp vale 0 ó 1 (ver el Until), no el id de un disparo.
        if (p1_arma == 4 && rompible == 1) signal(id_disp, s_kill);
        if (p1_arma == 4) {
            spawn<Bloques>(x, y, regalo, tipo);
        } else {
            if (x != 0 && y > 50 && p1_arma != 4) spawn<Items>(x, y, regalo);
        }
        if (const int c5 = collision<Cachodisp>(), c6 = collision<Dispcab>(); c5 || c6) {
            signal(p1_disparos[1], s_kill);
            p1_disparos[1] = 0;
        }
        if (const int c5 = collision<Cachodisp2>(), c6 = collision<Dispcab2>(); c5 || c6) {
            signal(p1_disparos[2], s_kill);
            p1_disparos[2] = 0;
        }
    }
    if (const int c1 = collision<Cachodisp3>(), c2 = collision<Dispcab3>(), c3 = collision<Cachodisp4>(),
        c4 = collision<Dispcab4>();
        (c1 || c2) && (c3 || c4)) {
        signal(p2_disparos[1], s_kill);
        p2_disparos[1] = 0;
        signal(p2_disparos[2], s_kill);
        p2_disparos[2] = 0;
        if (p2_arma == 4) {
            spawn<Bloques>(x, y, regalo, tipo);
        } else {
            if (x != 0 && y > 50) spawn<Items>(x, y, regalo);
        }
    }
    if (const int c1 = collision<Cachodisp3>(), c2 = collision<Dispcab3>(), c3 = collision<Cachodisp4>(),
        c4 = collision<Dispcab4>();
        c1 || c2 || c3 || c4) {
        if (p2_arma == 4 && rompible == 1) signal(id_disp, s_kill);
        if (p2_arma == 4) {
            spawn<Bloques>(x, y, regalo, tipo);
        } else {
            if (x != 0 && y > 50 && p2_arma != 4) spawn<Items>(x, y, regalo);
        }
        if (const int c5 = collision<Cachodisp3>(), c6 = collision<Dispcab3>(); c5 || c6) {
            signal(p2_disparos[1], s_kill);
            p2_disparos[1] = 0;
        }
        if (const int c5 = collision<Cachodisp4>(), c6 = collision<Dispcab4>(); c5 || c6) {
            signal(p2_disparos[2], s_kill);
            p2_disparos[2] = 0;
        }
    }
    for (alpha = 255; alpha >= 0; alpha -= 10) co_await frame();
}
