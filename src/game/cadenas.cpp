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
    // (online) each player reads the texts in their own language.
    if (fx::net::active() && file_exists("lng/" + fx::net::language() + ".lng"))
        fp = fopen("lng/" + fx::net::language() + ".lng", O_READ);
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
