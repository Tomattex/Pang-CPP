#pragma once
// The online ranking, kept by the game server (tools/server.cpp): the best
// scores of each mode, each with the replay of its game.
//
// A game that ends goes there on its own: the server is asked first whether
// the score makes it, and only then gets the replay. The list and the replays
// are asked for in the background; what the game sees of the list goes into
// the journal (engine/journal.hpp), like the list of open games.
#include <cstdint>
#include <string>
#include <vector>

#include "engine/journal.hpp"

namespace fx::ranking {

struct Entry {
    std::string id, nick;
    int points = 0, level = 0, seconds = 0, players = 1;
    int64_t date = 0;
};
enum class Status { Idle, Loading, Ready, Failed };

// --- What the game calls (nothing happens while the run is someone's past) -------------

// Asks `server` for the ranking of `mode`; the answer shows from a later frame.
void refresh(const std::string& server, int mode);
Status status();
int mode();  // the mode of entries()
const std::vector<Entry>& entries();

// Downloads the replay of entry `id` and watches it (engine/replay.hpp:
// afterwards the run starts over with `back_arg`).
void watch(const std::string& server, const std::string& id, const std::string& back_arg);

// The words it shows (in the game's current language).
enum class Text {
    Entered,      // %s = place
    Downloading,
    DownloadFailed,
};
void set_words(std::string (*text)(Text id));

// --- Engine side --------------------------------------------------------------------

// Sends a replay of this machine's (engine/replay.cpp) to the ranking of
// `server`, for `player`'s `points` in `mode`. In the background; a notice
// says so if it made it.
void submit(const std::string& server, std::vector<uint8_t> replay, int player, int mode, int points);

// Once per frame, at its start: moves the transfers along and publishes the list.
void poll();
void apply_event(const journal::Event& e);
void new_run();  // no list, as on every machine that runs it

}  // namespace fx::ranking
