// Fénix's system functions for the interpreter (see sysprocs.hpp). Each one is
// what i_func.c does, with the runtime's own function doing the work; strings
// come in and go out as ids (Latin-1 text) and reach the runtime as UTF-8.
#include "fxi/sysprocs.hpp"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/fenix.hpp"
#include "fxi/vm.hpp"

namespace fxi {
namespace {

// fxi 0.84's table (the same in PiX Pang 1.0, 1.5 and 2.0's interpreters) and
// 0.83's (the 2003 demos'): the same functions, numbered differently.
struct Entry {
    int code;
    const char* name;
    const char* params;
};
constexpr Entry kTable084[] = {
#include "fxi/sysprocs084.inc"
};
constexpr Entry kTable083[] = {
#include "fxi/sysprocs083.inc"
};

constexpr int kFirstInstance = 65537;
bool g_force_window = false;

void set_mode(int w, int h, int depth) {
    if (g_force_window) fx::full_screen = false;
    if (h) fx::set_mode(w, h, depth);
    else fx::set_mode(w);  // the m800x600 kind
}

const std::string& text(Vm& vm, int32_t id) { return vm.strings.get(id); }
std::string utf8(Vm& vm, int32_t id) { return to_utf8(vm.strings.get(id)); }
int32_t new_string(Vm& vm, std::string latin1) { return vm.strings.make_used(std::move(latin1)); }

// string_substr() of 0.83b.
std::string substr(const std::string& s, int first, int last) {
    const int len = static_cast<int>(s.size());
    if (first < 0) first = len + first;
    if (last < 0) last = len + last;
    if (first < 0) first = 0;
    if (last < 0) return {};
    if (first > len) first = len;
    if (last > len) last = len;
    if (first > last) std::swap(first, last);
    return s.substr(static_cast<size_t>(first), static_cast<size_t>(last - first + 1));
}

const std::unordered_map<std::string, SysFunc>& handlers() {
    static const std::unordered_map<std::string, SysFunc> h = {
        // --- Maths and processes ---
        {"SAY(S)", [](Vm& vm, Instance&, int32_t* a) { fx::say(utf8(vm, a[0])); return 0; }},
        {"RAND(II)", [](Vm&, Instance&, int32_t* a) { return fx::rand(a[0], a[1]); }},
        {"RAND_SEED(I)", [](Vm&, Instance&, int32_t* a) { fx::rand_seed(static_cast<unsigned>(a[0])); return 1; }},
        {"FGET_ANGLE(IIII)", [](Vm&, Instance&, int32_t* a) { return fx::fget_angle(a[0], a[1], a[2], a[3]); }},
        {"FGET_DIST(IIII)", [](Vm&, Instance&, int32_t* a) { return fx::fget_dist(a[0], a[1], a[2], a[3]); }},
        {"ADVANCE(I)", [](Vm&, Instance&, int32_t* a) { fx::advance(a[0]); return 1; }},
        {"GET_ANGLE(I)", [](Vm&, Instance&, int32_t* a) { return fx::get_angle(a[0]); }},
        {"GET_DIST(I)", [](Vm&, Instance&, int32_t* a) { return fx::get_dist(a[0]); }},
        {"GET_DISTX(II)", [](Vm&, Instance&, int32_t* a) { return fx::get_distx(a[0], a[1]); }},
        {"GET_DISTY(II)", [](Vm&, Instance&, int32_t* a) { return fx::get_disty(a[0], a[1]); }},
        {"GET_ID(I)",
         [](Vm& vm, Instance& self, int32_t* a) {
             if (a[0] <= 0 || static_cast<size_t>(a[0]) >= vm.dcb().procs.size()) return 0;
             return self.next_of(vm.type_of(a[0]));
         }},
        {"COLLISION(I)",
         [](Vm& vm, Instance& self, int32_t* a) {
             if (a[0] >= kFirstInstance) return self.collision_with(a[0]);
             if (a[0] <= 0 || static_cast<size_t>(a[0]) >= vm.dcb().procs.size()) return 0;
             return self.collision_with(vm.type_of(a[0]));
         }},
        // Not the fx::signal() of the translated game: the process that killed
        // itself stops at the end of the statement (vm.cpp), not right away.
        {"SIGNAL(II)",
         [](Vm& vm, Instance&, int32_t* a) {
             if (!a[0]) return 0;
             if (vm.instance(a[0])) fx::scheduler().signal(a[0], a[1]);
             else if (a[0] < kFirstInstance && static_cast<size_t>(a[0]) < vm.dcb().procs.size())
                 fx::scheduler().signal_type(vm.type_of(a[0]), a[1]);
             return 1;
         }},
        {"LET_ME_ALONE()", [](Vm&, Instance& self, int32_t*) { self.alone(); return 1; }},
        {"EXISTS(I)",
         [](Vm& vm, Instance&, int32_t* a) {
             if (!a[0]) return 0;
             if (a[0] >= kFirstInstance) return fx::exists(a[0]) ? 1 : 0;
             if (static_cast<size_t>(a[0]) >= vm.dcb().procs.size()) return 0;
             return fx::scheduler().any_of_type(vm.type_of(a[0])) ? 1 : 0;
         }},
        {"EXIT(SI)", [](Vm& vm, Instance&, int32_t* a) { fx::exit(utf8(vm, a[0]), a[1]); return 0; }},
        {"EXIT(S)", [](Vm& vm, Instance&, int32_t* a) { fx::exit(utf8(vm, a[0]), 0); return 0; }},
        {"EXIT()", [](Vm&, Instance&, int32_t*) { fx::exit(0, 0); return 0; }},

        // --- Input ---
        {"KEY(I)", [](Vm&, Instance&, int32_t* a) { return fx::key(a[0]) ? 1 : 0; }},
        {"GET_JOY_BUTTON(I)", [](Vm&, Instance&, int32_t* a) { return fx::get_joy_button(a[0]) ? 1 : 0; }},
        {"GET_JOY_POSITION(I)", [](Vm&, Instance&, int32_t* a) { return fx::get_joy_position(a[0]); }},
        {"SELECT_JOY(I)", [](Vm&, Instance&, int32_t* a) { fx::select_joy(a[0]); return 1; }},

        // --- Screen and graphics ---
        {"SET_MODE(I)", [](Vm&, Instance&, int32_t* a) { set_mode(a[0], 0, 0); return 1; }},
        {"SET_MODE(III)", [](Vm&, Instance&, int32_t* a) { set_mode(a[0], a[1], a[2]); return 1; }},
        {"SET_FPS(II)", [](Vm&, Instance&, int32_t* a) { fx::set_fps(a[0], a[1]); return 1; }},
        {"SET_TITLE(S)", [](Vm& vm, Instance&, int32_t* a) { fx::set_title(utf8(vm, a[0])); return 1; }},
        {"SET_ICON(II)", [](Vm&, Instance&, int32_t* a) { fx::set_icon(a[0], a[1]); return 1; }},
        {"LOAD_FPG(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::load_fpg(utf8(vm, a[0])); }},
        {"UNLOAD_FPG(I)", [](Vm&, Instance&, int32_t* a) { fx::unload_fpg(a[0]); return 1; }},
        {"UNLOAD_MAP(II)", [](Vm&, Instance&, int32_t* a) { fx::unload_map(a[0], a[1]); return 1; }},
        {"LOAD_PNG(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::load_png(utf8(vm, a[0])); }},
        {"LOAD_IMAGE(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::load_image(utf8(vm, a[0])); }},
        {"LOAD_MAP(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::load_map(utf8(vm, a[0])); }},
        {"FADE(IIII)", [](Vm&, Instance&, int32_t* a) { fx::fade(a[0], a[1], a[2], a[3]); return 1; }},
        {"FADE_ON()", [](Vm&, Instance&, int32_t*) { fx::fade(100, 100, 100, 16); return 1; }},
        {"NEW_MAP(III)", [](Vm&, Instance&, int32_t* a) { return fx::new_map(a[0], a[1], a[2]); }},
        {"GRAPHIC_INFO(III)", [](Vm&, Instance&, int32_t* a) { return fx::graphic_info(a[0], a[1], a[2]); }},
        {"MAP_GET_PIXEL(IIII)", [](Vm&, Instance&, int32_t* a) { return fx::map_get_pixel(a[0], a[1], a[2], a[3]); }},
        {"MAP_BLOCK_COPY(IIIIIIIIII)",
         [](Vm&, Instance&, int32_t* a) {
             fx::map_block_copy(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]);
             return 1;
         }},
        {"DEFINE_REGION(IIIII)",
         [](Vm&, Instance&, int32_t* a) {
             fx::define_region(a[0], a[1], a[2], a[3], a[4]);
             return 1;
         }},
        {"PUT_SCREEN(II)", [](Vm&, Instance&, int32_t* a) { fx::put_screen(a[0], a[1]); return 1; }},
        {"CLEAR_SCREEN()", [](Vm&, Instance&, int32_t*) { fx::clear_screen(); return 1; }},
        {"GET_SCREEN()", [](Vm&, Instance&, int32_t*) { return fx::get_screen(); }},
        {"SAVE_PNG(IIS)", [](Vm& vm, Instance&, int32_t* a) { return fx::save_png(a[0], a[1], utf8(vm, a[2])) ? 1 : 0; }},
        {"DRAWING_MAP(II)", [](Vm&, Instance&, int32_t* a) { fx::drawing_map(a[0], a[1]); return 1; }},
        {"DRAWING_COLOR(I)", [](Vm&, Instance&, int32_t* a) { fx::drawing_color(a[0]); return 1; }},
        {"DRAW_FCIRCLE(III)", [](Vm&, Instance&, int32_t* a) { fx::draw_fcircle(a[0], a[1], a[2]); return 1; }},
        {"START_SCROLL(IIIIII)",
         [](Vm&, Instance&, int32_t* a) {
             fx::start_scroll(a[0], a[1], a[2], a[3], a[4], a[5]);
             return 1;
         }},
        {"STOP_SCROLL(I)", [](Vm&, Instance&, int32_t* a) { fx::stop_scroll(a[0]); return 1; }},

        // --- Texts ---
        {"LOAD_FNT(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::load_fnt(utf8(vm, a[0])); }},
        {"WRITE(IIIIS)", [](Vm& vm, Instance&, int32_t* a) { return fx::write(a[0], a[1], a[2], a[3], utf8(vm, a[4])); }},
        // The variable is read again every frame, wherever it is.
        {"WRITE_INT(IIIIP)",
         [](Vm&, Instance&, int32_t* a) {
             const uint32_t at = static_cast<uint32_t>(a[4]);
             return fx::write_value(a[0], a[1], a[2], a[3], [at] { return std::to_string(vm().read32(at)); });
         }},
        {"WRITE_STRING(IIIIP)",
         [](Vm&, Instance&, int32_t* a) {
             const uint32_t at = static_cast<uint32_t>(a[4]);
             return fx::write_value(a[0], a[1], a[2], a[3], [at] { return to_utf8(vm().string_at(at)); });
         }},
        {"DELETE_TEXT(I)", [](Vm&, Instance&, int32_t* a) { fx::delete_text(a[0]); return 1; }},
        {"WRITE_IN_MAP(ISI)", [](Vm& vm, Instance&, int32_t* a) { return fx::write_in_map(a[0], utf8(vm, a[1]), a[2]); }},
        {"TEXT_WIDTH(IS)", [](Vm& vm, Instance&, int32_t* a) { return fx::text_width(a[0], utf8(vm, a[1])); }},
        {"SET_TEXT_COLOR(I)", [](Vm&, Instance&, int32_t* a) { fx::set_text_color(a[0]); return 1; }},

        // --- Strings ---
        {"LEN(S)", [](Vm& vm, Instance&, int32_t* a) { return static_cast<int32_t>(text(vm, a[0]).size()); }},
        // A count, not the last position (fxi_substr(): 0 means to the end).
        {"SUBSTR(SII)",
         [](Vm& vm, Instance&, int32_t* a) {
             const int last = a[2] > 0 ? a[1] + a[2] - 1 : a[2] < 0 ? a[2] : -1;
             return new_string(vm, substr(text(vm, a[0]), a[1], last));
         }},
        {"ITOA(I)", [](Vm& vm, Instance&, int32_t* a) { return new_string(vm, std::to_string(a[0])); }},
        {"ATOI(S)", [](Vm& vm, Instance&, int32_t* a) { return std::atoi(text(vm, a[0]).c_str()); }},
        {"CHR(I)",
         [](Vm& vm, Instance&, int32_t* a) {
             const char c = static_cast<char>(a[0]);
             return new_string(vm, c ? std::string(1, c) : std::string());
         }},

        // --- Time ---
        {"TIME()", [](Vm&, Instance&, int32_t*) { return fx::time(); }},
        {"FTIME(SI)", [](Vm& vm, Instance&, int32_t* a) { return new_string(vm, to_latin1(fx::ftime(utf8(vm, a[0]), a[1]))); }},

        // --- Files ---
        {"SAVE(SV++)",
         [](Vm& vm, Instance&, int32_t* a) {
             const std::vector<uint8_t> data = vm.save_bytes(static_cast<uint32_t>(a[1]), static_cast<uint32_t>(a[2]), a[3]);
             return fx::write_file(fx::resolve(utf8(vm, a[0])), data.data(), data.size()) ? 1 : 0;
         }},
        {"LOAD(SV++)",
         [](Vm& vm, Instance&, int32_t* a) {
             const auto data = fx::read_file(fx::resolve(utf8(vm, a[0])));
             if (!data) return 0;
             vm.load_bytes(static_cast<uint32_t>(a[1]), static_cast<uint32_t>(a[2]), a[3], *data);
             return 1;
         }},
        {"FOPEN(SI)", [](Vm& vm, Instance&, int32_t* a) { return fx::fopen(utf8(vm, a[0]), a[1]); }},
        {"FCLOSE(I)", [](Vm&, Instance&, int32_t* a) { fx::fclose(a[0]); return 1; }},
        {"FWRITE(IV++)",
         [](Vm& vm, Instance&, int32_t* a) {
             const std::vector<uint8_t> data = vm.save_bytes(static_cast<uint32_t>(a[1]), static_cast<uint32_t>(a[2]), a[3]);
             return static_cast<int32_t>(fx::fwrite(a[0], data.data(), data.size()));
         }},
        {"FGETS(I)", [](Vm& vm, Instance&, int32_t* a) { return new_string(vm, to_latin1(fx::fgets(a[0]))); }},
        {"FILE_EXISTS(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::file_exists(utf8(vm, a[0])) ? 1 : 0; }},
        {"MKDIR(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::mkdir(utf8(vm, a[0])) ? 1 : 0; }},
        {"GLOB(S)", [](Vm& vm, Instance&, int32_t* a) { return new_string(vm, to_latin1(fx::glob(utf8(vm, a[0])))); }},

        // --- Sound ---
        {"LOAD_SONG(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::load_song(utf8(vm, a[0])); }},
        {"PLAY_SONG(II)", [](Vm&, Instance&, int32_t* a) { fx::play_song(a[0], a[1]); return 1; }},
        {"UNLOAD_SONG(I)", [](Vm&, Instance&, int32_t* a) { fx::unload_song(a[0]); return 1; }},
        {"STOP_SONG()", [](Vm&, Instance&, int32_t*) { fx::stop_song(); return 1; }},
        {"IS_PLAYING_SONG()", [](Vm&, Instance&, int32_t*) { return fx::is_playing_song() ? 1 : 0; }},
        {"FADE_MUSIC_OFF(I)", [](Vm&, Instance&, int32_t* a) { fx::fade_music_off(a[0]); return 1; }},
        {"LOAD_WAV(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::load_wav(utf8(vm, a[0])); }},
        {"PLAY_WAV(II)", [](Vm&, Instance&, int32_t* a) { return fx::play_wav(a[0], a[1]); }},
        {"SET_PANNING(III)", [](Vm&, Instance&, int32_t* a) { fx::set_panning(a[0], a[1], a[2]); return 1; }},
        {"PLAY_CD(II)", [](Vm&, Instance&, int32_t* a) { fx::play_cd(a[0], a[1]); return 1; }},
        {"STOP_CD()", [](Vm&, Instance&, int32_t*) { fx::stop_cd(); return 1; }},
        {"IS_PLAYING_CD()", [](Vm&, Instance&, int32_t*) { return fx::is_playing_cd() ? 1 : 0; }},
    };
    return h;
}

std::vector<SysProc>& table() {
    static std::vector<SysProc> t;
    return t;
}

std::unordered_map<int, size_t>& by_code() {
    static std::unordered_map<int, size_t> m;
    return m;
}

void add(int code, const char* name, const char* params) {
    const std::string key = std::string(name) + "(" + params + ")";
    auto it = handlers().find(key);
    table().push_back({code, name, params, static_cast<int>(std::char_traits<char>::length(params)),
                       it != handlers().end() ? it->second : nullptr});
    by_code().emplace(code, table().size() - 1);  // the first of a code wins, as in sysproc_get()
}

}  // namespace

void setup_sysprocs(const Vm& vm) {
    table().clear();
    by_code().clear();
    table().reserve(std::size(kTable084) + 8);
    if (vm.dcb().version < 0x0100)
        for (const Entry& e : kTable083) add(e.code, e.name, e.params);
    else
        for (const Entry& e : kTable084) add(e.code, e.name, e.params);
    // Libraries take the codes after the interpreter's own, in import order.
    int next = 0x19f;
    for (uint32_t lib : vm.dcb().imports) {
        std::string name = lib < vm.dcb().strings.size() ? vm.dcb().strings[lib] : "";
        for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (name.find("image") != std::string::npos) add(next++, "LOAD_IMAGE", "S");
    }
}

void force_window(bool on) { g_force_window = on; }

const SysProc* sysproc(int code) {
    auto it = by_code().find(code);
    return it != by_code().end() ? &table()[it->second] : nullptr;
}

int32_t call(const SysProc& f, Vm& vm, Instance& self, int32_t* args) {
    if (!f.fn) throw std::runtime_error(std::string("Función del sistema no disponible: ") + f.name + "(" + f.params + ")");
    // FXI_TRACE=1 in the environment: every call on stderr, for debugging.
    static const bool trace = SDL_getenv("FXI_TRACE") != nullptr;
    if (trace) {
        std::string line = vm.dcb().procs[static_cast<size_t>(self.proc())].name + ": " + f.name + "(";
        for (int k = 0; f.params[k]; ++k)
            line += (k ? ", " : "") + (f.params[k] == 'S' ? "\"" + utf8(vm, args[k]) + "\"" : std::to_string(args[k]));
        std::fprintf(stderr, "%s)\n", line.c_str());
    }
    const int32_t r = f.fn(vm, self, args);
    for (int k = 0; f.params[k]; ++k)
        if (f.params[k] == 'S') vm.strings.discard(args[k]);
    return r;
}

}  // namespace fxi
