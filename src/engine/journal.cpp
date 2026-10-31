#include "engine/journal.hpp"

namespace fx::journal {

namespace {

struct Journal {
    Boot boot;
    std::vector<Run> runs;
    std::vector<uint64_t> hashes;
    int frames = 0;
} g;

}  // namespace

void begin(Boot boot) {
    g = Journal{};
    g.boot = std::move(boot);
}

const Boot& boot() { return g.boot; }

void add(const Step& step) {
    if (!g.runs.empty() && g.runs.back().step == step) ++g.runs.back().count;
    else g.runs.push_back({step, 1});
    ++g.frames;
}

void add_hash(int frame, uint64_t hash) {
    if (frame % kHashEvery == 0 && frame / kHashEvery == static_cast<int>(g.hashes.size())) g.hashes.push_back(hash);
}

int frames() { return g.frames; }
const std::vector<Run>& runs() { return g.runs; }
const std::vector<uint64_t>& hashes() { return g.hashes; }

}  // namespace fx::journal
