#pragma once
// Online play for two: an addition of the port, not part of the original game.
// In the players menu, player 2's control gains a fifth choice after the
// helper, "online"; JUGAR then opens Int3online, which restarts the game
// connected to the other machine (engine/net.hpp). During a session the host
// is player 1 and drives the menus, and player 2 plays on the other machine.
#include <cstdint>
#include <string>

#include "engine/fenix.hpp"
#include "engine/net.hpp"
#include "game/globals.hpp"

// Player 2 plays on the other machine: chosen in the players menu (ops keeps
// p2_control at 3 meanwhile), always on during a session. Not saved in
// opciones.dat, which the original game reads too.
inline uint8_t p2_online = 0;

// The "online" control picture (file 0), put together from the menu's own:
// the helper's computer and the pointer's arrow.
int online_graph();

// key() on player 2's machine during a session; false otherwise.
bool key_p2(int code);

// The connection screen's look and words, before the game starts.
void setup_online();

// The connection menu JUGAR opens when player 2 is online.
struct Int3online : Proc {
    fx::Task run() override;
};
