// panreyes.pr-: logos de inicio (PiX y "hecho con Fénix").
#include "game/game.hpp"

fx::Task Made_with_fenix::run() {
    let_me_alone();
    x = 400;
    y = 300;
    graph = load_image("./cosas/fenix.jpg");
    spawn<Parpadeo>();
    for (z = 0; z <= 300; z++) {
        if (key(_enter)) break;
        co_await frame();
    }
    for (alpha = 255; alpha >= 0; alpha -= 10) co_await frame();
    id_titulo = spawn<Titulo>();
}

fx::Task Panreyes1::run() {
    let_me_alone();
    spawn<Musica>(10);
    x = 400;
    y = 300;
    alpha = 0;
    put_screen(0, 0);
    graph = load_png("./cosas/pixlogo2.png");
    while (!key(_enter) && z < 300) {
        if (z < 60) alpha = z * 4;
        //		if(z>230) alpha=(300-z)*4; end
        z++;
        co_await frame();
    }
    // (original) argumentos al revés: unload_map es (file, graph), así que esto no
    // descarga el logo.
    unload_map(graph, 0);
    spawn<Made_with_fenix>();
}
