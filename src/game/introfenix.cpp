// introfenix.pr-: la intro del fénix ("Fenix Proyecto 1.0").
#include "game/game.hpp"

fx::Task Intro_fenix::run() {
    set_fps(60, 9);
    alpha = 0;
    z = 2;
    x = 400;
    y = 300;
    co_await frame(6000);
    spawn<Parpadeo>();
    co_await frame(6000);
    spawn<Parpadeo>();
    co_await frame(6000);
    spawn<Parpadeo>();
    co_await frame();
    id_intro_fenix_pajaro = spawn<Intro_fenix_pajaro>();
    spawn<Anim_global>();
    // (original) alpha vale 0, así que este bucle nunca se ejecuta.
    while (alpha > 5) {
        alpha -= 10;
        co_await frame();
    }
}

fx::Task Intro_fenix_pajaro::run() {
    int txt_fenix[2] = {};
    int grafs[3] = {};
    alpha = 255;
    z = -1;
    grafs[0] = load_png("./cosas/pajaro1.png");
    grafs[1] = load_png("./cosas/pajaro2.png");
    grafs[2] = load_png("./cosas/pajaro3.png");
    graph = grafs[0];
    x = 400;
    y = 440;
    while (y > 250) {
        y -= 4;
        co_await frame();
        spawn<Intro_fenix_sombra>(x, y, graph, flags, size);
    }
    timer[2] = 0;
    spawn<Parpadeo>();
    co_await frame();
    txt_fenix[0] = write(0, 600, 300, 4, "Fenix");
    graph = grafs[1];
    while (timer[2] < 100) {
        co_await frame();
    }
    spawn<Parpadeo>();
    timer[2] = 0;
    co_await frame();
    txt_fenix[0] = write(0, 600, 308, 4, "Proyecto 1.0");
    spawn<Intro_fenix_estela>();
    spawn<Intro_fenix_estelar>();
    animglobal = 0;
    while (timer[2] < 500) {
        x = rand(396, 404);
        y = rand(298, 302);
        y = y - 30 + animglobal;
        if (animglobal < 30) {
            graph = grafs[1];
        } else {
            graph = grafs[2];
        }
        if (animglobal == 60) {
            if (flags == 0) flags = 1;
            else flags = 0;
            spawn<Parpadeo>();
        }
        co_await frame();
        spawn<Intro_fenix_sombra>(x, y, graph, flags, size);
    }
    while (y > -260) {
        y -= 8;
        if (size < 300) size += 2;
        if (animglobal < 15) {
            graph = grafs[1];
        }
        if (animglobal > 14 && animglobal < 30) {
            graph = grafs[2];
        }
        if (animglobal > 29 && animglobal < 45) {
            graph = grafs[1];
        }
        if (animglobal > 44 && animglobal < 60) {
            graph = grafs[2];
        }
        co_await frame();
        spawn<Intro_fenix_sombra>(x, y, graph, flags, size);
    }
    while (alpha > 11) {
        y += 10;
        if (size < 500) size += 4;
        if (y > 450) alpha -= 10;
        if (animglobal < 15) {
            graph = grafs[1];
        }
        if (animglobal > 14 && animglobal < 30) {
            graph = grafs[2];
        }
        if (animglobal > 29 && animglobal < 45) {
            graph = grafs[1];
        }
        if (animglobal > 44 && animglobal < 60) {
            graph = grafs[2];
        }
        co_await frame();
    }
    // (original) sin Frame: size llega a 0 (o menos) de golpe, sin que se vea.
    while (size > 0) size -= 5;
    let_me_alone();
    delete_text(all_text);
    if (ops.op_lang == -1) {
        if (!exists(id_lang)) id_lang = spawn<Elige_lenguaje>();
    } else {
        id_titulo = spawn<Titulo>();
    }
}

fx::Task Intro_fenix_estela::run() {
    int anim_estela = 0;
    int grafs[2] = {};
    z = 0;
    alpha = 255;
    grafs[0] = load_png("./cosas/estela1.png");
    grafs[1] = load_png("./cosas/estela2.png");
    for (;;) {
        if (exists(id_intro_fenix_pajaro)) {
            x = P(id_intro_fenix_pajaro).x;
            y = P(id_intro_fenix_pajaro).y;
            alpha = P(id_intro_fenix_pajaro).alpha;
            flags = P(id_intro_fenix_pajaro).flags;
            size = P(id_intro_fenix_pajaro).size;
        } else {
            co_return;
        }
        if (anim_estela < 10) {
            graph = grafs[0];
        } else {
            graph = grafs[1];
        }
        anim_estela++;
        if (anim_estela == 20) {
            anim_estela = 0;
        }
        co_await frame();
        if (alpha == 255) spawn<Intro_fenix_sombra>(x, y, graph, flags, size);
    }
}

fx::Task Intro_fenix_sombra::run() {
    flags += 4;
    co_await frame();
}

fx::Task Intro_fenix_estelar::run() {
    int num_puntos = 0;
    for (;;) {
        if (exists(id_intro_fenix_pajaro)) {
            x = P(id_intro_fenix_pajaro).x;
            y = P(id_intro_fenix_pajaro).y;
            flags = P(id_intro_fenix_pajaro).flags;
        } else {
            co_return;
        }
        num_puntos = 0;
        while (num_puntos < 2) {
            spawn<Intro_fenix_estrellas>(x, y, flags);
            num_puntos++;
        }
        co_await frame();
    }
}

fx::Task Intro_fenix_estrellas::run() {
    int aceleracion = 0;
    int angulo = 0;
    angulo = rand(0, 340000);
    graph = new_map(8, 8, 16);
    drawing_color(rand(0, 65536));
    drawing_map(0, graph);
    draw_fcircle(4, 4, 4);
    // (original) la condición siempre es cierta (x>-200 OR x<1000): las estrellas no
    // terminan solas; las mata el let_me_alone() de intro_fenix_pajaro.
    while (x > -200 || x < 1000 || y > -100 || y > 700) {
        aceleracion++;
        if (exists(id_intro_fenix_pajaro)) {
            size = P(id_intro_fenix_pajaro).size;
        }
        if (flags == 1) angle = angulo;
        else angle = -angulo;
        advance(2 + (aceleracion / 5));
        co_await frame();
    }
}
