#pragma once
// Every GLOBAL and LOCAL declared by PiX Pang (pixpang.prg and its includes).
// Fénix sizes: `int a[N]` has N+1 elements; byte = uint8_t (wraps at 256),
// word = uint16_t, untyped = int.
#include <cstdint>
#include <string>

#include "engine/fenix.hpp"

// --- CONST ---
inline constexpr int classic = 0;     // 0 = PiX Pang, 1 = Super Pang
inline constexpr int pixpangcd = 0;   // 1 = CD edition (saves under c:\PiXPang)

// --- Structs ---

struct Ops {
    int32_t op_lang = -1;  // index into the sorted list of lng/*.lng
    uint8_t op_music = 1;
    uint8_t op_sombras = 1;
    uint8_t op_sonido = 1;
    uint8_t p1_control = 0;  // 0 keyboard, 1 mouse, 2 joystick
    uint8_t p2_control = 1;
    uint8_t p1_personaje = 1;
    uint8_t p2_personaje = 0;
    uint8_t ventana = 0;
    uint8_t cd_audio = 1;
    uint8_t dificultad = 1;
    uint8_t records = 0;
    struct Palanca {
        int32_t arriba = 0, abajo = 0, izquierda = 0, derecha = 0;
        template <class A>
        void io(A& a) {
            a(arriba), a(abajo), a(izquierda), a(derecha);
        }
    } palanca;

    template <class A>
    void io(A& a) {
        a(op_lang), a(op_music), a(op_sombras), a(op_sonido), a(p1_control), a(p2_control), a(p1_personaje),
            a(p2_personaje), a(ventana), a(cd_audio), a(dificultad), a(records), a(palanca);
    }
};

struct Datos {
    std::string rec_puntos[21];
    std::string rec_nombres[21];
};

// A level (.pang file): 201 blocks/balls + the time limit.
struct Pantalla {
    int32_t bx[201] = {};
    int32_t by[201] = {};
    int32_t btipo[201] = {};
    int32_t br[201] = {};
    int32_t btime = 0;

    template <class A>
    void io(A& a) {
        a(bx), a(by), a(btipo), a(br), a(btime);
    }
};

// Input state each controller process fills for its player:
// [0] left, [1] right, [2] up, [3] down, [4] fire, [5] jump.
struct Botones {
    int p1[6] = {};
    int p2[6] = {};
};

// Saved adventure game (partida.dat). Declared as a PRIVATE struct in
// opciones() and int3titulo(); same layout in both.
struct PartidaGuardada {
    int32_t pgpuntos[2] = {};
    uint8_t pgplayers = 0;
    uint8_t pgmundo = 0;
    uint8_t pgvidas[2] = {};

    template <class A>
    void io(A& a) {
        a(pgpuntos), a(pgplayers), a(pgmundo), a(pgvidas);
    }
};

// --- GLOBAL (pixpang.prg) ---
inline int op_guardar = 1;
inline int i = 0;
inline std::string fichero_lng[31];
inline Ops ops;
inline Datos datos;
inline Pantalla pantalla;
inline Botones botones;
inline std::string nombrep1;
inline std::string nombrep2;
inline uint8_t primerapartida = 0;
inline int id_p1 = 0;
inline int p1_vidas = 10;
inline uint8_t p1_arma = 0;
inline int p1_bolas = 0;
inline int p1_bonus = 0;
inline int p1_puntos = 0;
inline uint8_t p1_proteccion = 0;
inline uint8_t p1_estrella = 0;
inline int p1_disparos[3] = {};
inline uint8_t p1_muere = 0;
inline uint8_t p1_invocacion = 0;
inline int id_p2 = 0;
inline int p2_vidas = 10;
inline uint8_t p2_arma = 0;
inline int p2_bolas = 0;
inline int p2_bonus = 0;
inline int p2_puntos = 0;
inline uint8_t p2_proteccion = 0;
inline int p2_disparos[3] = {};
inline uint8_t p2_estrella = 0;
inline uint8_t p2_muere = 0;
inline uint8_t p2_invocacion = 0;
inline uint8_t players = 0;
inline uint8_t ganando = 0;
inline uint8_t animglobal = 0;
inline uint8_t ready = 0;
inline uint8_t prisa = 0;
inline uint8_t efepeese = 60;
inline int escenario = 0;
inline int fnt1 = 0;
inline int fnt2 = 0;
inline int fnt3 = 0;
inline int fnt4 = 0;
inline uint8_t reloj = 0;
inline uint8_t relojarena = 0;
inline uint8_t dinamita = 0;
inline int time_puesto = 120;
inline uint8_t bolas = 0;
inline uint8_t matabolas = 0;
inline int velocidad = 200;
inline int graph_fondo = 0;
inline uint8_t num_disp = 0;
inline uint8_t bola_estrella = 0;
inline std::string prompt = "_";
inline std::string entry;
inline int inputText = 0;
inline uint8_t iniciando = 0;
inline int cont = 0;
inline int zbolas = 0;
inline uint8_t parpadea = 0;
inline uint8_t modo_juego = 0;  // 0 custom level, 1 panic, 2 tour (adventure), 3 safari
inline uint8_t torneo = 0;
inline int segundos = 0;
inline uint16_t mundo = 0;
inline int id_titulo = 0;
inline int id_lang = 0;
inline int cocos = 0;
inline int borrar = 0;
inline int id_bolas[401] = {};
inline uint16_t mundo_alcanzado = 0;
inline int file_muneco1 = 0;
inline int file_muneco2 = 0;
inline uint8_t partida_rapida = 0;
inline uint8_t vidap1fuera = 0;
inline uint8_t vidap2fuera = 0;
inline uint8_t vidajefefuera = 0;
inline int secs = 0;
inline int screenshot = 0;
// sonidos
inline int s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, s8 = 0, s9 = 0, s10 = 0, s11 = 0, s12 = 0,
           s13 = 0, s14 = 0, s15 = 0, s16 = 0;
// cosas raras
inline int contaor = 0;
inline uint8_t menu_chetos = 0;
inline uint8_t cheto_diox = 0;
inline uint8_t cheto_epilepsia = 0;
inline uint8_t cheto_borracho = 0;
inline uint8_t cheto_ayudante = 0;
inline uint8_t cheto_salto = 0;
inline uint8_t cheto_viejuno = 0;
inline uint8_t cheto_choca = 0;
inline uint8_t jefe = 0;
inline uint8_t pixel_mola = 0;
inline int raton = 0;
inline int transicion = 0;
inline int fpg_creditos = 0;
inline int fpg_lang = 0;
inline int fpg_jefe = 0;
inline int fondo_safari = 0;
inline int img_pixpang = 0;
inline int txt_safari_combo = 0;
inline int txt_fondos[2] = {};
inline int filerecs = 0;
inline uint8_t cd_fallido = 0;
inline uint8_t ahora_toca = 0;
inline int color_texto[9] = {};
inline uint8_t que_toca = 0;
inline uint8_t tour_levels = 0;
// MODULOS
inline uint8_t mod_england = 0;
inline int mod_england_png = 0;
inline uint8_t mod_andorra = 0;
inline int mod_andorra_png = 0;
inline uint8_t mod_custom = 0;
inline uint8_t cus_levels = 0;
inline int mod_custom_png = 0;
// multilenguaje
inline std::string textos[120];

// --- GLOBAL (includes) ---
// introfenix.pr-
inline int id_intro_fenix_pajaro = 0;
inline int finished = 0;
// cadenas.pr-
inline int fp = 0;
// lang.pr-
inline int lng_elegido = 0;
// demo.pr-
inline int demo_obj1 = 0;
inline int demo_obj2 = 0;
// creditos.pr-
inline int y_cred = 0;
inline int pintarcreditos = 0;
// intres.pr-
inline int elegido = 0;
inline int eligiendo = 0;
inline int tonto_el_que_lo_lea = 0;
inline int retraso = 200;
inline std::string texto_menu;
inline std::string texto_menu_anterior;
// monstruos/fmars.pr-
inline int fmars_ybajar = 0;
inline int fmars_dire = 0;
inline int fmars_timerbajar = 0;
inline int fmars_xmoverse = 0;
inline int fmars_bichos = 0;
inline int fmars_song = 0;

// Every global above back to its start-up value (globals.cpp).
void reset_globals();

// --- LOCAL: every process has these ---
struct Proc : fx::Process {
    int bugazo = 0;
    uint16_t ancho = 0;
    uint16_t alto = 0;
};
