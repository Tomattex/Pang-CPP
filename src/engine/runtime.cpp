#include "engine/runtime.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <exception>
#include <optional>
#include <vector>

#include "engine/audio.hpp"
#include "engine/crash.hpp"
#include "engine/fileio.hpp"
#include "engine/font.hpp"
#include "engine/graphics.hpp"
#include "engine/input.hpp"
#include "engine/journal.hpp"
#include "engine/net.hpp"
#include "engine/process.hpp"
#include "engine/ranking.hpp"
#include "engine/render.hpp"
#include "engine/replay.hpp"
#include "engine/text.hpp"

namespace fx {

namespace {

constexpr double kPi = 3.14159265358979323846;

bool g_exit_requested = false;
int g_exit_code = 0;

// Frame pacing, in whole milliseconds like Fénix (set_fps(60) gives 16 ms).
int g_frame_ms = 40;
int g_max_jump = 2;
uint64_t g_next_frame_ticks = 0;
int g_current_jump = 0;

// msvcrt.dll's rand(): RAND_MAX = 32767.
uint32_t g_rand_state = 1;
int crt_rand() {
    g_rand_state = g_rand_state * 214013u + 2531011u;
    return static_cast<int>((g_rand_state >> 16) & 0x7fff);
}

// --- Fixed-point trigonometry used by advance() (Fénix's fmath.h) ---
using fixed = int32_t;
constexpr int kFixedPrec = 12;

fixed ftofix(double x) {
    if (x > (1 << (31 - kFixedPrec))) return 0x7fffffff;
    if (x < -(1 << (31 - kFixedPrec))) return -0x7fffffff;
    return static_cast<fixed>(x * (1 << kFixedPrec) + (x < 0 ? -0.5 : 0.5));
}
float fixtof(fixed x) { return static_cast<float>(x) / (1 << kFixedPrec); }
fixed itofix(int x) { return x << kFixedPrec; }
int fixtoi(fixed x) { return x >> kFixedPrec; }
fixed fmul(fixed x, fixed y) { return ftofix(fixtof(x) * fixtof(y)); }

const std::vector<fixed>& cos_table() {
    static const std::vector<fixed> table = [] {
        std::vector<fixed> t(90001);
        for (int i = 0; i <= 90000; ++i) t[i] = ftofix(std::cos(i * kPi / 180000.0));
        return t;
    }();
    return table;
}

fixed fcos(int x) {
    const auto& t = cos_table();
    if (x < 0) x = -x;
    if (x > 360000) x %= 360000;
    if (x > 270000) return t[360000 - x];
    if (x > 180000) return -t[x - 180000];
    if (x > 90000) return -t[180000 - x];
    if (t[90000 - x] == 4096 || t[90000 - x] == -4096) return 0;
    return t[x];
}

fixed fsin(int x) {
    const auto& t = cos_table();
    if (x < 0) return -fsin(-x);
    if (x > 360000) x %= 360000;
    if (x > 270000) return -t[x - 270000];
    if (x > 180000) return -t[270000 - x];
    if (x > 90000) return t[x - 90000];
    if (t[x] == 4096 || t[x] == -4096) return 0;
    return t[90000 - x];
}

// Automated runs (--shot) must never stop on a dialog.
bool g_automated = false;

// The run's own state that is not the game's: frames run, game time (what the
// timers followed, in ms) and the clock it started with. time() counts from
// that clock with the game time, so a replay of the run sees the same dates.
int g_frame = 0;
uint64_t g_game_ms = 0;
int g_timer_carry = 0;  // ms not yet added to timer[]
int64_t g_clock_epoch = 0;
int32_t g_clock_utc_offset = 0;

// localtime() / gmtime() into `out`, thread-safe on every system.
void local_tm(const std::time_t& t, std::tm& out) {
#ifdef _WIN32
    localtime_s(&out, &t);
#else
    localtime_r(&t, &out);
#endif
}
void utc_tm(const std::time_t& t, std::tm& out) {
#ifdef _WIN32
    gmtime_s(&out, &t);
#else
    gmtime_r(&t, &out);
#endif
}

int32_t utc_offset_now() {
    const std::time_t t = std::time(nullptr);
    std::tm local{}, utc{};
    local_tm(t, local);
    utc_tm(t, utc);
    utc.tm_isdst = local.tm_isdst;
    return static_cast<int32_t>(std::mktime(&local) - std::mktime(&utc));
}

// Fingerprint of everything the game state is made of, for online play's
// check that both machines are still running the same game.
uint64_t state_hash() {
    uint64_t h = 0xcbf29ce484222325ull;
    const auto mix = [&h](int64_t v) {
        for (int i = 0; i < 8; ++i) h = (h ^ ((static_cast<uint64_t>(v) >> (8 * i)) & 0xff)) * 0x100000001b3ull;
    };
    mix(g_rand_state);
    for (int t : timer) mix(t);
    for (const auto& up : scheduler().instances()) {
        const Process& p = *up;
        if (!p.alive()) continue;
        mix(p.id()), mix(static_cast<int>(p.status()));
        mix(p.x), mix(p.y), mix(p.z), mix(p.graph), mix(p.file), mix(p.angle), mix(p.size), mix(p.flags);
    }
    return h;
}

void show_fatal(const char* what) {
    SDL_Log("Error fatal: %s", what);
    std::fprintf(stderr, "Error fatal: %s\n", what);
    if (!g_automated) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PiX Pang", what, render::window());
}

// --keys "frame:code[:frames[:ascii]],..." : scripted key presses for automated
// runs; `ascii` also types that character (and sets scan_code) on the first frame.
struct ScriptedKey {
    int frame, code, frames, ascii;
};

// --mouse "frame:x:y[:buttons[:frames]],...": move the pointer there and hold
// the buttons (1 left, 2 right, 4 middle) for a few frames.
struct ScriptedMouse {
    int frame, x, y, buttons, frames;
};

std::vector<int> split_ints(const std::string& item) {
    std::vector<int> v;
    size_t pos = 0;
    while (pos <= item.size()) {
        size_t end = item.find(':', pos);
        if (end == std::string::npos) end = item.size();
        v.push_back(atoi(item.substr(pos, end - pos)));
        pos = end + 1;
    }
    return v;
}

std::vector<ScriptedMouse> parse_mouse(const std::string& spec) {
    std::vector<ScriptedMouse> out;
    size_t pos = 0;
    while (pos < spec.size()) {
        size_t end = spec.find(',', pos);
        if (end == std::string::npos) end = spec.size();
        const std::vector<int> v = split_ints(spec.substr(pos, end - pos));
        if (v.size() >= 3) out.push_back({v[0], v[1], v[2], v.size() > 3 ? v[3] : 0, v.size() > 4 ? v[4] : 6});
        pos = end + 1;
    }
    return out;
}

std::vector<ScriptedKey> parse_keys(const std::string& spec) {
    std::vector<ScriptedKey> out;
    size_t pos = 0;
    while (pos < spec.size()) {
        size_t end = spec.find(',', pos);
        if (end == std::string::npos) end = spec.size();
        const std::vector<int> v = split_ints(spec.substr(pos, end - pos));
        if (v.size() >= 2) out.push_back({v[0], v[1], v.size() > 2 ? v[2] : 6, v.size() > 3 ? v[3] : 0});
        pos = end + 1;
    }
    return out;
}

// --frames "N,A-B/step,...": the frames --shot captures, in order.
std::vector<int> parse_frames(const std::string& spec) {
    std::vector<int> out;
    size_t pos = 0;
    while (pos < spec.size()) {
        size_t end = spec.find(',', pos);
        if (end == std::string::npos) end = spec.size();
        const std::string item = spec.substr(pos, end - pos);
        const size_t dash = item.find('-'), slash = item.find('/');
        const int first = atoi(item);
        const int last = dash == std::string::npos ? first : atoi(item.substr(dash + 1));
        const int step = slash == std::string::npos ? 1 : std::max(1, atoi(item.substr(slash + 1)));
        for (int f = first; f <= last; f += step) out.push_back(f);
        pos = end + 1;
    }
    std::sort(out.begin(), out.end());
    if (out.empty()) out.push_back(30);
    return out;
}

// A '#' in the --shot path becomes the frame number.
std::string shot_name(const std::string& path, int frame) {
    const size_t hash = path.find('#');
    if (hash == std::string::npos) return path;
    char num[16];
    std::snprintf(num, sizeof num, "%06d", frame);
    return path.substr(0, hash) + num + path.substr(hash + 1);
}

// --shot: frames shown so far (replays included) and the ones to save.
std::string g_shot_path;
std::vector<int> g_shot_frames{30};
int g_frames_shown = 0;

// One more frame is about to be shown: saves it when --shot asks for it.
// False once an automated run is over.
bool next_shown_frame() {
    ++g_frames_shown;
    if (g_shot_path.empty()) return true;
    if (std::binary_search(g_shot_frames.begin(), g_shot_frames.end(), g_frames_shown))
        render::request_screenshot(shot_name(g_shot_path, g_frames_shown));
    return g_frames_shown <= g_shot_frames.back();
}

}  // namespace

// --- Video / timing ------------------------------------------------------------------

void set_mode(int width, int height, int /*depth*/) {
    if (width != render::width() || height != render::height())
        SDL_SetRenderLogicalPresentation(render::renderer(), width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    // In someone else's game the options are theirs, but the window is this
    // machine's (and a replay's run never changes it).
    if (!replay::watching()) render::set_fullscreen(net::own_fullscreen().value_or(full_screen));
}

void set_mode(int mode) { set_mode(mode / 10000, mode % 10000); }

void set_fps(int frames_per_second, int max_skip) {
    g_frame_ms = frames_per_second ? 1000 / frames_per_second : 1;
    g_max_jump = max_skip;
    g_next_frame_ticks = SDL_GetTicks() + g_frame_ms;
}

void set_title(std::string_view title) { render::set_title(std::string(title).c_str()); }

void set_icon(int file, int graph) {
    Map* m = map(file, graph);
    if (!m || !render::window()) return;
    SDL_Surface* s = SDL_CreateSurfaceFrom(m->width(), m->height(), SDL_PIXELFORMAT_ARGB8888, m->pixels(), m->width() * 4);
    if (!s) return;
    SDL_SetWindowIcon(render::window(), s);
    SDL_DestroySurface(s);
}

void select_joy(int /*n*/) {}

void say(std::string_view text) { SDL_Log("%.*s", static_cast<int>(text.size()), text.data()); }

int time() { return static_cast<int>(g_clock_epoch + static_cast<int64_t>(g_game_ms / 1000)); }

std::string ftime(std::string_view format, int t) {
    std::tm tm{};
    const std::time_t tt = static_cast<std::time_t>(t) + g_clock_utc_offset;
    utc_tm(tt, tm);
    char buf[256];
    const size_t n = std::strftime(buf, sizeof buf, std::string(format).c_str(), &tm);
    return std::string(buf, n);
}

void exit(std::string_view message, int code) {
    if (!message.empty()) SDL_Log("%.*s", static_cast<int>(message.size()), message.data());
    g_exit_requested = true;
    g_exit_code = code;
    if (scheduler().current()) throw ProcessKilled{};
}

void exit(int /*message*/, int code) { exit(std::string_view{}, code); }

bool exit_requested() { return g_exit_requested; }

// --- Maths ---------------------------------------------------------------------------

int rand(int min, int max) {
    return min + static_cast<int>((static_cast<double>(max - min + 1) * crt_rand()) / (32767 + 1.0));
}

void rand_seed(unsigned seed) { g_rand_state = seed; }

int get_distx(int angle, int dist) { return static_cast<int>(dist * std::cos(angle * kPi / 180000.0)); }
int get_disty(int angle, int dist) { return static_cast<int>(dist * -std::sin(angle * kPi / 180000.0)); }

// Can return negative angles (-90000..270000), as Fénix does.
int fget_angle(int x1, int y1, int x2, int y2) {
    const double dx = x2 - x1, dy = y2 - y1;
    if (dx == 0) return dy > 0 ? 270000 : 90000;
    const int angle = static_cast<int>(std::atan(dy / dx) * 180000.0 / kPi);
    return dx > 0 ? -angle : -angle + 180000;
}

int fget_dist(int x1, int y1, int x2, int y2) {
    const double dx = x2 - x1, dy = y2 - y1;
    return static_cast<int>(std::sqrt(dx * dx + dy * dy));
}

// Coordinates are divided by each process's resolution; the result is scaled
// back by the caller's.
int get_dist(int id) {
    const Process* a = scheduler().current();
    const Process* b = scheduler().find_instance(id);
    if (!a || !b) return 0;
    const int ax = a->resolution ? a->x / a->resolution : a->x, ay = a->resolution ? a->y / a->resolution : a->y;
    const int bx = b->resolution ? b->x / b->resolution : b->x, by = b->resolution ? b->y / b->resolution : b->y;
    const int d = fget_dist(ax, ay, bx, by);
    return a->resolution ? d * a->resolution : d;
}

int get_angle(int id) {
    const Process* a = scheduler().current();
    const Process* b = scheduler().find_instance(id);
    return a && b ? fget_angle(a->x, a->y, b->x, b->y) : 0;
}

void advance(int dist) {
    if (Process* me = scheduler().current()) {
        me->x += fixtoi(fmul(fcos(me->angle), itofix(dist)));
        me->y -= fixtoi(fmul(fsin(me->angle), itofix(dist)));
    }
}

// --- Strings -------------------------------------------------------------------------

std::string itoa(int v) { return std::to_string(v); }

int atoi(std::string_view s) {
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    bool neg = false;
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) neg = s[i++] == '-';
    long long v = 0;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') v = v * 10 + (s[i++] - '0');
    return static_cast<int>(neg ? -v : v);
}

std::string substr(std::string_view s, int start, int count) {
    // Works on characters, not bytes, so UTF-8 text is never cut in half.
    std::vector<size_t> starts;
    for (size_t i = 0; i < s.size();) {
        starts.push_back(i);
        next_code_point(s, i);
    }
    const int len = static_cast<int>(starts.size());
    if (start < 0) start = std::max(0, len + start);
    if (count < 0) count = len + count + 1 - start;
    if (start >= len || count <= 0) return {};
    const int end = std::min(len, start + count);
    const size_t b = starts[start], e = end < len ? starts[end] : s.size();
    return std::string(s.substr(b, e - b));
}

std::string chr(int code) {
    std::string out;
    code &= 0xff;
    if (code < 0x80) {
        out.push_back(static_cast<char>(code));
    } else {
        out.push_back(static_cast<char>(0xc0 | (code >> 6)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    }
    return out;
}

/// --- Main loop -----------------------------------------------------------------------

namespace {

void (*g_boot)() = nullptr;
void (*g_reset_game)() = nullptr;

// Starts the run over from `boot`: frame 0 comes next.
void start_run(journal::Boot boot, bool write_saved_data) {
    g_rand_state = boot.seed;
    g_clock_epoch = boot.epoch;
    g_clock_utc_offset = boot.utc_offset;
    argv = boot.argv;
    use_saved_data(boot.saved, write_saved_data);
    g_frame = 0;
    g_game_ms = 0;
    g_timer_carry = 0;
    journal::begin(std::move(boot));
    replay::new_run();
    ranking::new_run();
}

// A run of this machine's own starting now.
journal::Boot own_boot(uint32_t seed, std::vector<std::string> args) {
    journal::Boot boot;
    boot.seed = seed;
    boot.epoch = std::time(nullptr);
    boot.utc_offset = utc_offset_now();
    boot.argv = std::move(args);
    boot.saved = collect_saved_data();
    return boot;
}

// A journal event, at its frame: it takes effect and goes into this run's journal.
void apply_event(const journal::Event& e) {
    net::apply_event(e);
    replay::apply_event(e);
    ranking::apply_event(e);
    journal::add_event(e.kind, e.data);
}

// The engine and the game as the program started (the window and the audio
// device stay).
void reset_engine() {
    scheduler().reset();
    text::reset();
    fonts().reset();
    graphics().reset();
    audio::reset();
    render::reset();
    reset_files();
    input::reset();
    for (int& t : timer) t = 0;
    full_screen = false;
    dump_type = restore_type = 0;
    graph_mode = alpha_steps = 16;
    sound_freq = 22050, sound_mode = 1;
    g_frame_ms = 40;
    g_max_jump = 2;
    g_current_jump = 0;
    if (g_reset_game) g_reset_game();
}

// After frame g_frame ran: its fingerprint every kHashEvery frames (and every
// frame during a session, for the debug log).
void fingerprint() {
    const bool kept = g_frame % journal::kHashEvery == 0;
    if (!kept && !net::active()) return;
    const uint64_t h = state_hash();
    if (kept) journal::add_hash(g_frame, h);
    net::report_hash(g_frame, h);
}

// The frame is over: it goes into the journal and the timers move.
void end_frame(const journal::Step& step) {
    journal::add(step);
    net::fed();  // a session's spectators get it
    g_timer_carry += step.elapsed;
    for (int& t : timer) t += g_timer_carry / 10;
    g_timer_carry %= 10;
    g_game_ms += step.elapsed;
    ++g_frame;
}

// Joining someone's game: start over from where the host started and run its
// journal at full speed, checking the fingerprints, until both machines are at
// the same frame. Then the session runs.
void catch_up(net::Catchup& c) {
    reset_engine();
    start_run(std::move(c.journal.boot), false);  // this machine's own saved data stays untouched
    audio::set_silent(true);
    g_boot();
    uint64_t shown = 0;
    bool ok = true;
    size_t next_event = 0;
    for (size_t r = 0; r < c.journal.runs.size() && ok; ++r) {
        const journal::Step& step = c.journal.runs[r].step;
        for (uint32_t n = 0; n < c.journal.runs[r].count && ok; ++n) {
            for (; next_event < c.journal.events.size() && c.journal.events[next_event].frame <= g_frame; ++next_event) {
                apply_event(c.journal.events[next_event]);
            }
            input::apply(step.first);
            input::set_second(step.second);
            scheduler().run_frame();
            if (g_frame % journal::kHashEvery == 0) {
                const uint64_t h = state_hash();
                journal::add_hash(g_frame, h);
                net::report_hash(g_frame, h);
                const size_t i = static_cast<size_t>(g_frame / journal::kHashEvery);
                if (i < c.journal.hashes.size() && c.journal.hashes[i] != h) {
                    net::catch_up_failed();
                    ok = false;
                    break;
                }
            }
            end_frame(step);
            if (SDL_GetTicks() - shown >= 100) {
                bool quit = false;
                if (!net::catching_up(g_frame, c.start, quit)) {
                    if (quit) g_exit_requested = true;
                    ok = false;
                }
                shown = SDL_GetTicks();
            }
        }
    }
    input::set_second(InputFrame{});
    audio::set_silent(false);
    if (ok) net::begin(g_frame);
}

// Watching a replay: the run starts over from the replay's start and runs its
// journal, the part before its game at full speed, unseen and silent, and then
// the game at its pace, until it ends or the player leaves (Esc). A live one
// (a game under way, net::spectate()) keeps getting the host's frames as they
// are played and runs a little behind them. Then a new run of this machine's
// own starts, with the replay's `back_arg` on its command line. Holding the
// right arrow plays a replay faster.
void watch(replay::Watch& w, const std::vector<std::string>& program_args) {
    reset_engine();
    net::begin_replay();
    replay::begin_watch(w);
    journal::Snapshot& j = w.journal;
    start_run(std::move(j.boot), false);  // whatever it saves stays in memory
    audio::set_silent(true);
    g_boot();
    bool quit = false, stop = false, shown = false, ended = !w.live;
    uint64_t progress_at = 0, next_frame = 0, drawn_at = 0;
    int jump = 0, total = j.frames();
    size_t r = 0, next_event = 0;
    uint32_t n = 0;  // steps of run r already run
    const auto handle_events = [&] {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) quit = stop = true;
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) stop = true;
            input::handle_event(e);
        }
    };
    while (!stop) {
        if (!ended) {
            int added = 0;
            if (!net::spectate_more(j, added)) ended = true;
            total += added;
        }
        if (r < j.runs.size() && n >= j.runs[r].count) {
            ++r, n = 0;
            continue;
        }
        if (r >= j.runs.size()) {
            if (ended) {
                if (w.live) replay::live_ended();
                break;
            }
            // Waiting for the host's next frame.
            handle_events();
            if (shown && SDL_GetTicks() - drawn_at > 100) {
                render::draw_frame();
                drawn_at = SDL_GetTicks();
            }
            SDL_Delay(2);
            continue;
        }
        const journal::Step step = j.runs[r].step;
        ++n;
        for (; next_event < j.events.size() && j.events[next_event].frame <= g_frame; ++next_event)
            apply_event(j.events[next_event]);
        input::apply(step.first);
        input::set_second(step.second);
        scheduler().run_frame();
        // The replayed game may end the program: that only ends the replay.
        if (g_exit_requested || scheduler().empty()) stop = true;
        g_exit_requested = false;
        if (g_frame % journal::kHashEvery == 0) {
            const uint64_t h = state_hash();
            journal::add_hash(g_frame, h);
            net::report_hash(g_frame, h);  // only to the --net-log
            const size_t i = static_cast<size_t>(g_frame / journal::kHashEvery);
            if (i < j.hashes.size() && j.hashes[i] != h) {
                replay::mismatch();
                stop = true;
            }
        }
        end_frame(step);

        handle_events();
        if (g_frame < w.start) {
            if (SDL_GetTicks() - progress_at >= 100) {
                replay::loading(g_frame, w.start);
                progress_at = SDL_GetTicks();
            }
            continue;
        }
        if (!shown) {
            shown = true;
            audio::set_silent(false);
            next_frame = SDL_GetTicks();
        }
        if (!next_shown_frame()) quit = stop = true;
        // At the game's pace (gr_wait_frame()), or four times as fast: holding
        // the right arrow, or live when the host's frames pile up. A frame
        // behind time is not drawn (up to the game's frame skip).
        int key_count = 0;
        const bool* keys = SDL_GetKeyboardState(&key_count);
        const bool right = keys && SDL_SCANCODE_RIGHT < key_count && keys[SDL_SCANCODE_RIGHT];
        const bool fast = w.live ? total - g_frame > 20 : right;
        const uint64_t now = SDL_GetTicks();
        if (now < next_frame) SDL_Delay(static_cast<Uint32>(next_frame - now));
        else if (now > next_frame + 250) next_frame = now;  // far behind: no catching up
        next_frame += fast ? std::max(1, g_frame_ms / 4) : g_frame_ms;
        if (SDL_GetTicks() > next_frame && jump < g_max_jump) {
            ++jump;
        } else {
            jump = 0;
            render::draw_frame();
            drawn_at = SDL_GetTicks();
        }
    }
    input::set_second(InputFrame{});
    audio::set_silent(false);
    replay::end_watch();
    net::end_replay();

    // This machine's own run again, new, back on the screen it was on.
    reset_engine();
    std::vector<std::string> args = program_args;
    if (!w.back_arg.empty()) args.push_back(w.back_arg);
    start_run(own_boot(static_cast<uint32_t>(std::time(nullptr)), std::move(args)), true);
    g_exit_requested = quit;
    if (!quit) g_boot();
}

}  // namespace

int run(int argc, char** args, const RunOptions& options, void (*boot)()) {
    argv.assign(args, args + argc);
    net::take_args(argv);
    const std::vector<std::string> program_args = argv;
    bool fast = false, paced = false;
    std::vector<ScriptedKey> scripted;
    std::vector<ScriptedMouse> scripted_mouse;
    int window_x = -1, window_y = -1;
    uint32_t seed = static_cast<uint32_t>(std::time(nullptr));
    for (size_t i = 1; i < argv.size(); ++i) {
        const bool has_value = i + 1 < argv.size();
        if (argv[i] == "--shot" && has_value) g_shot_path = argv[i + 1];
        if (argv[i] == "--frames" && has_value) g_shot_frames = parse_frames(argv[i + 1]);
        if (argv[i] == "--keys" && has_value) scripted = parse_keys(argv[i + 1]);
        if (argv[i] == "--mouse" && has_value) scripted_mouse = parse_mouse(argv[i + 1]);
        if (argv[i] == "--seed" && has_value) seed = static_cast<uint32_t>(atoi(argv[i + 1]));
        if (argv[i] == "--fast") fast = true;
        if (argv[i] == "--paced") paced = true;
        if (argv[i] == "--winpos" && has_value) {
            const std::vector<int> v = split_ints(std::string(argv[i + 1]));
            if (v.size() >= 2) window_x = v[0], window_y = v[1];
        }
    }

    g_automated = !g_shot_path.empty();
    g_boot = boot;
    g_reset_game = options.reset_game;
    install_crash_handler(show_fatal);
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return 1;
    }
    if (!render::init(options.title.c_str(), options.width, options.height, full_screen)) return 1;
    if (window_x >= 0 && window_y >= 0) SDL_SetWindowPosition(render::window(), window_x, window_y);
    input::init();
    audio::init();
    SDL_StartTextInput(render::window());

    int exit_code = 0;
    try {
        if (!options.data_marker.empty() && !locate_data_dir(options.data_marker))
            exit("No se encontraron los datos del juego (" + options.data_marker + ")", 1);
        if (!g_exit_requested) {
            // Everything the run depends on, from the start (see journal.hpp).
            start_run(own_boot(seed, argv), true);
            boot();
            net::start_from_args();
        }

        uint64_t last_frame_ticks = SDL_GetTicks();
        int scripted_buttons = 0;
        int drawn = 0;
        uint64_t fps_window_start = last_frame_ticks;
        g_next_frame_ticks = last_frame_ticks + g_frame_ms;
        while (!g_exit_requested && !scheduler().empty()) {
            if (!next_shown_frame()) break;
            const int frames = g_frames_shown;

            // A session this machine joined is over: its own game again, back on
            // the Online screen (the one it ran was the host's).
            if (net::guest_session_ended()) {
                reset_engine();
                std::vector<std::string> own_args = program_args;
                own_args.push_back("--online=0");
                start_run(own_boot(static_cast<uint32_t>(std::time(nullptr)), std::move(own_args)), true);
                g_boot();
                last_frame_ticks = SDL_GetTicks();
                g_next_frame_ticks = last_frame_ticks + g_frame_ms;
                continue;
            }
            // Joining someone's game: catch up with it first.
            if (std::optional<net::Catchup> c = net::poll()) {
                if (c->spectating) {
                    replay::Watch w;
                    w.journal = std::move(c->journal);
                    w.start = c->start;
                    w.live = true;
                    w.back_arg = c->back_arg;
                    watch(w, program_args);
                } else {
                    catch_up(*c);
                }
                last_frame_ticks = SDL_GetTicks();
                g_next_frame_ticks = last_frame_ticks + g_frame_ms;
                if (g_exit_requested) break;
            }
            // A replay to watch (this machine's run starts over afterwards).
            ranking::poll();
            if (std::optional<replay::Watch> w = replay::poll()) {
                watch(*w, program_args);
                last_frame_ticks = SDL_GetTicks();
                g_next_frame_ticks = last_frame_ticks + g_frame_ms;
                if (g_exit_requested) break;
                continue;
            }

            // This machine's input for the frame. Like Fénix, key() sees the
            // state copied before this frame's events are read, so it lags one
            // frame behind.
            if (!net::active()) input::warp_pointer();
            InputFrame local = input::begin_frame(g_automated);
            for (const ScriptedKey& k : scripted)
                if (frames >= k.frame && frames < k.frame + k.frames) local.set_key(k.code);
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) g_exit_requested = true;
                input::handle_event(e);
            }
            input::end_frame(local);
            for (const ScriptedKey& k : scripted)
                if (frames == k.frame && k.ascii) local.scan_code = static_cast<uint8_t>(k.code), local.ascii = static_cast<uint8_t>(k.ascii);
            for (const ScriptedMouse& m : scripted_mouse) {
                const bool press = frames == m.frame, release = m.buttons && frames == m.frame + m.frames;
                if (!press && !release) continue;
                local.mouse_buttons |= InputFrame::kMoved;
                local.mouse_x = static_cast<int16_t>(m.x);
                local.mouse_y = static_cast<int16_t>(m.y);
                scripted_buttons = press ? m.buttons : 0;
            }
            local.mouse_buttons |= static_cast<uint8_t>(scripted_buttons);
            replay::filter_input(local);

            // Online, both players' input for this frame (waits for the other side).
            InputFrame first = local, second;
            if (net::active()) {
                bool quit = false;
                if (!net::exchange(g_frame, local, first, second, quit)) {
                    if (quit) g_exit_requested = true;
                    first = local;
                    second = InputFrame{};
                }
            }
            input::apply(first);
            input::set_second(second);
            const bool online = net::active();

            scheduler().run_frame();
            fingerprint();
            if (g_exit_requested) break;

            // gr_wait_frame()
            const uint64_t now = SDL_GetTicks();
            int elapsed = static_cast<int>(std::min<uint64_t>(now - last_frame_ticks, 65535));
            last_frame_ticks = now;
            // Automated and online runs: timers move as if every frame took its
            // full time, so the game does the same on every run and machine.
            if (fast || g_automated || online) elapsed = g_frame_ms;
            bool jump = false;
            if (fast || (g_automated && !paced)) {
                // No pacing.
            } else if (now > g_next_frame_ticks) {
                g_next_frame_ticks = now > g_next_frame_ticks + g_frame_ms ? now + g_frame_ms : g_next_frame_ticks + g_frame_ms;
                if (g_current_jump < g_max_jump) {
                    ++g_current_jump;
                    jump = true;
                } else {
                    g_current_jump = 0;
                }
            } else {
                const uint64_t delay = g_next_frame_ticks - now;
                g_next_frame_ticks += g_frame_ms;
                if (delay) SDL_Delay(static_cast<Uint32>(delay));
                g_current_jump = 0;
            }

            // gr_draw_frame(): a skipped frame still counts towards the jump limit.
            if (jump) {
                ++g_current_jump;
            } else {
                render::draw_frame();
                ++drawn;
            }

            end_frame({first, second, static_cast<uint16_t>(elapsed)});

            const uint64_t after = SDL_GetTicks();
            if (after - fps_window_start >= 1000) {
                fps = drawn;
                drawn = 0;
                fps_window_start = after;
            }
        }
        exit_code = g_exit_code;
    } catch (const std::exception& ex) {
        show_fatal(ex.what());
        exit_code = 1;
    }

    net::shutdown();
    scheduler().kill_all();
    scheduler().run_frame();  // sweeps every process
    audio::shutdown();
    fonts().release_textures();
    graphics().release_textures();
    input::shutdown();
    render::shutdown();
    SDL_Quit();
    return exit_code;
}

}  // namespace fx
