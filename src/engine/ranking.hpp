#pragma once
// The online ranking, kept by the game server (tools/server.cpp): the best
// score of each player in each mode, each with the replay of its game, and
// the players' profiles.
//
// A game that ends goes there on its own: the server is asked first whether
// the score makes it, and only then gets the replay. The list, the profiles
// and the replays are asked for in the background; what the game sees of the
// answers goes into the journal (engine/journal.hpp), like the list of open
// games.
//
// The player is who net::set_identity() says: their key keeps their nickname
// theirs on the server.
#include <cstdint>
#include <string>
#include <vector>

#include "engine/journal.hpp"

namespace fx::ranking {

struct Entry {
    std::string id, nick;
    int points = 0, level = 0, seconds = 0, players = 1;
    int64_t date = 0;
    std::string country;  // two letters, or ""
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

// A player's profile: their best score of each mode they played (`place` in
// the ranking, 0 if it is not there; `id` its replay), and how much they play.
struct Best {
    int mode = 0, points = 0, level = 0, place = 0;
    int64_t date = 0;
    std::string id;
};
struct Profile {
    std::string asked;         // the nickname it was asked for
    std::string nick, country;
    int64_t first = 0;         // when they started playing online (0: unknown)
    int games = 0, online = 0; // games finished; online sessions
    int64_t seconds = 0;
    std::vector<Best> best;
    uint32_t achievements = 0;  // bits, in the server's order (tools/server.cpp kLogro...)
};
enum class ProfileStatus { Idle, Loading, Ready, Unknown, Failed };
// Asks `server` for `nick`'s profile; profile() has it from a later frame
// (while its `asked` is not `nick`, it is still on its way).
void ask_profile(const std::string& server, const std::string& nick);
ProfileStatus profile_status();
const Profile& profile();

// Takes `nick` for this player on `server` (and says their country). The
// answer shows from a later frame: claimed_nick() is `nick` then.
enum class Claim { None, Ok, Taken, Failed };
void claim(const std::string& server, const std::string& nick);
Claim claimed();
const std::string& claimed_nick();

// The words it shows (in the game's current language).
enum class Text {
    Entered,      // %s = place
    Downloading,
    DownloadFailed,
};
void set_words(std::string (*text)(Text id));

// --- Engine side --------------------------------------------------------------------

// Sends a replay of this machine's (engine/replay.cpp) to the ranking of
// `server`, for `player`'s `points` in `mode` (and their `nick`, the `level`
// reached and the `seconds` it lasted, for their profile). In the background;
// a notice says so if it made it.
void submit(const std::string& server, std::vector<uint8_t> replay, int player, int mode, int points,
            const std::string& nick, int level, int seconds);

// Once per frame, at its start: moves the transfers along and publishes the answers.
void poll();
void apply_event(const journal::Event& e);
void new_run();  // no list, as on every machine that runs it

}  // namespace fx::ranking
