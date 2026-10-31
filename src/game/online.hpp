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
#include <cstdint>
#include <string>

#include "engine/fenix.hpp"
#include "engine/net.hpp"
#include "game/globals.hpp"

// Player 2 plays on the other machine: chosen in the players menu (ops keeps
// p2_control at 3 meanwhile). Not saved in opciones.dat, which the original
// game reads too.
inline uint8_t p2_online = 0;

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

// Joining someone's game: the list of open games.
struct Int3unirse : Proc {
    fx::Task run() override;
};
