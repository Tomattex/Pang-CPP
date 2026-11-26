#include "engine/journal.hpp"

namespace fx::journal {

namespace {

struct Journal {
    Boot boot;
    std::vector<Run> runs;
    std::vector<uint64_t> hashes;
    std::vector<Event> events;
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

void add_event(uint8_t kind, std::vector<uint8_t> data) { g.events.push_back({g.frames, kind, std::move(data)}); }

int frames() { return g.frames; }
const std::vector<Run>& runs() { return g.runs; }
const std::vector<uint64_t>& hashes() { return g.hashes; }
const std::vector<Event>& events() { return g.events; }

int Snapshot::frames() const {
    int n = 0;
    for (const Run& r : runs) n += static_cast<int>(r.count);
    return n;
}

Snapshot snapshot() { return {g.boot, g.runs, g.hashes, g.events}; }

void write(Writer& w, const Snapshot& s) {
    w.num(s.boot.seed).num(s.boot.epoch).num(s.boot.utc_offset);
    w.num(static_cast<uint32_t>(s.boot.argv.size()));
    for (const std::string& a : s.boot.argv) w.str(a);
    w.num(static_cast<uint32_t>(s.boot.saved.size()));
    for (const SavedFile& f : s.boot.saved) w.str(f.path).bytes(f.data);
    w.num(static_cast<uint32_t>(s.runs.size()));
    for (const Run& run : s.runs) w.frame(run.step.first).frame(run.step.second).num(run.step.elapsed).num(run.count);
    w.num(static_cast<uint32_t>(s.hashes.size()));
    for (uint64_t h : s.hashes) w.num(h);
    w.num(static_cast<uint32_t>(s.events.size()));
    for (const Event& e : s.events) w.num(static_cast<uint32_t>(e.frame)).num(e.kind).bytes(e.data);
}

bool read(Reader& r, Snapshot& s) {
    s = Snapshot{};
    s.boot.seed = r.num<uint32_t>();
    s.boot.epoch = r.num<int64_t>();
    s.boot.utc_offset = r.num<int32_t>();
    for (uint32_t i = 0, n = r.num<uint32_t>(); i < n && r.ok; ++i) s.boot.argv.push_back(r.str());
    for (uint32_t i = 0, n = r.num<uint32_t>(); i < n && r.ok; ++i) {
        SavedFile f;
        f.path = r.str();
        f.data = r.bytes();
        s.boot.saved.push_back(std::move(f));
    }
    for (uint32_t i = 0, n = r.num<uint32_t>(); i < n && r.ok; ++i) {
        Run run;
        run.step.first = r.frame();
        run.step.second = r.frame();
        run.step.elapsed = r.num<uint16_t>();
        run.count = r.num<uint32_t>();
        s.runs.push_back(run);
    }
    for (uint32_t i = 0, n = r.num<uint32_t>(); i < n && r.ok; ++i) s.hashes.push_back(r.num<uint64_t>());
    for (uint32_t i = 0, n = r.num<uint32_t>(); i < n && r.ok; ++i) {
        Event e;
        e.frame = static_cast<int>(r.num<uint32_t>());
        e.kind = r.num<uint8_t>();
        e.data = r.bytes();
        s.events.push_back(std::move(e));
    }
    return r.ok;
}

}  // namespace fx::journal
