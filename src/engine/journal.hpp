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

// Starts a new journal (frame 0 comes next).
void begin(Boot boot);
const Boot& boot();

void add(const Step& step);
// Fingerprint of the state after `frame` ran (only frames multiple of kHashEvery).
void add_hash(int frame, uint64_t hash);

int frames();  // steps recorded so far
const std::vector<Run>& runs();
const std::vector<uint64_t>& hashes();  // hashes()[i]: frame i * kHashEvery

}  // namespace fx::journal
