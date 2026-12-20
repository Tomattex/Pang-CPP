// Fénix's system functions for the interpreter (see sysprocs.hpp). Each one is
// what i_func.c does, with the runtime's own function doing the work; strings
// come in and go out as ids (Latin-1 text) and reach the runtime as UTF-8.
#include "fxi/sysprocs.hpp"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <filesystem>
#include <map>
#include <regex>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/fenix.hpp"
#include "engine/files.hpp"
#include "engine/graphics.hpp"
#include "engine/input.hpp"
#include "engine/socket.hpp"
#include "fxi/vm.hpp"

namespace fxi {
namespace {

// fxi 0.84's table (the same in PiX Pang 1.0, 1.5 and 2.0's interpreters),
// 0.83's (the 2003 demos') and 0.93's (2.1's): the same functions, numbered
// differently, and some more in 0.93. BennuGD's programs bring their own list
// with the names (Dcb::sysprocs).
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
constexpr Entry kTable093[] = {
#include "fxi/sysprocs093.inc"
};

constexpr int kFirstInstance = 65537;
bool g_force_window = false;

void set_mode(Vm& vm, int w, int h, int depth) {
    if (g_force_window) fx::full_screen = false;
    // BennuGD draws in 32 bits when asked (2.1), otherwise in 16 like Fénix
    // (the GitHub pre-2.1): its graphics depend on it, so it is set first.
    if (vm.dcb().version >= 0x0700) {
        fx::set_true_color(depth == 32);
        if (depth == 32) fx::set_colors16(false);
    }
    if (h) fx::set_mode(w, h, depth);
    else fx::set_mode(w);  // the m800x600 kind
}

const std::string& text(Vm& vm, int32_t id) { return vm.strings.get(id); }
std::string utf8(Vm& vm, int32_t id) { return to_utf8(vm.strings.get(id)); }
int32_t new_string(Vm& vm, std::string latin1) { return vm.strings.make_used(std::move(latin1)); }

// --- net.dll ----------------------------------------------------------------------------
// 2.1's LAN game (from the command line: "servidor", or the server's address).
// net.dll is SDL_net 1.2 for Fénix; 2.1 uses its UDP part, and reads and writes
// its packets (SDL_net's UDPpacket) in place through pointers, so they live in
// the interpreter's heap with that layout: channel, data, len, maxlen, status,
// then the address (host and port in network byte order).
namespace net {

constexpr uint32_t kChannel = 0, kData = 4, kLen = 8, kMaxLen = 12, kStatus = 16, kHost = 20, kPort = 24, kSize = 28;
constexpr int kMaxChannels = 32;  // SDLNET_MAX_UDPCHANNELS

struct State {
    std::map<int, fx::sock::Handle> sockets;                                   // by the program's number
    std::map<std::pair<int, int>, std::vector<fx::sock::UdpAddress>> channels;  // (socket, channel)
    std::map<int, uint32_t> packets;                                           // UDPpacket addresses
};
State& state() {
    static State s;
    return s;
}

uint32_t packet(int n) {
    const auto it = state().packets.find(n);
    return it == state().packets.end() ? 0 : it->second;
}

void free_packet(Vm& vm, int n) {
    if (const uint32_t p = packet(n)) {
        vm.heap_free(static_cast<uint32_t>(vm.read32(p + kData)));
        vm.heap_free(p);
        state().packets.erase(n);
    }
}

void close(int sock) {
    if (const auto it = state().sockets.find(sock); it != state().sockets.end()) {
        fx::sock::close(it->second);
        state().sockets.erase(it);
    }
    std::erase_if(state().channels, [sock](const auto& c) { return c.first.first == sock; });
}

int32_t send(Vm& vm, int sock, int channel, int n) {
    const auto s = state().sockets.find(sock);
    const uint32_t p = packet(n);
    if (s == state().sockets.end() || !p) return 0;
    const int len = std::clamp(vm.read32(p + kLen), 0, vm.read32(p + kMaxLen));
    std::vector<uint8_t> data(static_cast<size_t>(len));
    const uint32_t from = static_cast<uint32_t>(vm.read32(p + kData));
    for (int k = 0; k < len; ++k) data[static_cast<size_t>(k)] = vm.read8(from + static_cast<uint32_t>(k));
    std::vector<fx::sock::UdpAddress> to;
    if (channel < 0) to.push_back({static_cast<uint32_t>(vm.read32(p + kHost)), vm.read16(p + kPort)});
    else if (const auto c = state().channels.find({sock, channel}); c != state().channels.end()) to = c->second;
    int32_t sent = 0;
    for (const fx::sock::UdpAddress& a : to) sent += fx::sock::send_udp(s->second, a, data.data(), data.size());
    vm.write32(p + kStatus, sent ? len : -1);
    return sent;
}

int32_t recv(Vm& vm, int sock, int n) {
    const auto s = state().sockets.find(sock);
    const uint32_t p = packet(n);
    if (s == state().sockets.end() || !p) return -1;
    std::vector<uint8_t> data(static_cast<size_t>(std::max(0, vm.read32(p + kMaxLen))));
    fx::sock::UdpAddress from;
    const int got = fx::sock::recv_udp(s->second, data.data(), data.size(), from);
    if (got <= 0) return got;
    const uint32_t to = static_cast<uint32_t>(vm.read32(p + kData));
    for (int k = 0; k < got; ++k) vm.write8(to + static_cast<uint32_t>(k), data[static_cast<size_t>(k)]);
    vm.write32(p + kLen, got);
    vm.write32(p + kStatus, got);
    vm.write32(p + kHost, static_cast<int32_t>(from.host));
    vm.write16(p + kPort, from.port);
    // The channel the sender is bound to on this socket, or -1.
    int channel = -1;
    for (const auto& [key, list] : state().channels)
        if (key.first == sock && channel < 0)
            for (const fx::sock::UdpAddress& a : list)
                if (a.host == from.host && a.port == from.port) channel = key.second;
    vm.write32(p + kChannel, channel);
    return 1;
}

}  // namespace net

// Fénix 0.92's directory functions work on the real current directory, which
// is also where the game's relative paths start (the data directory here).
std::filesystem::path native(Vm& vm, int32_t id) {
    const std::string u = utf8(vm, id);
    return std::filesystem::path(std::u8string(u.begin(), u.end()));
}

int32_t change_dir(Vm& vm, int32_t id) {
    std::error_code ec;
    std::filesystem::current_path(native(vm, id), ec);
    if (ec) return -1;
    fx::set_data_dir(std::filesystem::current_path(ec));
    return 0;
}

// The joystick functions that take a joystick number: -1 when it is not there
// (0 in BennuGD). The runtime reads the first one only, which is the one 2.1
// asks for.
int32_t joy(Vm& vm, int n, int32_t value) {
    if (n == 0 && fx::number_joy() > 0) return value;
    return vm.dcb().version >= 0x0700 ? 0 : -1;
}

// BennuGD's string_find(): where `what` is in `s` from `first` (negative:
// from the end), -1 if it is not.
int32_t find(const std::string& s, const std::string& what, int first) {
    if (first < 0) {
        first += static_cast<int>(s.size());
        if (first < 0) return -1;
    } else if (first >= static_cast<int>(s.size())) {
        return -1;
    }
    if (what.empty()) return first < static_cast<int>(s.size()) ? first : -1;
    const size_t at = s.find(what, static_cast<size_t>(first));
    return at == std::string::npos ? -1 : static_cast<int32_t>(at);
}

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
             if (a[0] == 0) return self.next_any();
             if (a[0] < 0 || static_cast<size_t>(a[0]) >= vm.dcb().procs.size()) return 0;
             return self.next_of(vm.type_of(a[0]));
         }},
        {"COLLISION_BOX(I)",
         [](Vm& vm, Instance& self, int32_t* a) {
             if (a[0] >= kFirstInstance) return self.box_with(a[0]);
             if (a[0] <= 0 || static_cast<size_t>(a[0]) >= vm.dcb().procs.size()) return 0;
             return self.box_with(vm.type_of(a[0]));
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
        {"NUMBER_JOY()", [](Vm&, Instance&, int32_t*) { return fx::number_joy(); }},
        {"GET_JOY_BUTTON(II)", [](Vm& vm, Instance&, int32_t* a) { return joy(vm, a[0], fx::get_joy_button(a[1]) ? 1 : 0); }},
        {"GET_JOY_POSITION(II)", [](Vm& vm, Instance&, int32_t* a) { return joy(vm, a[0], fx::get_joy_position(a[1])); }},
        // BennuGD's names for the same, and what the runtime does not follow
        // (hats: centred).
        {"JOY_GETBUTTON(II)", [](Vm& vm, Instance&, int32_t* a) { return joy(vm, a[0], fx::get_joy_button(a[1]) ? 1 : 0); }},
        {"JOY_GETAXIS(II)", [](Vm& vm, Instance&, int32_t* a) { return joy(vm, a[0], fx::get_joy_position(a[1])); }},
        {"JOY_NUMBUTTONS(I)", [](Vm& vm, Instance&, int32_t* a) { return joy(vm, a[0], fx::joy_numbuttons()); }},
        {"JOY_GETHAT(II)", [](Vm&, Instance&, int32_t*) { return 0; }},
        // mod_multi: no touch screen here.
        {"MULTI_INFO(IS)", [](Vm&, Instance&, int32_t*) { return 0; }},
        {"SELECT_JOY(I)", [](Vm&, Instance&, int32_t* a) { fx::select_joy(a[0]); return 1; }},

        // --- Screen and graphics ---
        {"SET_MODE(I)", [](Vm& vm, Instance&, int32_t* a) { set_mode(vm, a[0], 0, 0); return 1; }},
        {"SET_MODE(III)", [](Vm& vm, Instance&, int32_t* a) { set_mode(vm, a[0], a[1], a[2]); return 1; }},
        {"SET_MODE(IIII)",
         [](Vm& vm, Instance&, int32_t* a) {
             if (a[3] & 0x0200) fx::full_screen = true;  // MODE_FULLSCREEN, besides FULL_SCREEN
             set_mode(vm, a[0], a[1], a[2]);
             return 1;
         }},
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
        {"SET_CENTER(IIII)",
         [](Vm&, Instance&, int32_t* a) {
             fx::Map* m = fx::graphics().get(a[0], a[1]);
             if (!m) return -1;
             m->set_control_point(0, {a[2], a[3]});
             return 1;
         }},
        {"MAP_GET_PIXEL(IIII)", [](Vm&, Instance&, int32_t* a) { return fx::map_get_pixel(a[0], a[1], a[2], a[3]); }},
        {"MAP_PUT_PIXEL(IIIII)", [](Vm&, Instance&, int32_t* a) { fx::map_put_pixel(a[0], a[1], a[2], a[3], a[4]); return 1; }},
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
        {"DRAW_BOX(IIII)", [](Vm&, Instance&, int32_t* a) { fx::draw_box(a[0], a[1], a[2], a[3]); return 1; }},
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
        {"FGETS(I)",
         [](Vm& vm, Instance&, int32_t* a) {
             if (vm.dcb().version < 0x0600) return new_string(vm, to_latin1(fx::fgets(a[0])));
             if (vm.dcb().version >= 0x0700) {
                 // BennuGD's: the line without its CR and LF, nothing else touched.
                 std::string line = fx::read_line(a[0]);
                 for (int k = 0; k < 2 && !line.empty() && (line.back() == '\n' || line.back() == '\r'); ++k) line.pop_back();
                 return new_string(vm, line);
             }
             // 0.92's file_gets(): a backslash goes ("\n" makes a newline) and
             // the line ends before its '\n'. The CR before it goes too: 2.1's
             // interpreter (0.93) shows no trace of it.
             std::string raw = fx::read_line(a[0]);
             if (raw.ends_with("\r\n")) raw.erase(raw.size() - 2, 1);
             std::string line;
             for (size_t k = 0; k < raw.size(); ++k) {
                 if (raw[k] == '\\') {
                     if (k + 1 < raw.size()) line.push_back(raw[k + 1] == 'n' ? '\n' : raw[k + 1]);
                     ++k;
                 } else if (raw[k] == '\n') {
                     break;
                 } else {
                     line.push_back(raw[k]);
                 }
             }
             return new_string(vm, line);
         }},
        {"FILE_EXISTS(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::file_exists(utf8(vm, a[0])) ? 1 : 0; }},
        {"FEXISTS(S)", [](Vm& vm, Instance&, int32_t* a) { return fx::file_exists(utf8(vm, a[0])) ? 1 : 0; }},
        {"FEOF(I)", [](Vm&, Instance&, int32_t* a) { return fx::feof(a[0]) ? 1 : 0; }},
        // mod_sys: 2.1 only runs a language.bat it does not ship (to find the
        // system's language), which fails: so does this, without running anything.
        {"EXEC(ISIP)", [](Vm&, Instance&, int32_t*) { return -1; }},
        {"FIND(SS)", [](Vm& vm, Instance&, int32_t* a) { return find(text(vm, a[0]), text(vm, a[1]), 0); }},
        {"FIND(SSI)", [](Vm& vm, Instance&, int32_t* a) { return find(text(vm, a[0]), text(vm, a[1]), a[2]); }},
        {"MKDIR(S)",
         [](Vm& vm, Instance&, int32_t* a) {
             const bool ok = fx::mkdir(utf8(vm, a[0]));
             return vm.dcb().version >= 0x0600 ? (ok ? 0 : -1) : (ok ? 1 : 0);  // 0.92: mkdir()'s own result
         }},
        {"CD()",
         [](Vm& vm, Instance&, int32_t*) {
             std::error_code ec;
             const auto u = std::filesystem::current_path(ec).u8string();
             return new_string(vm, to_latin1(std::string(u.begin(), u.end())));
         }},
        {"CD(S)", [](Vm& vm, Instance&, int32_t* a) { return change_dir(vm, a[0]); }},
        {"CHDIR(S)", [](Vm& vm, Instance&, int32_t* a) { return change_dir(vm, a[0]); }},
        {"GETENV(S)",
         [](Vm& vm, Instance&, int32_t* a) {
             const char* e = SDL_getenv(text(vm, a[0]).c_str());
             return new_string(vm, e ? to_latin1(e) : std::string());
         }},
        {"SPLIT(SSPI)",
         [](Vm& vm, Instance&, int32_t* a) {
             // fxi_split(): the pieces between matches, the last one the rest.
             std::regex re;
             try {
                 re = std::regex(text(vm, a[0]), std::regex::extended);
             } catch (const std::regex_error&) {
                 return 0;
             }
             const std::string str = text(vm, a[1]);
             uint32_t out = static_cast<uint32_t>(a[2]);
             int room = a[3], count = 0;
             size_t last = 0;
             const auto put = [&](std::string piece) {
                 vm.write32(out, new_string(vm, std::move(piece)));
                 out += 4, ++count, --room;
             };
             for (std::smatch m; last <= str.size();) {
                 if (!std::regex_search(str.begin() + static_cast<ptrdiff_t>(last), str.end(), m, re)) break;
                 const size_t pos = last + static_cast<size_t>(m.position(0));
                 put(str.substr(last, pos - last));
                 if (room == 0) break;
                 last = pos + static_cast<size_t>(m.length(0));
                 if (last == pos) ++last;
             }
             if (room > 0) put(last < str.size() ? str.substr(last) : std::string());
             return count;
         }},
        {"MEMCOPY(PPI)",
         [](Vm& vm, Instance&, int32_t* a) {
             // memmove(): byte by byte, backwards when the target is further on.
             const uint32_t to = static_cast<uint32_t>(a[0]), from = static_cast<uint32_t>(a[1]);
             const int n = a[2];
             if (to > from)
                 for (int k = n - 1; k >= 0; --k) vm.write8(to + k, vm.read8(from + k));
             else
                 for (int k = 0; k < n; ++k) vm.write8(to + k, vm.read8(from + k));
             return 1;
         }},
        {"SHELL(S)",
         [](Vm& vm, Instance&, int32_t* a) {
             // exec.dll's: 2.1 only opens its forum's address with it.
             const std::string what = utf8(vm, a[0]);
             if (what.starts_with("http://") || what.starts_with("https://")) SDL_OpenURL(what.c_str());
             return 0;
         }},
        {"GLOB(S)", [](Vm& vm, Instance&, int32_t* a) { return new_string(vm, to_latin1(fx::glob(utf8(vm, a[0])))); }},

        // --- net.dll (UDP, what 2.1 uses) ---
        {"NET_INIT()", [](Vm&, Instance&, int32_t*) { return fx::sock::startup() ? 0 : -1; }},
        {"NET_QUIT()",
         [](Vm& vm, Instance&, int32_t*) {
             while (!net::state().sockets.empty()) net::close(net::state().sockets.begin()->first);
             while (!net::state().packets.empty()) net::free_packet(vm, net::state().packets.begin()->first);
             return 0;
         }},
        {"NET_UDP_ALLOCPACKET(II)",
         [](Vm& vm, Instance&, int32_t* a) {
             net::free_packet(vm, a[0]);
             const uint32_t p = vm.heap_alloc(net::kSize), data = vm.heap_alloc(static_cast<size_t>(std::max(1, a[1])));
             if (!p || !data) return 0;
             vm.write32(p + net::kChannel, -1);
             vm.write32(p + net::kData, static_cast<int32_t>(data));
             vm.write32(p + net::kMaxLen, a[1]);
             net::state().packets[a[0]] = p;
             return 1;
         }},
        {"NET_UDP_FREEPACKET(I)", [](Vm& vm, Instance&, int32_t* a) { net::free_packet(vm, a[0]); return 0; }},
        {"NET_UDP_GETPACKET(I)", [](Vm&, Instance&, int32_t* a) { return static_cast<int32_t>(net::packet(a[0])); }},
        {"NET_UDP_OPEN(II)",
         [](Vm&, Instance&, int32_t* a) {
             net::close(a[0]);
             const fx::sock::Handle udp = fx::sock::open_udp(static_cast<uint16_t>(a[1]));
             if (udp == fx::sock::kInvalid) return -1;
             net::state().sockets[a[0]] = udp;
             return 0;
         }},
        {"NET_UDP_CLOSE(I)", [](Vm&, Instance&, int32_t* a) { net::close(a[0]); return 0; }},
        {"NET_UDP_BIND(IISI)",
         [](Vm& vm, Instance&, int32_t* a) {
             fx::sock::UdpAddress to;
             if (a[1] < 0 || a[1] >= net::kMaxChannels || !fx::sock::resolve_udp(utf8(vm, a[2]), static_cast<uint16_t>(a[3]), to))
                 return -1;
             net::state().channels[{a[0], a[1]}].push_back(to);
             return a[1];
         }},
        {"NET_UDP_UNBIND(II)", [](Vm&, Instance&, int32_t* a) { net::state().channels.erase({a[0], a[1]}); return 0; }},
        {"NET_UDP_SEND(III)", [](Vm& vm, Instance&, int32_t* a) { return net::send(vm, a[0], a[1], a[2]); }},
        {"NET_UDP_RECV(II)", [](Vm& vm, Instance&, int32_t* a) { return net::recv(vm, a[0], a[1]); }},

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
    table().reserve(std::max(std::size(kTable093), vm.dcb().sysprocs.size()) + 8);
    if (vm.dcb().version >= 0x0700) {
        for (const auto& [code, f] : vm.dcb().sysprocs) add(code, f.name.c_str(), f.params.c_str());
        return;
    }
    const bool v0600 = vm.dcb().version >= 0x0600;
    if (vm.dcb().version < 0x0100)
        for (const Entry& e : kTable083) add(e.code, e.name, e.params);
    else if (!v0600)
        for (const Entry& e : kTable084) add(e.code, e.name, e.params);
    else
        for (const Entry& e : kTable093) add(e.code, e.name, e.params);
    // Libraries take the codes after the interpreter's own, in import order
    // (and in the order their RegisterFunctions() hands them over).
    int next = v0600 ? 0x1cb : 0x19f;
    for (uint32_t lib : vm.dcb().imports) {
        std::string name = lib < vm.dcb().strings.size() ? vm.dcb().strings[lib] : "";
        for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (name.find("image") != std::string::npos) add(next++, "LOAD_IMAGE", "S");
        if (name == "exec") {
            next += 2;  // EXECCMDPIPE and EXECCMD, which 2.1 does not use
            add(next++, "SHELL", "S");
        }
        if (name == "net") {
            // In net.dll's order (RegisterFunctions()); the TCP and socket-set
            // ones, which 2.1 does not use, have no handler.
            static constexpr const char* kNet[][2] = {
                {"NET_INIT", ""}, {"NET_QUIT", ""}, {"NET_RESOLVEHOST", "ISI"}, {"NET_RESOLVEHOST2", "III"},
                {"NET_TCP_OPEN", "I"}, {"NET_TCP_CLOSE", "I"}, {"NET_TCP_ACCEPT", "I"}, {"NET_TCP_GETPEERADDRESS", "I"},
                {"NET_TCP_SEND", "IPI"}, {"NET_TCP_RECV", "IPI"}, {"NET_GET_HOST", "I"}, {"NET_GET_PORT", "I"},
                {"NET_UDP_ALLOCPACKET", "II"}, {"NET_UDP_RESIZEPACKET", "II"}, {"NET_UDP_FREEPACKET", "I"},
                {"NET_UDP_ALLOCPACKETV", "III"}, {"NET_UDP_FREEPACKETV", "I"}, {"NET_UDP_GETPACKET", "I"},
                {"NET_UDP_GETPACKETV", "I"}, {"NET_UDP_OPEN", "II"}, {"NET_UDP_CLOSE", "I"}, {"NET_UDP_BIND", "IISI"},
                {"NET_UDP_BIND2", "IIII"}, {"NET_UDP_UNBIND", "II"}, {"NET_UDP_SEND", "III"}, {"NET_UDP_RECV", "II"},
                {"NET_UDP_SENDV", "III"}, {"NET_UDP_RECVV", "II"}, {"NET_UDP_GETPEERADDRESS", "II"},
                {"NET_SOCKETSET_ALLOC", "II"}, {"NET_SOCKETSET_FREE", "I"}, {"NET_SOCKETSET_TCP_ADD", "II"},
                {"NET_SOCKETSET_UDP_ADD", "II"}, {"NET_SOCKETSET_TCP_DEL", "II"}, {"NET_SOCKETSET_UDP_DEL", "II"},
                {"NET_SOCKETSET_CHECK", "II"}, {"NET_SOCKETSET_TCP_READY", "I"}, {"NET_SOCKETSET_UDP_READY", "I"}};
            for (const auto& f : kNet) add(next++, f[0], f[1]);
        }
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
