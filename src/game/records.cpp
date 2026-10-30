// records.pr-: tabla de récords (sin terminar en el original; solo se llama si
// ops.records es impar, y nada en el juego lo activa).
#include "game/game.hpp"

fx::Task Records::run() {
    int cont_punts = 0;
    [[maybe_unused]] int cont_time = 0;
    std::string top;
    z = fopen("records.dat", O_READ);
    top = fgets(z);
    top = fgets(z);
    top = fgets(z);
    top = fgets(z);
    top = fgets(z);
    fclose(z);
    say(top);
    // (original) código de prueba: sale del juego aquí; lo que sigue no llega a verse.
    fx::exit();
    put_screen(0, img_pixpang);
    spawn<Texto_intro>(textos[35], 1);
    write(fnt1, 400, 40, 4, textos[36]);
    while (cont_punts < 19) {
        write(fnt2, 90, 130 + 20 * cont_punts, 0, itoa(cont_punts + 1));
        write(fnt2, 115, 130 + 20 * cont_punts, 0, "-");
        write(fnt2, 130, 130 + 20 * cont_punts, 0, datos.rec_puntos[cont_punts]);
        write(fnt2, 400, 130 + 20 * cont_punts, 0, datos.rec_nombres[cont_punts]);
        cont_punts++;
        co_await frame(1000);
    }
    timer[0] = 0;
    while (!key(_enter) && timer[0] < 500) {
        if (timer[0] > 5000) break;
        co_await frame();
    }
    delete_text(all_text);
    spawn<Titulo>();
}
