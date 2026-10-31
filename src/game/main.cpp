// PiX Pang 2.0: entry point and the BEGIN block of pixpang.prg.
#include <SDL3/SDL_main.h>

#include <new>

#include "game/game.hpp"

namespace {

// Target of P(id) when the process is gone.
struct Scratch : Proc {
    fx::Task run() override { co_return; }
};

}  // namespace

Proc& P(int id) {
    if (fx::Process* p = scheduler().find_instance(id)) return static_cast<Proc&>(*p);
    alignas(Scratch) static unsigned char storage[sizeof(Scratch)];
    static Scratch* scratch = nullptr;
    if (scratch) scratch->~Scratch();
    scratch = new (storage) Scratch();
    return *scratch;
}

std::string arg(int n) { return n >= 0 && n < static_cast<int>(fx::argv.size()) ? fx::argv[n] : std::string(); }

fx::Task Main::run() {
    int intejer = 0;
    int pit = 0;
    bool window_arg = false;

    // (online) during a session player 2 is the other machine.
    if (fx::net::active()) p2_online = 1;
    select_joy(0);
    if (pixpangcd == 1) ops.cd_audio = 0;
    if (arg(1) == "/?" || arg(1) == "--help") {
        spawn<Info>();
        co_return;
    }
    while (intejer < 5) {
        if (arg(intejer) == "--window") full_screen = false, window_arg = true;
        if (arg(intejer) == "--nosound") ops.op_sonido = 0;
        if (arg(intejer) == "--nosave") op_guardar = 0;
        if (arg(intejer) == "--nomusic") ops.op_music = 0;
        if (arg(intejer) == "--noalpha") ops.op_sombras = 0;
        intejer++;
        co_await frame();
    }
    if (op_guardar) {
        if (pixpangcd) {
            if (file_exists("c:/PiXPang/opciones.dat")) {
                load("c:/PiXPang/opciones.dat", ops);
                if (file_exists("c:/PiXPang/chetos")) menu_chetos = 1;
            } else {
                primerapartida = 1;
                mkdir("c:/PiXPang");
                mkdir("c:/PiXPang/pantallas");
                mkdir("c:/PiXPang/custom");
                mkdir("c:/PiXPang/rec");
                mkdir("c:/PiXPang/custom/tour");
                mkdir("c:/PiXPang/custom/fondos");
                load("./pantallas/cero.pang", pantalla);
                save("c:/PiXPang/custom/tour/1.pang", pantalla);
                co_await frame();
                save("c:/PiXPang/opciones.dat", ops);
            }
        } else {
            if (file_exists("./opciones.dat")) {
                load("./opciones.dat", ops);
                if (file_exists("./chetos")) menu_chetos = 1;
            } else {
                primerapartida = 1;
            }
        }
    }
    sound_freq = 44100;
    sound_mode = 1;
    borrar = new_map(1, 1, 8);
    graph_mode = mode_16bits;
    alpha_steps = 64;
    set_title("PiX Pang!");
    // The original overwrote --window with the saved setting; here the
    // command line wins.
    if (ops.ventana == 0 && !window_arg) full_screen = true;
    else full_screen = false;
    set_mode(m800x600);
    if (is_playing_cd()) stop_cd();
    if (classic == 0) load_fpg("./fpg/pixpang.fpg");
    else load_fpg("./fpg/spang.fpg");
    fpg_creditos = load_fpg("./fpg/creditos.fpg");
    while (pit < 9) {
        color_texto[pit] = map_get_pixel(0, load_png("./cosas/textos.png"), pit, 0);
        pit++;
        co_await frame();
    }
    fondo_safari = load_image("./cosas/safari.jpg");
    if (classic == 0) img_pixpang = load_png("./cosas/pixpangfinal.png");
    else img_pixpang = load_image("./cosas/spang.jpg");

    set_icon(0, 401);

    if (rand(0, 1) == 0) {
        fnt4 = load_fnt("./fnt/creditos.fnt");
        fnt3 = load_fnt("./fnt/textos2.fnt");
        fnt2 = load_fnt("./fnt/conta.fnt");
        fnt1 = load_fnt("./fnt/textos.fnt");
    } else {
        fnt4 = load_fnt("./fnt/creditos.fnt");
        fnt2 = load_fnt("./fnt/conta.fnt");
        fnt3 = load_fnt("./fnt/textos2.fnt");
        fnt1 = load_fnt("./fnt/textos.fnt");
    }

    // dias especiales!! (the original compares the day with the month's
    // number, so these never trigger; kept as they were)
    const int dia = atoi(ftime("%d", time()));
    if (dia == 29 && dia == 12) cheto_borracho = 1;
    if (dia == 31 && dia == 12) cheto_viejuno = 1;
    if (dia == 6 && dia == 1) cheto_epilepsia = 1;
    if (dia == 12 && dia == 1) cheto_diox = 1;
    if (dia == 15 && dia == 1) cheto_choca = 1;

    spawn<Carga_sonidos>();
    set_fps(efepeese, 9);
    if (ops.op_lang == -1) id_lang = spawn<Elige_lenguaje>();
    else spawn<Logos>();
}

int main(int argc, char** argv) {
    fx::RunOptions options;
    options.title = "PiX Pang!";
    setup_online();
    return fx::run(argc, argv, options, [] {
        if (!locate_data_dir("fpg/pixpang.fpg")) {
            fx::exit("No se encontraron los datos del juego (fpg/pixpang.fpg)", 1);
            return;
        }
        scheduler().create<Main>();
    });
}
