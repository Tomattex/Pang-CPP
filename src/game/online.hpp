#pragma once
// Online play for two: an addition of the port, not part of the original game
// (engine/net.hpp does the work).
//  - Hosting: in the players menu, player 2's control gains a fifth choice
//    after the helper, "online". JUGAR then waits for the other player
//    (Int3online), showing this machine's address, and the game starts as
//    soon as they join.
//  - Joining: the main menu's "Online" button (Int3_cuadroonline) lists the
//    games open on the game server (tools/server.cpp) and can join by address
//    too (Int3unirse). This machine then catches up with the host's game and
//    plays it as player 2. Players choose a nickname there (online.cfg).
//  - Replays (engine/replay.hpp): every game is marked from its first level
//    to the return to the title, where the player is asked whether to keep
//    it. The Online screen's Repeticiones section lists them; watching one
//    starts the run over and, afterwards, the new run comes straight back to
//    that screen (--online=<section>[,<mode>] on its command line).
//  - The online ranking (engine/ranking.hpp): a game that ends goes to the
//    game server's ranking of its mode if this machine's player has a
//    nickname and used no cheats. The Online screen's Ranking section shows
//    it, and each score's replay.
#include <cstdint>
#include <string>

#include "engine/fenix.hpp"
#include "engine/net.hpp"
#include "game/globals.hpp"

// Player 2 plays on the other machine: chosen in the players menu (ops keeps
// p2_control at 3 meanwhile). Not saved in opciones.dat, which the original
// game reads too.
inline uint8_t p2_online = 0;

// The Online screen's sections, and the one it opens on.
inline constexpr int kSeccionPartidas = 0, kSeccionRanking = 1, kSeccionRepeticiones = 2, kSecciones = 3;
inline int seccion_online = kSeccionPartidas;
inline int modo_ranking = 1;  // the Ranking section's mode (modo_juego: 1 locura, 2 aventura, 3 safari)
// The run started with --online=<section> (back from watching a replay): the
// title goes straight to the Online screen.
inline uint8_t volver_online = 0;
// A player's card is open on the Online screen (the sections' names hide).
inline uint8_t tarjeta_online = 0;
// The card shows the player's achievements (its second page).
inline uint8_t tarjeta_logros = 0;

// Reads --online=<section>[,<ranking mode>] from the command line (Main).
void lee_args_online();

// A game starts (Inicio, on every level, and Modo_safari) or is over (the
// return to the title): replays mark it.
void partida_empieza();
void partida_termina();

// The "online" control picture (file 0), put together from the menu's own:
// the helper's computer and the pointer's arrow.
int online_graph();

// key() on player 2's machine during a session; false otherwise.
bool key_p2(int code);

// A player's name for the HUD: their nickname during a session, `otherwise`
// (the game's "Jugador 1/2") the rest of the time. Only words on screen.
std::string online_name(int player, const std::string& otherwise);

// The online screens' look and words.
void setup_online();

// The lng file name of the language this machine shows (its own one when it
// joined someone's game), for the port's own words.
std::string shown_language();

// The end of JUGAR, where the game starts (intres.cpp). Int3online gets there
// once player 2 joined.
void empieza_partida(Proc& self);

// JUGAR with player 2 online: waits for them.
struct Int3online : Proc {
    fx::Task run() override;
};

// The main menu's "Online" button, next to the others.
struct Int3_cuadroonline : Proc {
    fx::Task run() override;
};

// The Online screen: open games, nickname and joining by address; saved
// replays.
struct Int3unirse : Proc {
    fx::Task run() override;
};

// One of the Online screen's section names, bright when it is the one shown.
// Lives as long as the screen `pantalla`.
// An achievement's name on the second page of a player's card: see-through
// until earned. It goes when the page does.
struct Int3logro : Proc {
    std::string nombre;
    bool ganado;
    int pantalla;
    Int3logro(int x_, int y_, std::string nombre_, bool ganado_, int pantalla_)
        : nombre(std::move(nombre_)), ganado(ganado_), pantalla(pantalla_) {
        x = x_;
        y = y_;
    }
    fx::Task run() override;
};

struct Int3pestana : Proc {
    int seccion, pantalla;
    std::string nombre;
    Int3pestana(int x_, int seccion_, std::string nombre_, int pantalla_)
        : seccion(seccion_), pantalla(pantalla_), nombre(std::move(nombre_)) {
        x = x_;
    }
    fx::Task run() override;
};
