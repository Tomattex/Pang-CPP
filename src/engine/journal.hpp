#pragma once
// Everything a run of the game depends on, from its very first frame: where it
// started (seed, clock, saved data, command line) and, frame by frame, the
// input it got and how far the timers moved. Running the game again from the
// same start with the same steps gives exactly the same game, which is how a
// second player joins an online game already under way: their machine starts
// over and catches up with the host's journal.
//
// Kept in memory for the whole run. Most frames repeat the previous one's
// input, so steps are stored as runs and take very little.
#include <cstdint>
#include <string>
#include <vector>

#include "engine/bytes.hpp"
#include "engine/files.hpp"
#include "engine/input.hpp"

namespace fx::journal {

inline constexpr int kHashEvery = 30;  // frames between state fingerprints

struct Boot {
    uint32_t seed = 0;       // rand() state before the first frame
    int64_t epoch = 0;       // time() at the first frame
    int32_t utc_offset = 0;  // the local time zone, in seconds east of UTC
    std::vector<std::string> argv;
    std::vector<SavedFile> saved;  // saved data as it was then
};

struct Step {
    InputFrame first, second;  // the two players' input (second: online only)
    uint16_t elapsed = 0;      // ms the timers moved after the frame ran
    bool operator==(const Step&) const = default;
};

struct Run {
    Step step;
    uint32_t count = 0;
};

// Something besides input that came from outside and the game looked at (the
// list of online games, for one): it took effect at the start of `frame`, and a
// replay applies it there too.
struct Event {
    int frame = 0;
    uint8_t kind = 0;
    std::vector<uint8_t> data;
};
// Event kinds, by the module that adds them.
inline constexpr uint8_t kEventGames = 1, kEventSession = 2;  // engine/net.hpp
inline constexpr uint8_t kEventReplays = 3;                   // engine/replay.hpp
inline constexpr uint8_t kEventRanking = 4;                   // engine/ranking.hpp
inline constexpr uint8_t kEventProfile = 5, kEventClaim = 6;  // engine/ranking.hpp

// Starts a new journal (frame 0 comes next).
void begin(Boot boot);
const Boot& boot();

void add(const Step& step);
// Fingerprint of the state after `frame` ran (only frames multiple of kHashEvery).
void add_hash(int frame, uint64_t hash);
// An event for the frame about to run.
void add_event(uint8_t kind, std::vector<uint8_t> data);

int frames();  // steps recorded so far
const std::vector<Run>& runs();
const std::vector<uint64_t>& hashes();  // hashes()[i]: frame i * kHashEvery
const std::vector<Event>& events();

// A whole journal, to send or keep: what a joining player catches up with, and
// what a replay file holds.
struct Snapshot {
    Boot boot;
    std::vector<Run> runs;
    std::vector<uint64_t> hashes;
    std::vector<Event> events;
    int frames() const;  // steps in runs
};
Snapshot snapshot();  // the journal as it is now
void write(Writer& w, const Snapshot& s);
bool read(Reader& r, Snapshot& s);  // false if the bytes are cut short

}  // namespace fx::journal
