// creditos.pr-: créditos finales.
#include "game/game.hpp"

// tributo al ending de chobits... aww! this is so cute! :D
fx::Task Creditos2::run() {
    clear_screen();
    y_cred = 0;
    mouse.graph = 0;
    x = 400;
    y = 300;
    dump_type = 1;
    restore_type = 1;
    let_me_alone();
    delete_text(all_text);
    set_fps(30, 5);
    spawn<Credchobits>();
    spawn<Credfondo>();
    // musica(2);
    stop_song();
    timer[6] = 0;
    play_song(load_song("./cd-ogg/creditos.it"), 0);
    // son una pasada las canciones originales, pero no tenemos los derechos xD
    /*	if(rand(0,1)==0)
            play_song(load_song("./cd-ogg/creditos2.ogg"),0);
        else
            play_song(load_song("./cd-ogg/creditos.ogg"),0);
        end*/
    spawn<Txt_creditos>(textos[14], 0, 0);
    y_cred++;
    spawn<Txt_creditos>("Pablo Antonio Navarro Reyes", 0, 5);
    co_await frame(20000);
    spawn<Txt_creditos>(textos[16], 0, 0);
    y_cred++;
    spawn<Txt_creditos>("Carles Vicent Gines", 0, 4);
    co_await frame(20000);
    spawn<Txt_creditos>("Graficos", 0, 0);
    y_cred++;
    spawn<Txt_creditos>("Daniel García Moreno", 0, 6);
    co_await frame(20000);
    spawn<Txt_creditos>("Musica", 0, 0);
    y_cred++;
    spawn<Txt_creditos>("Benny Beat", 0, 4);
    spawn<Txt_creditos>("Daniel Aguayo", 0, 6);
    co_await frame(20000);
    spawn<Txt_creditos>("Traducciones", 0, 0);
    y_cred++;
    spawn<Txt_creditos>("SirTobi", 0, 4);
    spawn<Txt_creditos>("Aljosa Gergolet", 0, 6);
    spawn<Txt_creditos>("Dario Cerredelo", 0, 4);
    spawn<Txt_creditos>("", 0, 6);
    spawn<Txt_creditos>("", 0, 4);
    spawn<Txt_creditos>("", 0, 6);
    co_await frame(20000);
    spawn<Txt_creditos>(textos[15], 0, 0);
    y_cred++;
    spawn<Txt_creditos>("www.openclipart.org", 0, 4);
    spawn<Txt_creditos>("Aquafish", 0, 4);
    spawn<Txt_creditos>("Jesus Basco", 0, 6);
    spawn<Txt_creditos>("Nicolas", 0, 4);
    co_await frame(20000);
    y_cred++;
    spawn<Txt_creditos>("Murdok", 0, 6);
    spawn<Txt_creditos>("Loosers juegos", 0, 6);
    spawn<Txt_creditos>("Sergio 'Moran'", 0, 6);
    spawn<Txt_creditos>("Calamix", 0, 6);
    co_await frame(20000);
    y_cred++;
    spawn<Txt_creditos>(textos[17], 0, 4);
    spawn<Txt_creditos>(textos[18], 0, 4);
    co_await frame(20000);
    spawn<Txt_creditos>(textos[20], 0, 0);
    y_cred++;
    spawn<Txt_creditos>("Noelia", 0, 5);
    spawn<Txt_creditos>("Carles", 0, 5);
    spawn<Txt_creditos>("Nicolas", 0, 5);
    spawn<Txt_creditos>("Jara", 0, 4);
    spawn<Txt_creditos>("Laura", 0, 4);
    co_await frame(20000);
    spawn<Txt_creditos>("Maria del Mar", 0, 5);
    spawn<Txt_creditos>("Virginia", 0, 5);
    spawn<Txt_creditos>("Alejandra", 0, 5);
    spawn<Txt_creditos>("Raquel", 0, 5);
    co_await frame(20000);
    spawn<Txt_creditos>("Luis", 0, 5);
    spawn<Txt_creditos>("Sepia", 0, 5);
    y_cred++;
    spawn<Txt_creditos>("Toda al2ci1h", 0, 4);
    spawn<Txt_creditos>("...", 0, 0);
    co_await frame(20000);
    spawn<Txt_creditos>("A la gente del foro de Fenix", 0, 5);
    spawn<Txt_creditos>("Fenix Proyecto Team", 0, 5);
    spawn<Txt_creditos>("Slainte & Cebrian", 0, 5);
    co_await frame(20000);
    y_cred++;
    spawn<Txt_creditos>("Gracias por jugar ;)", 0, -1);
    y_cred++;
    spawn<Txt_creditos>("PiX Pang 2.0", 0, -1);
    spawn<Txt_creditos>("www.pixjuegos.com", 0, -1);
    spawn<Txt_creditos>("contacto@pixjuegos.com", 0, -1);
    while (timer[6] < 9300) co_await frame();
    set_fps(60, 9);
    dump_type = 0;
    restore_type = 0;
    if (ganando == 0) {
        id_titulo = spawn<Titulo>();
    } else {
        spawn<Gameover>();
    }
}

fx::Task Txt_creditos::run() {
    graph = write_in_map(fnt4, txt1, 4);
    x = 400;
    y = 200 + (y_cred * 50);
    y_cred++;
    z = -3;
    for (alpha = 0; alpha <= 255; alpha += 6) co_await frame();
    co_await frame(6000);
    if (coulour == -1) {
        for (;;) co_await frame();
    }
    for (alpha = 255; alpha >= 0; alpha -= 6) co_await frame();
    y_cred = 0;
}

fx::Task Credchobits::run() {
    file = fpg_creditos;
    x = 1600;
    y = -400;
    resolution = 4;
    spawn<Credsombra>();
    for (;;) {
        for (graph = 1; graph <= 156; graph++) {
            y++;
            co_await frame();
        }
        graph = 157;
        co_await frame();
    }
}

fx::Task Credsombra::run() {
    file = fpg_creditos;
    size_y = 80;
    resolution = 4;
    alpha = 60;
    flags = 2;
    z = 1;
    for (;;) {
        x = P(father).x;
        y = P(father).y +
            ((graphic_info(file, graph, g_height)) + ((graphic_info(file, graph, g_height) * size_y) / 50)) + 100;
        graph = P(father).graph;
        co_await frame();
    }
}

fx::Task Credfondo::run() {
    file = fpg_creditos;
    graph = 999;
    resolution = 4;
    x = 1600;
    y = -1000;
    z = 2;
    do {
        y++;
        co_await frame();
    } while (!(y > 2300));
    for (;;) {
        co_await frame();
    }
}
