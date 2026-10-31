// cadenas.pr-: carga los textos del idioma elegido (lng/*.lng).
#include "game/game.hpp"

fx::Task Lee_cadenas::run() {
    int num = 0;
    std::string devnull;
    int notx = 0;
    while (glob("lng/*.lng") != "" && notx < 30) {
        fichero_lng[notx] = substr(fileinfo.name, 0, len(fileinfo.name) - 4);
        notx++;
    }
    // (online) in someone else's game each player reads the texts in their own language.
    if (const std::string& own = fx::net::own_language(); !own.empty() && file_exists("lng/" + own + ".lng"))
        fp = fopen("lng/" + own + ".lng", O_READ);
    else
        fp = fopen("lng/" + fichero_lng[ops.op_lang] + ".lng", O_READ);
    for (num = 0; num <= 118; num++) {
        if (num == 54) devnull = fgets(fp);
        textos[num] = fgets(fp);
        textos[num] = substr(textos[num], 0, len(textos[num]) - 1);
    }
    fclose(fp);
    co_await frame();
}
