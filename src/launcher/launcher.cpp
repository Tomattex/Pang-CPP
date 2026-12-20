// The launcher: what a player opens to play PiX Pang (an addition of the port).
//
// One screen made of the game's own pieces: a level in progress (one of its
// photos, darkened, inside the wooden frame, the stone bar with Pix and Pux,
// balls that bounce and split like the game's), the PIXPANG logo, panels like
// the main menu's and rows like its options screen. From there the game starts
// where the player wants (the menus, the Online screen or the replays), the
// full screen, 16-bit colours and online nickname change without opening it,
// and older versions of PiX Pang (versiones/) start on the Fénix interpreter.
//
// It runs on the port's runtime, like fxview, so it draws exactly like the game.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "engine/fenix.hpp"
#include "engine/flags.hpp"
#include "engine/net.hpp"
#include "engine/ranking.hpp"
#include "launcher/settings.hpp"

using namespace fx;

namespace {

// --- Words -------------------------------------------------------------------------------
// The launcher's own, in every language of the game. "Pantalla completa",
// "Sí" and "No" come from the game's lng files instead (settings.hpp).

struct Words {
    const char* lng;
    const char* nick;      // as on the game's Online screen
    const char* colors16;  // as on the game's options screen (game/video.cpp)
    const char* version;
    const char* missing;   // %s: the game's file
    const char* games;     // the glance at the server: %s games to join, %s being played
};

const Words kWords[] = {
    {"espanol", "Apodo: ", "Colores de 16 bits", "Versión", "No se encontró %s", "Online: %s para unirse, %s en juego"},
    {"english", "Nickname: ", "16-bit colours", "Version", "%s was not found", "Online: %s to join, %s being played"},
    {"catala", "Àlies: ", "Colors de 16 bits", "Versió", "No s'ha trobat %s", "En línia: %s per unir-s'hi, %s en joc"},
    {"galego", "Alcume: ", "Cores de 16 bits", "Versión", "Non se atopou %s", "En liña: %s para unirse, %s en xogo"},
    {"portuguese", "Apelido: ", "Cores de 16 bits", "Versão", "%s não foi encontrado", "Online: %s para entrar, %s em jogo"},
    {"italiano", "Soprannome: ", "Colori a 16 bit", "Versione", "%s non trovato", "Online: %s in attesa, %s in corso"},
    {"france", "Pseudo : ", "Couleurs 16 bits", "Version", "%s introuvable", "En ligne : %s à rejoindre, %s en cours"},
};

// The game's language; before the game ever chose one, the system's.
const Words& words_for(const std::string& language) {
    std::string lng = language;
    if (lng.empty()) {
        int count = 0;
        SDL_Locale** locales = SDL_GetPreferredLocales(&count);
        const std::string code = locales && count > 0 && locales[0]->language ? locales[0]->language : "";
        SDL_free(locales);
        lng = code == "es" ? "espanol" : code == "ca" ? "catala" : code == "gl" ? "galego" : code == "pt" ? "portuguese"
            : code == "it" ? "italiano" : code == "fr" ? "france" : "english";
    }
    for (const Words& w : kWords)
        if (lng == w.lng) return w;
    return kWords[1];
}

std::string fill_in(const char* pattern, const std::string& value, const std::string& second = {}) {
    char out[256];
    std::snprintf(out, sizeof out, pattern, value.c_str(), second.c_str());
    return out;
}

// --- State -------------------------------------------------------------------------------

constexpr int kPanelSize = 60;  // the menu's panels, smaller: three fit in a row
constexpr int kPanelY = 200;
constexpr int kRowsY = 300, kRowStep = 36;  // the settings, like the options screen's rows
constexpr int kRowsLeft = 170, kRowsRight = 630;
constexpr int kFloor = 500;  // where the balls bounce, as in a level
constexpr int kPhotoAlpha = 128;  // the photo over black: half as bright, so the menu stands out
constexpr size_t kNickChars = 16;  // as on the game's Online screen

int fnt1 = 0;                            // textos.fnt, the game's fnt1
int fnt3 = 0;                            // textos2.fnt, the small one of the game's scores
int s_hover = 0, s_click = 0, s_pop = 0;  // the game's s9, s7 and s2
int logo = 0, pixjuegos = 0;
const Words* words = &kWords[0];
launcher::Settings settings;
launcher::GameWords game_words;

// What the pointer does is worked out by the processes that come first in a
// frame (the pointer, then the panels), for the balls that come after them.
bool clicked = false;    // left button, Enter or the gamepad's A, this frame only
bool pad_down = false;   // the gamepad's A or Start held (Pad)
bool over_menu = false;  // on a panel, a row or a link: a click there is not for a ball
bool editing = false;    // typing the nickname: the keys go there
std::string typing;
std::string message;  // shown under the rows for a while (a problem starting the game)
int message_frames = 0;
int balls = 0;

namespace fs = std::filesystem;

fs::path launcher_dir() {
    const char* base = SDL_GetBasePath();
    if (!base) return fs::current_path();
    const std::string b(base);
    return fs::path(std::u8string(b.begin(), b.end()));
}

std::string utf8(const fs::path& p) {
    const auto u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
}

// Starts `program` (next to the launcher) with `args` from `dir` (by default
// the game's folder).
bool start(const std::string& program, std::vector<std::string> args, const fs::path& dir = data_dir()) {
    const fs::path exe = launcher_dir() / program;
    std::error_code ec;
    if (!fs::exists(exe, ec)) {
        message = fill_in(words->missing, program);
        message_frames = 300;
        return false;
    }
    args.insert(args.begin(), utf8(exe));
    std::vector<const char*> c_args;
    for (const std::string& a : args) c_args.push_back(a.c_str());
    c_args.push_back(nullptr);
    const std::string cwd = utf8(dir);
    const SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, c_args.data());
    SDL_SetStringProperty(props, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, cwd.c_str());
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process* process = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!process) {
        message = SDL_GetError();
        message_frames = 300;
        return false;
    }
    SDL_DestroyProcess(process);  // it keeps running
    return true;
}

#ifdef _WIN32
constexpr const char* kGame = "pixpang.exe";
constexpr const char* kInterpreter = "pixpang-fxi.exe";
#else
constexpr const char* kGame = "pixpang";
constexpr const char* kInterpreter = "pixpang-fxi";
#endif

// The versions there are to play: the port's 2.0 (the translated game, with
// online play and replays), the original 2.0 (the game folder's own
// pixpang.dcb, with the same saves) and every folder of versiones/ with a
// compiled Fénix program in it; all but the first run on the interpreter (src/fxi).
struct Version {
    std::string folder;  // in versiones/; "" for the port's 2.0, "." for the original's
    std::string shown;   // its name without "PiX Pang "
    fs::path dcb;
};
std::vector<Version> versions;
size_t chosen = 0;

void find_versions() {
    versions = {{"", "2.0 (2026 C++ Port)", {}}};
    std::error_code exists;
    if (fs::is_regular_file(data_dir() / "pixpang.dcb", exists))
        versions.push_back({".", "2.0 (original)", data_dir() / "pixpang.dcb"});
    std::vector<Version> found;
    std::error_code ec;
    for (const auto& dir : fs::directory_iterator(data_dir() / "versiones", ec)) {
        if (!dir.is_directory(ec)) continue;
        for (const auto& file : fs::directory_iterator(dir.path(), ec)) {
            std::string ext = utf8(file.path().extension());
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext != ".dcb") continue;
            Version v{utf8(dir.path().filename()), {}, file.path()};
            v.shown = v.folder;
            for (const char* prefix : {"PiX Pang ", "PiX "})
                if (v.shown.starts_with(prefix)) {
                    v.shown.erase(0, std::char_traits<char>::length(prefix));
                    break;
                }
            found.push_back(v);
            break;
        }
    }
    std::sort(found.begin(), found.end(), [](const Version& a, const Version& b) { return a.folder < b.folder; });
    versions.insert(versions.end(), found.begin(), found.end());
    chosen = 0;
    for (size_t k = 0; k < versions.size(); ++k)
        if (versions[k].folder == settings.version) chosen = k;
}

bool port_chosen() { return versions.empty() || versions[chosen].dcb.empty(); }

// --- Music --------------------------------------------------------------------------------
// The chosen version's own menu music, as its menu plays it (which song each
// one loads there, seen with FXI_TRACE). Its sound effects and its music play
// softer than in the game: the launcher is only the way in.

constexpr float kEffectsGain = 0.4f, kMusicGain = 0.45f;

struct MenuSong {
    const char* folder;  // in versiones/
    const char* song;    // in it
};
constexpr MenuSong kMenuSongs[] = {
    {"PiX Pang 1.0", "ogg/titulo.ogg"},
    {"PiX Pang 1.6b (2021)", "cd-ogg/6.ogg"},
    {"PiX Pang 1.6c", "cd-ogg/6.ogg"},
    {"PiX Pang 1.6c (16-01-2006)", "cd-ogg/5.ogg"},
    {"PiX Pang 1.6d", "cd-ogg/23.ogg"},
    {"PiX Pang 1.6d (2021)", "cd-ogg/23.ogg"},
    {"PiX Pang 2.1 (BennuGD)", "ogg/4.ogg"},
    {"PiX Pang 2.1 (Fénix)", "cd-ogg/menu.ogg"},
    {"PiX Pang Demo 0.6", "ogg/titulo.ogg"},
    {"PiX Pang Demo 0.6 (Safari)", "ogg/tema2.ogg"},
    {"PiX Pang pre-2.1", "cd-ogg/menu.ogg"},
    {"PiX Super Pang 2.0", "cd-ogg/16.ogg"},
};
constexpr const char* kPortSong = "cd-ogg/menu.ogg";  // 2.0's (Musica(5)); also for 1.5, whose 8.ogg is missing

int song = -1;
std::string song_path;

void play_music() {
    std::string path = kPortSong;
    if (!port_chosen())
        for (const MenuSong& m : kMenuSongs)
            if (versions[chosen].folder == m.folder && file_exists("versiones/" + std::string(m.folder) + "/" + m.song))
                path = "versiones/" + std::string(m.folder) + "/" + m.song;
    if (!settings.music) {
        if (is_playing_song()) fade_music_off(400);
        song_path.clear();
        return;
    }
    if (path == song_path && is_playing_song()) return;  // the same song goes on
    if (song >= 0) unload_song(song);
    song = load_song(path);
    song_path = path;
    if (song >= 0) play_song(song, -1);
}

void next_version() {
    chosen = (chosen + 1) % versions.size();
    settings.version = versions[chosen].folder;
    launcher::save_launcher(settings.version, settings.music);
    play_music();
}

void toggle_music() {
    settings.music = !settings.music;
    launcher::save_launcher(settings.version, settings.music);
    play_music();
}

// Where the game starts: the menus, or a section of its Online screen
// (game/online.hpp: 0 games, 2 replays; the run goes straight there).
enum class Go { Menus, Online, Replays };

void play(Go go) {
    if (!port_chosen()) {
        // The launcher's settings reach the interpreter as options.
        const Version& v = versions[chosen];
        std::vector<std::string> args = {utf8(v.dcb)};
        if (settings.colors16) args.push_back("--colores16");
        if (!settings.full_screen) args.push_back("--window");
        if (start(kInterpreter, args, v.dcb.parent_path())) fx::exit();
        return;
    }
    std::vector<std::string> args;
    if (go == Go::Online) args.push_back("--online=0");
    if (go == Go::Replays) args.push_back("--online=2");
    // Without opciones.dat the choice is not saved anywhere (settings.hpp).
    if (!settings.has_options && !settings.full_screen) args.push_back("--window");
    if (start(kGame, args)) fx::exit();
}

// --- The panels the menu does not have -----------------------------------------------------
// "online" and "replays" in the menu panels' own letters: the white of each
// letter is taken from the titles of "options" and "players", and the blue
// outline is drawn again around the new word, as thick as theirs.

struct Letter {
    int code;            // panel in pixpang.fpg
    int x0, y0, x1, y1;  // the letter's white there (inclusive)
    int baseline;        // the bottom of the letters without a tail
    Point seeds[2];      // inside the white (the second one: the dot of the i)
};

constexpr Letter kO{101, 134, 17, 155, 48, 48, {{143, 17}, {-1, -1}}};
constexpr Letter kN{101, 236, 17, 257, 48, 48, {{250, 17}, {-1, -1}}};
constexpr Letter kI{101, 199, 11, 207, 48, 48, {{199, 18}, {199, 11}}};
constexpr Letter kL{105, 38, 130, 46, 167, 167, {{38, 130}, {-1, -1}}};
constexpr Letter kE{105, 96, 136, 117, 167, 167, {{105, 136}, {-1, -1}}};
constexpr Letter kR{105, 121, 136, 135, 167, 167, {{135, 136}, {-1, -1}}};
constexpr Letter kP{105, 13, 136, 33, 171, 167, {{27, 136}, {-1, -1}}};
constexpr Letter kA{105, 50, 136, 71, 167, 167, {{59, 136}, {-1, -1}}};
constexpr Letter kY{105, 73, 137, 94, 171, 167, {{73, 137}, {-1, -1}}};
constexpr Letter kS{105, 138, 136, 157, 167, 167, {{145, 136}, {-1, -1}}};

bool light(uint32_t argb) { return (argb >> 24) && ((argb >> 16) & 0xff) > 150 && ((argb >> 8) & 0xff) > 150; }

// A word's white: pixels relative to the start of its baseline.
struct Word {
    struct Pixel {
        int x, y;
        uint32_t argb;
    };
    std::vector<Pixel> pixels;
    int width = 0;
};

Word word(std::initializer_list<const Letter*> letters) {
    constexpr int kGap = 3;  // between the letters' white, as in the originals
    Word w;
    for (const Letter* l : letters) {
        const Map* src = graphics().get(0, l->code);
        if (!src) continue;
        std::vector<bool> seen(static_cast<size_t>(l->x1 - l->x0 + 1) * (l->y1 - l->y0 + 1));
        std::vector<Point> stack;
        for (const Point& s : l->seeds)
            if (s.x >= 0) stack.push_back(s);
        while (!stack.empty()) {
            const Point p = stack.back();
            stack.pop_back();
            if (p.x < l->x0 || p.x > l->x1 || p.y < l->y0 || p.y > l->y1) continue;
            const size_t i = static_cast<size_t>(p.y - l->y0) * (l->x1 - l->x0 + 1) + (p.x - l->x0);
            if (seen[i] || !light(src->pixel(p.x, p.y))) continue;
            seen[i] = true;
            w.pixels.push_back({w.width + p.x - l->x0, p.y - l->baseline, src->pixel(p.x, p.y)});
            stack.push_back({p.x + 1, p.y}), stack.push_back({p.x - 1, p.y});
            stack.push_back({p.x, p.y + 1}), stack.push_back({p.x, p.y - 1});
        }
        w.width += l->x1 - l->x0 + 1 + kGap;
    }
    w.width -= kGap;
    return w;
}

uint32_t mix(uint32_t a, uint32_t b) {
    return 0xff000000u | (((a & 0xfefefe) >> 1) + ((b & 0xfefefe) >> 1));
}

// Draws `w` on `dst` with its baseline starting at (x, y): the outline of the
// menu's titles (a pixel of lighter blue, four of blue, one half mixed with
// what is below), then the white.
void draw_word(Map& dst, const Word& w, int x, int y) {
    constexpr int kReach = 6;
    int top = 0, bottom = 0;
    for (const auto& p : w.pixels) top = std::min(top, p.y), bottom = std::max(bottom, p.y);
    const int bw = w.width + 2 * kReach, bh = bottom - top + 1 + 2 * kReach;
    std::vector<bool> white(static_cast<size_t>(bw) * bh);
    for (const auto& p : w.pixels) white[static_cast<size_t>(p.y - top + kReach) * bw + p.x + kReach] = true;
    for (int j = 0; j < bh; ++j)
        for (int i = 0; i < bw; ++i) {
            if (white[static_cast<size_t>(j) * bw + i]) continue;
            int d2 = 1000;
            for (int v = std::max(0, j - kReach); v <= std::min(bh - 1, j + kReach); ++v)
                for (int u = std::max(0, i - kReach); u <= std::min(bw - 1, i + kReach); ++u)
                    if (white[static_cast<size_t>(v) * bw + u])
                        d2 = std::min(d2, (u - i) * (u - i) + (v - j) * (v - j));
            const int dx = x + i - kReach, dy = y + top + j - kReach;
            if (d2 > 36 || dx < 0 || dy < 0 || dx >= dst.width() || dy >= dst.height()) continue;
            const uint32_t under = dst.pixel(dx, dy);
            if (d2 <= 1) dst.set_pixel(dx, dy, 0xff6240ffu);
            else if (d2 <= 25) dst.set_pixel(dx, dy, 0xff3100ffu);
            else if (under >> 24) dst.set_pixel(dx, dy, mix(0xff3100ffu, under));
        }
    for (const auto& p : w.pixels) {
        const int dx = x + p.x, dy = y + p.y;
        if (dx >= 0 && dy >= 0 && dx < dst.width() && dy < dst.height()) dst.set_pixel(dx, dy, p.argb);
    }
}

// Copies `src` scaled by `scale` (nearest pixel) with its top-left corner at (x, y).
void paste(Map& dst, const Map& src, int x, int y, float scale = 1, bool mirror = false) {
    const int w = static_cast<int>(src.width() * scale + 0.5f), h = static_cast<int>(src.height() * scale + 0.5f);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            int sx = std::min(static_cast<int>(i / scale), src.width() - 1);
            const int sy = std::min(static_cast<int>(j / scale), src.height() - 1);
            if (mirror) sx = src.width() - 1 - sx;
            const uint32_t p = src.pixel(sx, sy);
            if ((p >> 24) && x + i >= 0 && x + i < dst.width() && y + j >= 0 && y + j < dst.height())
                dst.set_pixel(x + i, y + j, p);
        }
}

// The title in the top right corner, like "options" or "credits".
void title(Map& panel, const Word& w) { draw_word(panel, w, panel.width() - 14 - w.width, 48); }

// Online: Pix and Pux facing each other, with the Online button's arrows
// between them, over the blue of the game's boxes (905); the menu panels' shape.
int online_panel() {
    const Map* shape = graphics().get(0, 100);
    const Map* box = graphics().get(0, 905);
    const Map* pix = graphics().get(0, 921);
    const Map* pux = graphics().get(0, 922);
    const Map* arrow = graphics().get(0, 517);
    if (!shape || !box || !pix || !pux || !arrow) return 100;
    const int w = shape->width(), h = shape->height();
    auto panel = std::make_unique<Map>(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            panel->set_pixel(x, y, box->pixel(14 + x * (box->width() - 28) / w, 14 + y * (box->height() - 28) / h));
    paste(*panel, *pix, 30, h - pix->height() + 4);
    paste(*panel, *pux, w - 30 - pux->width(), h - pux->height() + 3);
    paste(*panel, *arrow, w / 2 - arrow->width() / 2 - 1, 112);
    paste(*panel, *arrow, w / 2 - arrow->width() / 2 + 1, 142, 1, true);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (!(shape->pixel(x, y) >> 24)) panel->set_pixel(x, y, kTransparent);
    title(*panel, word({&kO, &kN, &kL, &kI, &kN, &kE}));
    panel->mark_dirty();
    return graphics().add_map(std::move(panel));
}

// Replays: the floppy disk panel (106), which the menu had without a title.
int replays_panel() {
    const Map* floppy = graphics().get(0, 106);
    if (!floppy) return 106;
    auto panel = std::make_unique<Map>(floppy->width(), floppy->height());
    paste(*panel, *floppy, 0, 0);
    title(*panel, word({&kR, &kE, &kP, &kL, &kA, &kY, &kS}));
    panel->mark_dirty();
    return graphics().add_map(std::move(panel));
}

// --- Processes -------------------------------------------------------------------------------

// A row of settings, or a link: where it is and what a click does.
struct Row {
    int x0, y, x1;  // the cursor goes left of x0
    std::function<void()> action;
};
std::vector<Row> rows;

// The row under the pointer, -1 if none.
int row_at() {
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const Row& r = rows[i];
        if (mouse.x >= r.x0 - 30 && mouse.x <= r.x1 && mouse.y >= r.y - 18 && mouse.y < r.y + 18)
            return i;
    }
    return -1;
}

// The pointer, as in the game's menus (Ratonera): the arrow as the mouse's
// graphic, and a small invisible probe for the collisions. The arrow keys
// move it and Enter clicks.
struct Pointer : Process {
    bool held = false;
    Task run() override {
        mouse.graph = 517;
        mouse.angle = 110000;
        graph = 517;
        size = 10;
        alpha = 0;
        z = -512;
        for (;;) {
            const bool down = mouse.left || (!editing && (key(_enter) || pad_down));
            clicked = down && !held;
            held = down;
            if (!editing) {
                if (key(_up)) mouse.y -= 10;
                if (key(_down)) mouse.y += 10;
                if (key(_left)) mouse.x -= 10;
                if (key(_right)) mouse.x += 10;
            }
            x = mouse.x - 5;
            y = mouse.y - 15;
            over_menu = row_at() >= 0;
            co_await frame();
        }
    }
};

// A panel of the main menu (Int3_cuadro1...): it turns in, is see-through
// until the pointer is on it, then whole and bigger with the menu's sound.
struct Panel : Process {
    Go go;
    int turn_in;  // frames to wait before turning in
    Panel(Go g, int graph_, int x_, int delay) : go(g), turn_in(delay) {
        graph = graph_;
        x = x_;
        y = kPanelY;
    }
    Task run() override {
        z = -1;
        alpha = 150;
        size_x = 0;
        size_y = kPanelSize;
        for (; turn_in > 0; --turn_in) co_await frame();
        angle = 51000;
        for (size_x = 0; size_x <= kPanelSize; size_x += 2) {
            angle -= 51000 * 2 / kPanelSize;
            co_await frame();
        }
        angle = 0;
        size_x = kPanelSize;
        bool on = false;
        for (;;) {
            // Online play and replays are the port's 2.0's: faint for another version.
            if (go != Go::Menus && !port_chosen()) {
                alpha = 60, size_x = size_y = kPanelSize, on = false;
                co_await frame();
                continue;
            }
            if (alpha < 150) alpha = 150;
            const bool now = !editing && collision<Pointer>();
            if (now) {
                over_menu = true;
                if (!on) play_wav(s_hover, 0);
                alpha = 255;
                size_x = size_y = kPanelSize * 110 / 100;
                if (clicked) {
                    play_wav(s_click, 0);
                    play(go);
                }
            } else if (alpha > 200) {
                alpha -= 2;
                if (size_x > kPanelSize) size_x--;
                if (size_y > kPanelSize) size_y--;
            }
            on = now;
            co_await frame();
        }
    }
};

// The options screen's cursor: the small blue ball next to the row the
// pointer is on (Rows moves it).
int cursor_x = 0, cursor_y = 0, cursor_alpha = 0;
struct Cursor : Process {
    Task run() override {
        graph = 701;
        z = -10;
        for (;;) {
            x = cursor_x, y = cursor_y, alpha = cursor_alpha;
            co_await frame();
        }
    }
};

void toggle_full_screen() {
    settings.full_screen = !settings.full_screen;
    launcher::save_full_screen(settings.full_screen);
}

void toggle_colors16() {
    settings.colors16 = !settings.colors16;
    launcher::save_colors16(settings.colors16);
    set_colors16(settings.colors16);  // the launcher itself shows it at once
}

void start_editing() {
    editing = true;
    typing = settings.nick;
    ascii = 0;
    scan_code = 0;
}

void stop_editing(bool keep) {
    editing = false;
    if (!keep) return;
    std::string nick = typing;
    nick.erase(0, nick.find_first_not_of(' '));
    nick.erase(nick.find_last_not_of(' ') + 1);
    if (nick.empty() || nick == settings.nick) return;
    settings.nick = nick;
    launcher::save_nick(nick);
}

// Moves the cursor, plays the sounds and runs the rows' actions.
struct Rows : Process {
    Task run() override {
        int hovered = -1;
        int blink = 0;
        for (;;) {
            ++blink;
            if (message_frames > 0) --message_frames;
            if (editing) {
                // Typing, like the game's Online screen.
                if (scan_code == _backspace) typing = substr(typing, 0, -2);
                scan_code = 0;
                if (ascii >= 32 && ascii != 127 && static_cast<size_t>(len(typing)) < kNickChars) typing += chr(ascii);
                ascii = 0;
                if (key(_esc)) {
                    while (key(_esc)) co_await frame();
                    stop_editing(false);
                } else if (key(_enter)) {
                    while (key(_enter)) co_await frame();
                    stop_editing(true);
                } else if (clicked) {  // a new click, anywhere
                    stop_editing(true);
                }
                cursor_x = kRowsLeft - 20, cursor_y = kRowsY, cursor_alpha = blink / 15 % 2 ? 255 : 128;
                co_await frame();
                continue;
            }
            const int now = row_at();
            if (now >= 0 && now != hovered) play_wav(s_hover, 0);
            hovered = now;
            if (now >= 0) {
                cursor_x = rows[now].x0 - 20, cursor_y = rows[now].y, cursor_alpha = 255;
                if (clicked) {
                    play_wav(s_click, 0);
                    rows[now].action();
                }
            } else {
                cursor_alpha = 0;
            }
            if (key(_esc)) fx::exit();
            co_await frame();
        }
    }
};

// A ball like the game's (Bola): the same graphics, bounce and split, and
// the same pop. A click on one pops it.
struct Ball : Process {
    int tamano, lao;
    bool falls_in;  // comes in from above, like a new ball in Panic mode
    Ball(int x_, int y_, int tamano_, int lao_, bool falls_in_ = false)
        : tamano(tamano_), lao(lao_), falls_in(falls_in_) {
        x = x_;
        y = y_;
    }
    Task run() override {
        static constexpr int kGraph[] = {0, 701, 702, 703, 704, 705, 711, 713, 715, 716};
        static constexpr int kGravity[] = {0, 100, 120, 140, 160, 180, 160, 180, 200, 220};
        ++balls;
        graph = kGraph[tamano];
        const int grav_org = kGravity[tamano];
        const int ancho = graphic_info(0, graph, g_wide), alto = graphic_info(0, graph, g_height);
        int grav = 0, asdrugol = 0;
        z = 10;
        if (falls_in) {
            for (y = -alto; y < alto / 2; ++y) co_await frame();
        }
        for (;;) {
            if (clicked && !over_menu && collision<Pointer>()) break;
            if (lao == 0) x += 3;
            if (lao == 1) x -= 3;
            if (x >= 800 - 18 - ancho / 2) x = 800 - 18 - ancho / 2, lao = 1;
            if (x <= ancho / 2 + 18) x = ancho / 2 + 18, lao = 0;
            if (asdrugol < 10) asdrugol++;
            if (y > kFloor - alto / 2 && asdrugol == 10) {
                asdrugol = 0;
                grav = grav_org;
            }
            grav -= 5;
            y -= 3 + grav / 20;
            co_await frame();
        }
        if (tamano != 1 && tamano != 6) {
            spawn<Ball>(x - ancho / 4, y, tamano - 1, 1);
            spawn<Ball>(x + ancho / 4, y, tamano - 1, 0);
        } else {
            size = 0;
        }
        for (graph = 706; graph <= 710; graph++) co_await frame(200);
        play_wav(s_pop, 0);
        --balls;
    }
};

// New balls when all of them were popped.
struct Balls : Process {
    Task run() override {
        spawn<Ball>(250, 160, 3, 0);
        spawn<Ball>(560, 120, 8, 1);
        int wait = 0;
        for (;;) {
            if (balls == 0 && ++wait > 180) {
                wait = 0;
                const bool green = rand(0, 1) == 1;
                spawn<Ball>(rand(150, 650), 0, green ? rand(7, 8) : rand(3, 4), rand(0, 1), true);
            }
            co_await frame();
        }
    }
};

// A graphic that only stays there (the game's Grafico).
struct Graphic : Process {
    Graphic(int x_, int y_, int graph_, int z_) {
        x = x_;
        y = y_;
        graph = graph_;
        z = z_;
    }
    Task run() override {
        for (;;) co_await frame();
    }
};

// The gamepad (any SDL knows the buttons of): the D-pad or the left stick jumps
// between the panels, the rows and the links, taking the pointer there, so
// the rest works as with the mouse; A or Start clicks, B leaves the nickname
// being typed. It goes before the pointer in each frame.
struct Pad : Process {
    SDL_Gamepad* pad = nullptr;
    int item = -1;            // the one it is on (items()), -1 until it moves
    int held = 0, wait = 0;   // a direction kept: it repeats
    bool was_b = false;

    // Where the pointer goes for each: the panels, the rows, the links. The
    // panels and the PiXJuegos logo look for the pointer's probe (5 px left
    // and 15 px up of it), the rows for the pointer itself.
    struct Item {
        int x, y, line;  // `line`: up and down go to another one
    };
    static std::vector<Item> items() {
        std::vector<Item> out = {{155 + 5, kPanelY + 15, 0}, {400 + 5, kPanelY + 15, 0}, {645 + 5, kPanelY + 15, 0}};
        int line = 1;
        for (const Row& r : rows) {
            if (r.y >= 520) continue;
            out.push_back({r.x0 - 10, r.y, line++});
        }
        for (const Row& r : rows)
            if (r.y >= 520) out.push_back({r.x0 - 10, r.y, line});
        out.push_back({548 + 5, 558 + 15, line});
        return out;
    }

    void move(int dx, int dy) {
        const std::vector<Item> all = items();
        if (item < 0 || item >= static_cast<int>(all.size())) {
            item = 0;
        } else if (dy) {
            // The nearest one on the next line up or down.
            const int want = all[item].line + dy;
            int best = -1;
            for (int i = 0; i < static_cast<int>(all.size()); ++i)
                if (all[i].line == want && (best < 0 || std::abs(all[i].x - all[item].x) < std::abs(all[best].x - all[item].x)))
                    best = i;
            if (best >= 0) item = best;
        } else if (dx) {
            const int next = item + dx;
            if (next >= 0 && next < static_cast<int>(all.size()) && all[next].line == all[item].line) item = next;
        }
        mouse.x = all[item].x, mouse.y = all[item].y;
    }

    Task run() override {
        for (;;) {
            if (pad && !SDL_GamepadConnected(pad)) SDL_CloseGamepad(pad), pad = nullptr;
            if (!pad) {
                int count = 0;
                if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
                    if (count > 0) pad = SDL_OpenGamepad(ids[0]);
                    SDL_free(ids);
                }
            }
            pad_down = false;
            if (pad) {
                constexpr int kDead = 16000;
                const int sx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX), sy = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
                const int dx = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) || sx < -kDead   ? -1
                             : SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || sx > kDead ? 1 : 0;
                const int dy = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP) || sy < -kDead    ? -1
                             : SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) || sy > kDead ? 1 : 0;
                const int dir = dy ? 2 + dy : dx ? 6 + dx : 0;  // one direction at a time, up and down first
                if (dir && !editing) {
                    // At once, then again after a moment, then steadily.
                    if (dir != held) held = dir, wait = 0, move(dy ? 0 : dx, dy);
                    else if (++wait >= 24 && wait % 8 == 0) move(dy ? 0 : dx, dy);
                } else {
                    held = 0;
                }
                pad_down = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH) ||
                           SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START);
                const bool b = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST);
                if (b && !was_b && editing) stop_editing(false);
                was_b = b;
            }
            co_await frame();
        }
    }
};

// --- A glance at the game server ----------------------------------------------------------
// Under the online panel, a line at a time: the games open and being played
// right now, then who is first in each ranked mode, with their flag. It asks
// the server again every half minute; while the server does not answer,
// nothing shows.

struct GlanceLine {
    std::string before, country, after;  // text, a flag, text
};
std::vector<GlanceLine> glance;

// A flag as a graphic of file 0 (once per country).
int flag_graph(const std::string& country) {
    static std::map<std::string, int> graphs;
    if (const auto it = graphs.find(country); it != graphs.end()) return it->second;
    int& graph = graphs[country];
    if (const Map* f = flags::get(country)) {
        auto copy = std::make_unique<Map>(f->width(), f->height());
        for (int y = 0; y < f->height(); ++y)
            for (int x = 0; x < f->width(); ++x) copy->set_pixel(x, y, f->pixel(x, y));
        copy->mark_dirty();
        graph = graphics().add_map(std::move(copy));
    }
    return graph;
}

struct Glance : Process {
    Task run() override {
        constexpr int kLineY = 272;  // between the panels and the rows
        constexpr int kEvery = 30 * 60, kShowFor = 4 * 60, kGap = 6;
        int texts[2] = {0, 0};
        int shown = 0, ask_at = 0, step = 0;
        std::vector<GlanceLine> found;  // the round of answers on its way
        const int flag = spawn<Graphic>(0, kLineY, 0, -3);
        for (int t = 0;; ++t) {
            // The questions, one after the other: the games, then each mode's ranking.
            if (t >= ask_at && step == 0) {
                found.clear();
                net::refresh_games(settings.server);
                step = 1;
            }
            if (step == 1 && net::games_status() != net::ListStatus::Loading && net::games_status() != net::ListStatus::Idle) {
                if (net::games_status() == net::ListStatus::Ready) {
                    int open = 0, playing = 0;
                    for (const net::Game& g : net::games()) (g.playing ? playing : open)++;
                    found.push_back({fill_in(words->games, itoa(open), itoa(playing)), {}, {}});
                    step = 2;
                    ranking::refresh(settings.server, 1);
                } else {
                    step = 5;  // no server: nothing to show
                }
            }
            if (step >= 2 && step <= 4 && ranking::mode() == step - 1 && ranking::status() != ranking::Status::Idle) {
                const auto& top = ranking::entries();
                if (ranking::status() == ranking::Status::Ready && !top.empty())
                    found.push_back({game_words.modes[step - 2] + ":  ", top[0].country, top[0].nick + "  " + itoa(top[0].points)});
                if (++step <= 4) ranking::refresh(settings.server, step - 1);
            }
            if (step == 5) {
                glance = found;
                step = 0, ask_at = t + kEvery;
                shown = 0;
            }

            // The line shown now, centred under the online panel.
            for (int& id : texts)
                if (id) delete_text(id), id = 0;
            Process* fp = find(flag);
            if (fp) fp->graph = 0;
            if (!glance.empty()) {
                const GlanceLine& l = glance[static_cast<size_t>(t / kShowFor + shown) % glance.size()];
                const int fg = l.country.empty() ? 0 : flag_graph(l.country);
                const int fw = fg ? graphic_info(0, fg, g_wide) + 2 * kGap : 0;
                const int wb = text_width(fnt3, l.before), wa = text_width(fnt3, l.after);
                const int x0 = 400 - (wb + fw + wa) / 2;
                texts[0] = write(fnt3, x0, kLineY, 3, l.before);
                if (fg && fp) fp->graph = fg, fp->x = x0 + wb + fw / 2;
                if (!l.after.empty()) texts[1] = write(fnt3, x0 + wb + fw, kLineY, 3, l.after);
            }
            co_await frame();
        }
    }
};


// The PiXJuegos logo in the stone bar: a link to their website.
struct PixJuegos : Process {
    Task run() override {
        graph = pixjuegos;
        x = 548;
        y = 558;
        z = -5;
        size = 40;
        bool on = false;
        for (;;) {
            const bool now = !editing && collision<Pointer>();
            if (now && !on) play_wav(s_hover, 0);
            on = now;
            size = on ? 44 : 40;
            if (on) over_menu = true;
            if (on && clicked) {
                play_wav(s_click, 0);
                SDL_OpenURL("https://www.pixjuegos.com");
            }
            co_await frame();
        }
    }
};

void boot() {
    settings = launcher::load_settings();
    find_versions();
    set_colors16(settings.colors16);
    words = &words_for(settings.language);
    game_words = launcher::game_words(settings.language.empty() ? std::string(words->lng) : settings.language);

    load_fpg("fpg/pixpang.fpg");  // file 0, like the game
    // creditos.fnt first: its palette colours the other fonts, as in the game.
    load_fnt("fnt/creditos.fnt");
    fnt1 = load_fnt("fnt/textos.fnt");
    fnt3 = load_fnt("fnt/textos2.fnt");
    s_hover = load_wav("wav/s009.wav");
    s_click = load_wav("wav/s007.wav");
    s_pop = load_wav("wav/s002.wav");
    logo = load_png("cosas/titulo.png");
    pixjuegos = load_png("cosas/pixlogo2.png");
    set_title("PiX Pang");
    set_icon(0, 921);
    set_fps(60, 9);  // the game's: its balls and panels move per frame (Fénix's default is 25)
    // The whole screen every frame, not Fénix's zones: a text's box there stops
    // short of the bottom of its letters when none of them reaches the top of
    // the line (its accents are lower), and a ball crossing it left them cut.
    restore_type = 1;
    dump_type = 1;
    audio::set_gains(kEffectsGain, kMusicGain);
    play_music();

    // A level in progress: one of the game's photos in the wooden frame, and
    // the stone bar with Pix and Pux, where the game has them (Fondos_panic,
    // Escenario). The photo goes over black, half see-through.
    int photo = rand(1, 61);
    if (!file_exists("fondos/" + itoa(photo) + ".jpg")) photo = 1;
    xput(0, load_image("fondos/" + itoa(photo) + ".jpg"), 400, 260, 0, 100, B_ALPHA | (kPhotoAlpha << 8), 0);
    xput(0, 2, 400, 300, 0, 100, 0, 0);
    xput(0, 7, 400, 559, 0, 100, 0, 0);

    spawn<Pad>();  // before the pointer: it can click in the same frame
    spawn<Pointer>();
    spawn<Graphic>(400, 70, logo, -2);
    spawn<Graphic>(50, 550, 921, -3);
    spawn<Graphic>(751, 547, 922, -3);
    spawn<Panel>(Go::Menus, 100, 155, 0);
    spawn<Panel>(Go::Online, online_panel(), 400, 6);
    spawn<Panel>(Go::Replays, replays_panel(), 645, 12);
    spawn<PixJuegos>();
    spawn<Balls>();
    spawn<Cursor>();

    // The settings, like the rows of the game's options screen.
    const auto yes_no = [](const bool& on) { return [&on] { return on ? game_words.yes : game_words.no; }; };
    write_value(fnt1, kRowsLeft, kRowsY, 3, [] {
        return words->nick + (editing ? typing + (SDL_GetTicks() / 250 % 2 ? "_" : "") : settings.nick);
    });
    write(fnt1, kRowsLeft, kRowsY + kRowStep, 3, game_words.full_screen);
    write_value(fnt1, kRowsRight, kRowsY + kRowStep, 5, yes_no(settings.full_screen));
    write(fnt1, kRowsLeft, kRowsY + 2 * kRowStep, 3, words->colors16);
    write_value(fnt1, kRowsRight, kRowsY + 2 * kRowStep, 5, yes_no(settings.colors16));
    rows.push_back({kRowsLeft, kRowsY, kRowsRight, start_editing});
    rows.push_back({kRowsLeft, kRowsY + kRowStep, kRowsRight, toggle_full_screen});
    rows.push_back({kRowsLeft, kRowsY + 2 * kRowStep, kRowsRight, toggle_colors16});
    write(fnt1, kRowsLeft, kRowsY + 3 * kRowStep, 3, game_words.music);
    write_value(fnt1, kRowsRight, kRowsY + 3 * kRowStep, 5, yes_no(settings.music));
    rows.push_back({kRowsLeft, kRowsY + 3 * kRowStep, kRowsRight, toggle_music});
    // Which PiX Pang: a click goes on to the next one.
    write(fnt1, kRowsLeft, kRowsY + 4 * kRowStep, 3, words->version);
    write_value(fnt1, kRowsRight, kRowsY + 4 * kRowStep, 5, [] { return versions[chosen].shown; });
    if (versions.size() > 1) rows.push_back({kRowsLeft, kRowsY + 4 * kRowStep, kRowsRight, next_version});
    write_value(fnt1, 400, kRowsY + 5 * kRowStep + 5, 4, [] { return message_frames > 0 ? message : std::string(); });

    // The stone bar: the links.
    write(fnt1, 255, 558, 4, "pix.toms3.cc");
    rows.push_back({151, 558, 359, [] { SDL_OpenURL("https://pix.toms3.cc"); }});
    spawn<Rows>();
    spawn<Glance>();
}

}  // namespace

int main(int argc, char** args) {
    RunOptions opts;
    opts.title = "PiX Pang";
    opts.data_marker = "fpg/pixpang.fpg";
    return run(argc, args, opts, boot);
}
