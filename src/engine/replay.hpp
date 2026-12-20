#pragma once
// Replays: a game (partida) kept to watch again. A replay holds the run's
// journal (engine/journal.hpp) from the very start up to the end of that game,
// and the frame where the game started. Watching it runs everything again from
// the start: what came before the game at full speed, unseen and silent, and
// then the game at its own pace.
//
// The game marks where each of its games starts and ends. At the end this
// machine's player is asked whether to keep it; the question is the engine's
// (the game never sees it, nor the keys that answer it, and online each player
// answers their own). Kept replays go to rec/, the folder the original created
// and never used.
//
// Watching one starts the run over in place, and afterwards the run starts
// over again, this machine's own and new, with an argument added to its
// command line that the game uses to go back to the screen it was on.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/input.hpp"
#include "engine/journal.hpp"

namespace fx::replay {

// What a replay was: the list of replays shows it.
struct Info {
    int64_t date = 0;  // time() at the end
    int mode = 0, level = 0, players = 1;
    std::string names[2];
    int points[2] = {};
    int seconds = 0;   // how long the game lasted
    std::string file;  // its name in rec/
};

// --- What the game calls ------------------------------------------------------------
// While the run is a replay, or catching up with an online host, these do
// nothing: the calls come from someone else's past.

// A game starts (`info`: what is played and by whom, and in `points` what it
// starts with: a saved game's). Until it ends, further calls do nothing, so it
// can be called on every level.
void game_started(const Info& info);
// The game that started is over: asks whether to keep it. With a
// `ranked_player` (0 or 1, -1 none) it also goes to the online ranking of
// `server` (engine/ranking.hpp), for that player's points. A game that
// added no points (a saved game opened and left) is neither.
void game_ended(int points0, int points1, int level, const std::string& server = {}, int ranked_player = -1);

// The replays in rec/, newest first. Read at the start of the next frame;
// what the game sees of them goes into the journal.
void refresh_list();
const std::vector<Info>& list();
void remove(const std::string& file);

// Watches the replay `file` of rec/ from the next frame on. When it ends the
// run starts over with `back_arg` added to the command line.
void watch(const std::string& file, const std::string& back_arg);
// The same, for a replay's bytes (a ranking's).
void watch_data(std::vector<uint8_t> bytes, const std::string& back_arg);

// The words the engine shows, in the game's current language.
enum class Text {
    Keep,        // the question at the end of a game
    KeepKeys,    // how to answer it
    Kept,        // %s = file name
    NotKept,     // the file could not be written
    Loading,     // %s = percent
    Watching,    // the keys while watching
    Mismatch,    // the replay stopped matching this version of the game
    Unreadable,
    Live,         // the keys while watching a game under way
    LiveLoading,  // %s = percent
    LiveEnded,    // the game being watched is over
};
void set_words(std::string (*text)(Text id));

// --- Engine side --------------------------------------------------------------------

// This machine's input for the frame, before anything else sees it: while the
// question is up, the keys that answer it are kept from the game (until they
// are released).
void filter_input(InputFrame& local);

// A run starts (the program's, a host's journal, a replay): no game under way
// and no list, as on every machine that runs it.
void new_run();

// A replay to watch.
struct Watch {
    journal::Snapshot journal;
    int start = 0;  // the frame its game started
    Info info;
    std::string back_arg;
    bool live = false;  // a game under way (net::spectate()): more of it keeps coming
};
// At the start of every frame: publishes the list when asked for, and returns
// the replay to watch when there is one.
std::optional<Watch> poll();
void apply_event(const journal::Event& e);

// While a replay is shown (from begin_watch() to end_watch()) the run is not
// this machine's own.
void begin_watch(const Watch& w);
void end_watch();
bool watching();
// Before its game starts: how far the replay got.
void loading(int done, int total);
// The replay stopped matching this build of the game (it ends there).
void mismatch();
// The game being watched live is over.
void live_ended();

}  // namespace fx::replay
