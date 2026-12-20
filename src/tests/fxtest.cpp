// Runtime semantics tests. Runs without a window: the scheduler, loaders,
// collision, maths, files and the audio mixer (on SDL's dummy driver) are
// exercised. Exit code 0 = all passed.
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "engine/fenix.hpp"

using namespace fx;

namespace {

int g_failures = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("  FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                                    \
        }                                                                    \
    } while (0)

std::vector<std::string> g_log;

void reset() {
    scheduler().kill_all();
    scheduler().run_frame();
    g_log.clear();
}

// --- Scheduler -------------------------------------------------------------------

struct Logger : Process {
    std::string name;
    int percent;
    explicit Logger(std::string n, int pct = 100) : name(std::move(n)), percent(pct) {}
    Task run() override {
        for (;;) {
            g_log.push_back(name);
            co_await frame(percent);
        }
    }
};

struct Child : Process {
    Task run() override {
        g_log.push_back("child-start");
        co_await frame();
        g_log.push_back("child-2");
    }
};

struct Parent : Process {
    int child_id = 0;
    Task run() override {
        g_log.push_back("parent-before");
        child_id = spawn<Child>();
        g_log.push_back("parent-after");
        co_await frame();
    }
};

struct Killer : Process {
    Task run() override {
        let_me_alone();
        co_await frame();
    }
};

struct Victim : Process {
    Task run() override {
        g_log.push_back("victim-before");
        spawn<Killer>();
        g_log.push_back("victim-after");  // must never run: the victim died above
        co_await frame();
    }
};

// Like tour_mode(): a long-running loop that, after a FRAME inside an IF,
// calls a process that kills it (inicio() starts with let_me_alone()).
struct Looper : Process {
    int round = 0;
    Task run() override {
        for (;;) {
            ++round;
            if (round % 3 == 0) {
                g_log.push_back("looper-wait");
                co_await frame();
                spawn<Killer>();
                g_log.push_back("looper-after");  // must never run
            }
            co_await frame();
        }
    }
};

void test_scheduler() {
    std::puts("scheduler");
    reset();

    // Eager start: the child runs up to its first FRAME inside spawn().
    const int parent = spawn<Parent>();
    CHECK((g_log == std::vector<std::string>{"parent-before", "child-start", "parent-after"}));
    const auto* p = static_cast<const Parent*>(find(parent));
    CHECK(p && exists(p->child_id));
    CHECK(find(p->child_id)->father == parent);
    CHECK(p->son == p->child_id);

    // The child finishes on its second run (next frame) and disappears.
    const int child = p->child_id;
    scheduler().run_frame();  // frame in which they were created
    CHECK(exists(child));
    scheduler().run_frame();
    CHECK(!exists(child));
    reset();

    // FRAME(200) runs every other frame; FRAME(50) twice per frame.
    spawn<Logger>("slow", 200);
    spawn<Logger>("fast", 50);
    scheduler().run_frame();  // settle the first, partial frame
    g_log.clear();
    for (int i = 0; i < 4; ++i) scheduler().run_frame();
    int slow = 0, fast = 0;
    for (const auto& s : g_log) (s == "slow" ? slow : fast)++;
    CHECK(slow == 2);
    CHECK(fast == 8);
    reset();

    // Priority decides execution order; ties follow msvcrt's unstable qsort,
    // like Fénix 0.84 on Windows (here: c before a).
    spawn<Logger>("a");
    const int b = spawn<Logger>("b");
    spawn<Logger>("c");
    find(b)->priority = 5;
    scheduler().run_frame();
    g_log.clear();
    scheduler().run_frame();
    CHECK((g_log == std::vector<std::string>{"b", "c", "a"}));
    reset();

    // Kills take effect at once, and a process killed while it is running stops.
    const int v = spawn<Victim>();
    CHECK((g_log == std::vector<std::string>{"victim-before"}));
    CHECK(!exists(v));
    reset();

    // Killed by a child after being resumed (not on its first run).
    const int looper = spawn<Looper>();
    for (int i = 0; i < 6; ++i) scheduler().run_frame();
    CHECK(!exists(looper));
    CHECK(std::find(g_log.begin(), g_log.end(), "looper-wait") != g_log.end());
    CHECK(std::find(g_log.begin(), g_log.end(), "looper-after") == g_log.end());
    reset();

    const int l1 = spawn<Logger>("x");
    signal(l1, s_kill);
    CHECK(!exists(l1));
    g_log.clear();
    scheduler().run_frame();
    CHECK(g_log.empty());
    reset();
}

// --- Collision -------------------------------------------------------------------

struct Ball : Process {
    Ball(int px, int py, int g) { x = px, y = py, graph = g; }
    Task run() override {
        for (;;) co_await frame();
    }
};

struct Probe : Process {
    Probe(int px, int py, int g) { x = px, y = py, graph = g; }
    int test_type() { return collision<Ball>(); }
    int test_id(int other) { return collision(other); }
    Task run() override {
        for (;;) co_await frame();
    }
};

void test_collision() {
    std::puts("collision");
    reset();
    if (!map(0, 701) || !map(0, 434)) {
        std::puts("  (sin datos del juego: se omite)");
        return;
    }
    const int bw = graphic_info(0, 701, G_WIDE);  // small ball

    auto* probe = static_cast<Probe*>(find(spawn<Probe>(400, 300, 701)));
    const int far_ball = spawn<Ball>(400 + bw * 3, 300, 701);
    CHECK(probe->test_id(far_ball) == 0);

    // collision(id) answers 1/0, not the id.
    const int near_ball = spawn<Ball>(400 + bw / 2, 300, 701);
    CHECK(probe->test_id(near_ball) == 1);

    // Bounding boxes overlap at the corner but the round shapes do not.
    const int corner = spawn<Ball>(400 + bw - 2, 300 + bw - 2, 701);
    CHECK(probe->test_id(corner) == 0);

    // Scaling makes it reach.
    find(corner)->size = 200;
    CHECK(probe->test_id(corner) == 1);
    signal(corner, s_kill);
    signal(far_ball, s_kill);

    // A thin vertical bar (15x121) only touches a ball beside it once rotated 90°.
    const int bar = spawn<Ball>(400, 300 + 50, 434);
    probe->x = 400 + 60, probe->y = 300 + 50;
    CHECK(probe->test_id(bar) == 0);
    find(bar)->angle = 90000;
    CHECK(probe->test_id(bar) == 1);
    signal(bar, s_kill);

    // Successive collision(type) calls return every match and then 0.
    probe->x = 400, probe->y = 300;
    const int second = spawn<Ball>(400 - bw / 2, 300, 701);
    const int r1 = probe->test_type(), r2 = probe->test_type(), r3 = probe->test_type();
    CHECK(r1 != 0 && r2 != 0 && r1 != r2);
    CHECK((r1 == near_ball || r1 == second) && (r2 == near_ball || r2 == second));
    CHECK(r3 == 0);
    CHECK(probe->test_type() == r1);  // restarted after the miss
    reset();
}

// --- Strings ---------------------------------------------------------------------

void test_strings() {
    std::puts("strings");
    CHECK(substr("hola", 0, -2) == "hol");  // backspace idiom used by the game
    CHECK(substr("hola", 0, -1) == "hola");
    CHECK(substr("hola", 1, 2) == "ol");
    CHECK(substr("pingüino", 0, -2) == "pingüin");
    CHECK(chr(241) == "ñ");
    CHECK(atoi(" 42abc") == 42);
    CHECK(atoi("-7") == -7);
}

// --- Maths -------------------------------------------------------------------------

void test_maths() {
    std::puts("maths");
    // msvcrt's rand() after srand(1): 41, 18467, 6334.
    rand_seed(1);
    const int r1 = fx::rand(0, 32767), r2 = fx::rand(0, 32767), r3 = fx::rand(0, 32767);
    CHECK(r1 == 41 && r2 == 18467 && r3 == 6334);
    // Fénix's fget_angle can be negative (down-right is -45000, not 315000).
    CHECK(fget_angle(0, 0, 10, 10) == -45000);
    CHECK(fget_angle(0, 0, -10, 0) == 180000);
    CHECK(fget_angle(0, 0, 0, 10) == 270000);
}

// --- Files -----------------------------------------------------------------------

struct Level {  // the layout of a .pang file (Fénix arrays have N+1 elements)
    int32_t bx[201] = {}, by[201] = {}, btipo[201] = {}, br[201] = {};
    int32_t btime = 0;
    template <class A>
    void io(A& a) {
        a(bx), a(by), a(btipo), a(br), a(btime);
    }
};

struct Packed {
    int32_t i = 0;
    uint8_t b = 0;
    uint16_t w = 0;
    std::string s;
    template <class A>
    void io(A& a) {
        a(i), a(b), a(w), a(s);
    }
};

void test_files() {
    std::puts("files");
    if (!file_exists("lng/espanol.lng")) {
        std::puts("  (sin datos del juego: se omite)");
        return;
    }
    // Latin-1 lines are converted; the UTF-8 ones (france.lng) are kept.
    int h = fopen("lng/espanol.lng", O_READ);
    std::string line;
    for (int n = 0; n < 17; ++n) line = fgets(h);
    fclose(h);
    CHECK(line == "Apoyo en la programación:\n");
    h = fopen("lng/france.lng", O_READ);
    for (int n = 0; n < 63; ++n) line = fgets(h);
    fclose(h);
    CHECK(line == "Plein écran\n");

    // glob() walks the matches alphabetically, then returns "" and restarts.
    std::vector<std::string> names;
    for (std::string n; !(n = glob("lng/*.lng")).empty();) names.push_back(n);
    CHECK(names.size() == 7 && names[0] == "catala.lng" && names[3] == "france.lng");
    CHECK(glob("lng/*.lng") == "catala.lng");
    while (!glob("lng/*.lng").empty()) {}

    // save()/load(): packed little-endian, like Fénix.
    Level level;
    CHECK(load("tour/1.pang", level));
    SaveWriter w;
    w(level);
    CHECK(w.data.size() == 3220);
    Packed p{-2, 200, 513, "hola"};
    SaveWriter pw;
    pw(p);
    CHECK(pw.data.size() == 4 + 1 + 2 + 4 + 4);
    Packed q;
    SaveReader r(pw.data);
    r(q);
    CHECK(q.i == -2 && q.b == 200 && q.w == 513 && q.s == "hola");
}

// --- Audio -------------------------------------------------------------------------

void test_audio() {
    std::puts("audio");
    if (!file_exists("cd-ogg/menu.ogg")) {
        std::puts("  (sin datos del juego: se omite)");
        return;
    }
    // SDL's dummy driver consumes the mix in real time without a sound card.
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    if (!SDL_Init(SDL_INIT_AUDIO)) {
        std::printf("  (sin audio: %s)\n", SDL_GetError());
        return;
    }
    audio::init();
    for (const char* song : {"cd-ogg/menu.ogg", "cd-ogg/pang2.ogg", "cd-ogg/monstruos/fmars.xm"}) {
        const int id = load_song(song);
        CHECK(id > 0);
        play_song(id, 0);
        SDL_Delay(300);
        CHECK(is_playing_song());
        stop_song();
        CHECK(!is_playing_song());
    }
    CHECK(load_song("cd-ogg/creditos.it") == -1);  // missing in the game, like in the original
    // Impulse Tracker music of the older versions (versiones/, when there).
    if (file_exists("versiones/PiX Pang 1.0/cosas/music5.iT")) {
        const int id = load_song("versiones/PiX Pang 1.0/cosas/music5.iT");
        CHECK(id > 0);
        play_song(id, 0);
        SDL_Delay(300);
        CHECK(is_playing_song());
        stop_song();
        std::puts("  music5.iT: ok");
    }

    // 20.ogg (stage clear) is 48 kHz: 178176 samples, 3.71 s. SDL 1.2 did not
    // resample it to the 44.1 kHz mixer, so in the original it lasts 4.04 s.
    const int jingle = load_song("cd-ogg/20.ogg");
    play_song(jingle, 0);
    const uint64_t start = SDL_GetTicks();
    while (is_playing_song() && SDL_GetTicks() - start < 6000) SDL_Delay(5);
    const uint64_t played = SDL_GetTicks() - start;
    std::printf("  20.ogg: %llu ms\n", static_cast<unsigned long long>(played));
    CHECK(played > 3900 && played < 4250);

    const int wav = load_wav("wav/s001.wav");
    CHECK(wav > 0);
    // Eight channels: a ninth sound is dropped, as SDL_mixer did for Fénix.
    int last = 0;
    for (int n = 0; n < 9; ++n) last = play_wav(wav, -1);
    CHECK(last == -1);
    for (int c = 0; c < 8; ++c) stop_wav(c);
    CHECK(play_wav(wav, 0) == 0);
    audio::shutdown();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

}  // namespace

int main(int, char**) {
    locate_data_dir("fpg/pixpang.fpg");
    load_fpg("fpg/pixpang.fpg");

    test_scheduler();
    test_collision();
    test_strings();
    test_maths();
    test_files();
    test_audio();

    scheduler().kill_all();
    scheduler().run_frame();
    if (g_failures) std::printf("%d comprobaciones fallaron\n", g_failures);
    else std::puts("OK");
    return g_failures ? 1 : 0;
}
