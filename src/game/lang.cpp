// lang.pr-: pantalla de elección de idioma.
#include "game/game.hpp"

fx::Task Elige_lenguaje::run() {
    int num_langs = 0;
    z = 0;
    co_await frame();
    put_screen(0, load_png("./cosas/pixpang2.png"));
    while (glob("lng/*.lng") != "" && x < 30) {
        fichero_lng[x] = substr(fileinfo.name, 0, len(fileinfo.name) - 4);
        spawn<Bandera>(x);
        x++;
        num_langs++;
        co_await frame(400);
    }
    num_langs--;
    while (!key(_enter)) {
        if (key(_up) && lng_elegido > 0) {
            lng_elegido--;
            while (key(_up)) co_await frame();
        }
        if (key(_left) && lng_elegido > 5) {
            lng_elegido -= 6;
            while (key(_left)) co_await frame();
        }
        if (key(_down) && (lng_elegido < 11 && num_langs > lng_elegido)) {
            lng_elegido++;
            while (key(_down)) co_await frame();
        }
        if (key(_right) && (lng_elegido < 6 && num_langs > lng_elegido + 5)) {
            lng_elegido += 6;
            while (key(_right)) co_await frame();
        }
        co_await frame();
    }
    ops.op_lang = lng_elegido;
    if (odd(op_guardar)) {
        if (odd(pixpangcd)) {
            save("c:/PiXPang/opciones.dat", ops);
        } else {
            save("./opciones.dat", ops);
        }
    }
    spawn<Logos>();
}

fx::Task Bandera::run() {
    if (pais < 6) {
        x = 120;
        y = 100 + 80 * pais;
        write(fnt2, 190, 80 + 80 * pais, 0, fichero_lng[pais]);
    } else {
        x = 420;
        y = -380 + 80 * pais;
        write(fnt2, 490, -400 + 80 * pais, 0, fichero_lng[pais]);
    }
    graph = load_png("lng/" + fichero_lng[pais] + ".png");
    while (ops.op_lang == -1) {
        if (lng_elegido == pais) {
            alpha = 255;
            size = 90;
        } else {
            alpha = 128;
            size = 70;
        }
        co_await frame();
    }
    // (original) estos FROM no tienen Frame: el fundido no se ve, la bandera
    // desaparece de golpe (el proceso termina en el mismo frame).
    if (ops.op_lang == pais) {
        for (alpha = 255; alpha >= 0; alpha -= 10) size += 5;
    } else {
        for (alpha = 255; alpha >= 0; alpha -= 10) size -= 5;
    }
}
