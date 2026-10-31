#include "engine/net.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>

#include "stb_image.h"

#include "engine/files.hpp"
#include "engine/font.hpp"
#include "engine/graphics.hpp"
#include "engine/render.hpp"
#include "engine/runtime.hpp"
#include "engine/socket.hpp"

#ifndef PIXPANG_BUILD_ID
#define PIXPANG_BUILD_ID "dev"
#endif

namespace fx::net {

namespace {

constexpr uint32_t kMagic = 0x47505850;  // "PXPG"
constexpr uint16_t kProtocol = 1;
constexpr int kHashEvery = 30;          // frames between state fingerprints
constexpr uint64_t kTimeoutMs = 10000;  // silence that ends a session
constexpr int kFrameMs = 16;            // the game's frame (set_fps(60))

enum Msg : uint8_t { Hello = 1, Reject, Ping, Pong, Session, Ready, Start, Input, Hash, Bye };
enum RejectReason : uint8_t { BadVersion = 1, BadData = 2 };
// Why a session ends (Bye carries it so the other side can tell the player).
enum class End : uint8_t { Quit = 0, Lost, Desync };
constexpr uint64_t kNoticeMs = 6000;  // how long the "session ended" notice stays

// --- Request (command line) ------------------------------------------------------------------

struct Request {
    enum Kind { HostDirect, JoinDirect, HostRelay, JoinRelay } kind = HostDirect;
    std::string address;
    uint16_t port = kDefaultPort;
    std::string room;
};
std::optional<Request> g_request;
std::string g_language;  // lng file name, "" = the one in the options
int g_local_control = 0;
int g_window = 1;
std::string g_log_path;
Look g_look;

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t pos = 0;
    for (;;) {
        const size_t end = s.find(sep, pos);
        out.push_back(s.substr(pos, end == std::string::npos ? std::string::npos : end - pos));
        if (end == std::string::npos) return out;
        pos = end + 1;
    }
}

std::optional<Request> parse_request(const std::string& spec) {
    const std::vector<std::string> p = split(spec, ':');
    Request r;
    const auto port_at = [&](size_t i, uint16_t fallback) {
        return i < p.size() && !p[i].empty() ? static_cast<uint16_t>(std::atoi(p[i].c_str())) : fallback;
    };
    if (p[0] == "host") {
        r.kind = Request::HostDirect;
        r.port = port_at(1, kDefaultPort);
    } else if (p[0] == "join" && p.size() >= 2) {
        r.kind = Request::JoinDirect;
        r.address = p[1];
        r.port = port_at(2, kDefaultPort);
    } else if (p[0] == "relay-host" && p.size() >= 2) {
        r.kind = Request::HostRelay;
        r.address = p[1];
        r.port = port_at(2, kDefaultRelayPort);
    } else if (p[0] == "relay-join" && p.size() >= 3) {
        r.kind = Request::JoinRelay;
        r.address = p[1];
        r.port = p.size() >= 4 ? port_at(2, kDefaultRelayPort) : kDefaultRelayPort;
        r.room = p.back();
    } else {
        return std::nullopt;
    }
    return r;
}

// --- Serialization ---------------------------------------------------------------------------

struct Writer {
    std::vector<uint8_t> v;
    template <class T>
    Writer& num(T x) {
        for (size_t i = 0; i < sizeof(T); ++i) v.push_back(static_cast<uint8_t>(static_cast<uint64_t>(x) >> (8 * i)));
        return *this;
    }
    Writer& str(const std::string& s) {
        num<uint32_t>(static_cast<uint32_t>(s.size()));
        v.insert(v.end(), s.begin(), s.end());
        return *this;
    }
    Writer& bytes(const std::vector<uint8_t>& b) {
        num<uint32_t>(static_cast<uint32_t>(b.size()));
        v.insert(v.end(), b.begin(), b.end());
        return *this;
    }
    Writer& frame(const InputFrame& f) {
        v.insert(v.end(), f.keys.begin(), f.keys.end());
        num(f.mouse_x).num(f.mouse_y).num(f.mouse_buttons).num(f.scan_code).num(f.ascii).num(f.joy_buttons);
        return num(f.joy_x).num(f.joy_y);
    }
};

struct Reader {
    const std::vector<uint8_t>& v;
    size_t pos = 0;
    bool ok = true;
    template <class T>
    T num() {
        if (pos + sizeof(T) > v.size()) {
            ok = false;
            return T{};
        }
        uint64_t x = 0;
        for (size_t i = 0; i < sizeof(T); ++i) x |= static_cast<uint64_t>(v[pos + i]) << (8 * i);
        pos += sizeof(T);
        return static_cast<T>(x);
    }
    std::vector<uint8_t> bytes() {
        const uint32_t n = num<uint32_t>();
        if (!ok || pos + n > v.size()) {
            ok = false;
            return {};
        }
        std::vector<uint8_t> out(v.begin() + pos, v.begin() + pos + n);
        pos += n;
        return out;
    }
    std::string str() {
        const std::vector<uint8_t> b = bytes();
        return std::string(b.begin(), b.end());
    }
    InputFrame frame() {
        InputFrame f;
        if (pos + f.keys.size() > v.size()) {
            ok = false;
            return f;
        }
        std::copy_n(v.begin() + pos, f.keys.size(), f.keys.begin());
        pos += f.keys.size();
        f.mouse_x = num<int16_t>(), f.mouse_y = num<int16_t>();
        f.mouse_buttons = num<uint8_t>(), f.scan_code = num<uint8_t>(), f.ascii = num<uint8_t>();
        f.joy_buttons = num<uint8_t>();
        f.joy_x = num<int16_t>(), f.joy_y = num<int16_t>();
        return f;
    }
};

// --- Session ---------------------------------------------------------------------------------

struct State {
    bool active = false, host = false, disconnected = false, desynced = false;
    sock::Link link;
    int delay = 3;
    uint32_t seed = 0;
    int64_t epoch = 0;
    int utc_offset = 0;
    int guest_control = 0;
    std::map<int, InputFrame> mine, theirs;
    std::map<int, uint64_t> my_hashes, their_hashes;
    uint64_t last_heard = 0;
    std::FILE* log = nullptr;
};
State g;

uint64_t now_ms() { return SDL_GetTicks(); }

void log_line(const char* fmt, auto... args) {
    if (!g.log) return;
    std::fprintf(g.log, fmt, args...);
    std::fputc('\n', g.log);
    std::fflush(g.log);
}

std::string format(Text id, const std::string& arg = {});

// What the player sees on top of the game once the session is over.
std::string g_notice;
uint64_t g_notice_until = 0;

void end_session(End why) {
    if (!g.active) return;
    if (g.link.open() && why != End::Lost) {
        g.link.send(Bye, {static_cast<uint8_t>(why)});
        for (int i = 0; i < 20 && g.link.has_pending_output() && g.link.pump(); ++i) SDL_Delay(5);
    }
    g.link.reset();
    if (why != End::Quit) {
        g.disconnected = true;
        g_notice = format(why == End::Desync ? Text::Desync : Text::ErrorLost);
        g_notice_until = now_ms() + kNoticeMs;
    }
    g.active = false;
    log_line("session ended%s", why == End::Lost ? " (connection lost)" : why == End::Desync ? " (desync)" : "");
}

void compare_hash(int frame) {
    const auto mine = g.my_hashes.find(frame), theirs = g.their_hashes.find(frame);
    if (mine == g.my_hashes.end() || theirs == g.their_hashes.end()) return;
    if (mine->second != theirs->second && !g.desynced) {
        // The two games are no longer the same one: exchange() ends the session.
        g.desynced = true;
        log_line("DESYNC at frame %d: %016llx vs %016llx", frame, static_cast<unsigned long long>(mine->second),
                 static_cast<unsigned long long>(theirs->second));
        SDL_Log("Online: las dos partidas dejaron de coincidir en el frame %d", frame);
    }
    g.my_hashes.erase(mine);
    g.their_hashes.erase(theirs);
}

// Handles one in-game message. Sets `bye` when the other side left.
void handle_message(uint8_t type, const std::vector<uint8_t>& payload, std::optional<End>& bye) {
    Reader r{payload};
    switch (type) {
        case Input: {
            const int frame = static_cast<int>(r.num<uint32_t>());
            const InputFrame f = r.frame();
            if (r.ok) g.theirs[frame] = f;
            break;
        }
        case Hash: {
            const int frame = static_cast<int>(r.num<uint32_t>());
            const uint64_t h = r.num<uint64_t>();
            if (r.ok) {
                g.their_hashes[frame] = h;
                compare_hash(frame);
            }
            break;
        }
        case Bye:
            // The other player closed the game (or saw the games stop matching).
            bye = !payload.empty() && payload[0] == static_cast<uint8_t>(End::Desync) ? End::Desync : End::Lost;
            break;
        default: break;  // late handshake traffic
    }
}

// Moves messages both ways. Returns why the session must end, if it must.
std::optional<End> service_link() {
    // What already arrived counts even if the connection closed right after
    // (the other side's last hash and goodbye).
    const bool alive = g.link.pump();
    uint8_t type = 0;
    std::vector<uint8_t> payload;
    std::optional<End> bye;
    while (!bye && g.link.next_message(type, payload)) {
        g.last_heard = now_ms();
        handle_message(type, payload, bye);
    }
    if (g.desynced) return End::Desync;
    if (bye) return bye;
    if (!alive || !g.link.open() || now_ms() - g.last_heard > kTimeoutMs) return End::Lost;
    return std::nullopt;
}

// --- Connection screen -----------------------------------------------------------------------

std::string format(Text id, const std::string& arg) {
    std::string s = g_look.text ? g_look.text(id, g_language) : std::string();
    if (const size_t p = s.find("%s"); p != std::string::npos) s.replace(p, 2, arg);
    return s;
}

// The connection screen, and the notice drawn over the game when the session ends.
class Screen {
public:
    void load() {
        if (font_) return;
        if (!g_look.font.empty()) {
            uint32_t palette[256];
            const bool has_palette = [&] {
                if (g_look.palette_font.empty()) return false;
                auto pal = read_maybe_gzip(resolve(g_look.palette_font));
                return pal && Font::read_palette(*pal, palette);
            }();
            if (auto data = read_maybe_gzip(resolve(g_look.font)))
                font_ = Font::load_fnt(*data, has_palette ? palette : nullptr);
        }
        if (!font_) font_ = Font::system();
        if (!g_look.background.empty()) {
            if (auto data = read_file(resolve(g_look.background))) {
                int w = 0, h = 0, comp = 0;
                if (stbi_uc* px = stbi_load_from_memory(data->data(), static_cast<int>(data->size()), &w, &h, &comp, 4)) {
                    background_ = std::make_unique<Map>(w, h);
                    for (size_t i = 0, n = size_t(w) * h; i < n; ++i)
                        background_->pixels()[i] =
                            image_to_fenix_pixel(px[i * 4], px[i * 4 + 1], px[i * 4 + 2], px[i * 4 + 3]);
                    background_->mark_dirty();
                    stbi_image_free(px);
                }
            }
        }
    }

    // `save` (automated runs): also writes the screen to that BMP file.
    void draw(const std::vector<std::string>& lines, const std::string& save = {}) {
        SDL_Renderer* r = render::renderer();
        SDL_SetRenderClipRect(r, nullptr);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        if (background_) render::draw_map(*background_, render::width() / 2, render::height() / 2, 0, 100, 100, 0, 60, 0);
        int y = 230 - static_cast<int>(lines.size()) * 20;
        for (const std::string& line : lines) {
            if (!line.empty()) {
                const int w = font_->text_width(line);
                font_->draw(r, line, float(render::width() / 2 - w / 2), float(y), 0xffffffffu);
            }
            y += 40;
        }
        if (!save.empty()) {
            if (SDL_Surface* shot = SDL_RenderReadPixels(r, nullptr)) {
                SDL_SaveBMP(shot, save.c_str());
                SDL_DestroySurface(shot);
            }
        }
        SDL_RenderPresent(r);
    }

    // A band across the top of the game's frame with `text` in it.
    void notice(const std::string& text, float opacity) {
        SDL_Renderer* r = render::renderer();
        const int w = font_->text_width(text);
        const SDL_FRect band{0, 8, float(render::width()), 48};
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 0, 0, 0, static_cast<Uint8>(170 * opacity));
        SDL_RenderFillRect(r, &band);
        font_->draw(r, text, float(render::width() / 2 - w / 2), 14, (static_cast<uint32_t>(255 * opacity) << 24) | 0xffffff);
    }

private:
    std::unique_ptr<Font> font_;
    std::unique_ptr<Map> background_;
};
Screen g_screen;

void draw_notice() {
    const uint64_t now = now_ms();
    if (g_notice.empty() || now >= g_notice_until) return;
    const uint64_t left = g_notice_until - now;
    g_screen.notice(g_notice, left < 1000 ? left / 1000.0f : 1.0f);
}

int64_t utc_offset_now() {
    const std::time_t t = std::time(nullptr);
    std::tm local{}, utc{};
#ifdef _WIN32
    localtime_s(&local, &t);
    gmtime_s(&utc, &t);
#else
    localtime_r(&t, &local);
    gmtime_r(&t, &utc);
#endif
    utc.tm_isdst = local.tm_isdst;
    return static_cast<int64_t>(std::mktime(&local) - std::mktime(&utc));
}

// The connection steps, one call per screen refresh.
class Lobby {
public:
    enum class Result { Busy, Ready, Failed };

    Lobby() : req_(*g_request) {}

    Result step() {
        if (state_ == St::Start) start();
        if (state_ == St::Listening) listen_step();
        if (state_ == St::Connecting) connect_step();
        if (state_ == St::RelayGreeting) relay_step();
        if (state_ == St::HostHandshake) host_step();
        if (state_ == St::GuestHandshake) guest_step();
        link_.flush();  // what the steps queued (a pong waiting would add to the ping)
        if (state_ == St::Done) return Result::Ready;
        if (state_ == St::Failed) return Result::Failed;
        if (state_ != St::Listening && state_ != St::RelayGreeting && step_deadline_ && now_ms() > step_deadline_)
            fail(Text::ErrorLost);
        return Result::Busy;
    }

    // The sockets step() is waiting on.
    std::vector<sock::Handle> handles() const { return {listener_, link_.handle()}; }
    // Timing the pings (redrawing the screen would add to them).
    bool talking() const { return state_ == St::HostHandshake || state_ == St::GuestHandshake; }

    std::vector<std::string> lines() const {
        std::vector<std::string> out = lines_;
        out.push_back("");
        out.push_back(state_ == St::Failed ? format(Text::Continue) : format(Text::Cancel));
        return out;
    }

private:
    enum class St { Start, Listening, Connecting, RelayGreeting, HostHandshake, GuestHandshake, Done, Failed };

    void fail(Text why, const std::string& detail = {}) {
        lines_ = {format(why, detail)};
        state_ = St::Failed;
        link_.reset();
        sock::close(listener_);
        listener_ = sock::kInvalid;
    }

    void start() {
        data_hash_ = hash_game_data();
        const bool host = req_.kind == Request::HostDirect || req_.kind == Request::HostRelay;
        g.host = host;
        if (req_.kind == Request::HostDirect) {
            listener_ = sock::listen_tcp(req_.port);
            if (listener_ == sock::kInvalid) return fail(Text::ErrorConnect, sock::last_error());
            lines_ = {format(Text::WaitingPort, std::to_string(req_.port))};
            // Two addresses a line (at most three lines), so they fit on the screen.
            const std::vector<std::string> addresses = sock::local_addresses();
            for (size_t i = 0; i < addresses.size() && i < 6; i += 2) {
                const std::string pair = addresses[i] + (i + 1 < addresses.size() ? "  " + addresses[i + 1] : "");
                lines_.push_back(i == 0 ? format(Text::LocalAddress, pair) : pair);
            }
            state_ = St::Listening;
            return;
        }
        connect_started_ = now_ms();
        begin_connect();
    }

    void begin_connect() {
        link_ = sock::Link(sock::connect_tcp(req_.address, req_.port));
        lines_ = {format(Text::Connecting, req_.address + ":" + std::to_string(req_.port))};
        state_ = St::Connecting;
        retry_at_ = 0;
    }

    void listen_step() {
        std::string peer;
        const sock::Handle h = sock::accept_tcp(listener_, &peer);
        if (h == sock::kInvalid) return;
        sock::close(listener_);
        listener_ = sock::kInvalid;
        link_ = sock::Link(h);
        lines_ = {format(Text::Checking)};
        enter_handshake();
    }

    void connect_step() {
        if (retry_at_) {
            if (now_ms() < retry_at_) return;
            begin_connect();
        }
        const int s = link_.handle() == sock::kInvalid ? -1 : sock::connect_state(link_.handle());
        if (s == 0) return;
        if (s < 0) {
            // A direct host may not be listening yet: keep trying for a while.
            if (now_ms() - connect_started_ > 20000) return fail(Text::ErrorConnect, sock::last_error());
            link_.reset();
            retry_at_ = now_ms() + 1000;
            return;
        }
        if (req_.kind == Request::HostRelay) {
            link_.send_line("PXRELAY 1 HOST");
            state_ = St::RelayGreeting;
        } else if (req_.kind == Request::JoinRelay) {
            link_.send_line("PXRELAY 1 JOIN " + req_.room);
            state_ = St::RelayGreeting;
        } else {
            lines_ = {format(Text::Checking)};
            enter_handshake();
        }
    }

    void relay_step() {
        if (!link_.pump()) return fail(Text::ErrorRelay);
        std::string line;
        while (link_.next_line(line)) {
            if (line.starts_with("ROOM ")) {
                lines_ = {format(Text::RoomCode, line.substr(5)), format(Text::GiveCode)};
            } else if (line == "PEER") {
                lines_ = {format(Text::Checking)};
                return enter_handshake();
            } else if (line.starts_with("ERROR")) {
                return fail(line.find("room") != std::string::npos ? Text::ErrorRoom : Text::ErrorRelay);
            }
        }
    }

    void enter_handshake() {
        step_deadline_ = now_ms() + 15000;
        if (g.host) {
            state_ = St::HostHandshake;
        } else {
            Writer w;
            w.num(kMagic).num(kProtocol).str(PIXPANG_BUILD_ID).num(data_hash_).num(static_cast<uint8_t>(g_local_control));
            link_.send(Hello, w.v);
            state_ = St::GuestHandshake;
        }
    }

    void send_ping() {
        Writer w;
        w.num(static_cast<uint64_t>(now_ms()));
        link_.send(Ping, w.v);
    }

    void host_step() {
        if (!link_.pump()) return fail(Text::ErrorLost);
        uint8_t type = 0;
        std::vector<uint8_t> payload;
        while (link_.next_message(type, payload)) {
            Reader r{payload};
            if (type == Hello) {
                const uint32_t magic = r.num<uint32_t>();
                const uint16_t protocol = r.num<uint16_t>();
                const std::string build = r.str();
                const uint64_t data = r.num<uint64_t>();
                guest_control_ = r.num<uint8_t>() == 2 ? 2 : 0;
                if (!r.ok || magic != kMagic || protocol != kProtocol || build != PIXPANG_BUILD_ID) {
                    link_.send(Reject, {BadVersion});
                    link_.pump();
                    return fail(Text::ErrorVersion);
                }
                if (data != data_hash_) {
                    link_.send(Reject, {BadData});
                    link_.pump();
                    return fail(Text::ErrorData);
                }
                send_ping();
            } else if (type == Pong) {
                const uint64_t rtt = now_ms() - r.num<uint64_t>();
                // The first one also times both programs warming up: it does not count.
                if (pongs_ > 0) worst_rtt_ = std::max(worst_rtt_, rtt);
                log_line("host: ping %llu ms", static_cast<unsigned long long>(rtt));
                if (++pongs_ < 5) {
                    send_ping();
                } else {
                    send_session();
                }
            } else if (type == Ready) {
                link_.send(Start, {});
                link_.pump();
                activate();
                return;
            }
        }
    }

    void send_session() {
        // Enough frames of delay to cover the trip one way, plus some slack.
        const int one_way = static_cast<int>(worst_rtt_ / 2);
        g.delay = std::clamp((one_way + kFrameMs - 1) / kFrameMs + 2, 2, 12);
        g.seed = static_cast<uint32_t>(std::time(nullptr)) ^ static_cast<uint32_t>(SDL_GetTicksNS());
        g.epoch = std::time(nullptr);
        g.utc_offset = static_cast<int>(utc_offset_now());
        g.guest_control = guest_control_;
        saved_ = collect_saved_data();
        Writer w;
        w.num(g.seed).num(g.epoch).num(g.utc_offset).num(static_cast<uint8_t>(g.delay));
        w.num(static_cast<uint8_t>(g.guest_control)).num(static_cast<uint32_t>(saved_.size()));
        for (const SavedFile& f : saved_) w.str(f.path).bytes(f.data);
        link_.send(Session, w.v);
        log_line("host: rtt %llu ms, delay %d frames, %zu saved files", static_cast<unsigned long long>(worst_rtt_),
                 g.delay, saved_.size());
    }

    void guest_step() {
        if (!link_.pump()) return fail(Text::ErrorLost);
        uint8_t type = 0;
        std::vector<uint8_t> payload;
        while (link_.next_message(type, payload)) {
            Reader r{payload};
            if (type == Reject) {
                return fail(!payload.empty() && payload[0] == BadData ? Text::ErrorData : Text::ErrorVersion);
            } else if (type == Ping) {
                link_.send(Pong, payload);
            } else if (type == Session) {
                g.seed = r.num<uint32_t>();
                g.epoch = r.num<int64_t>();
                g.utc_offset = r.num<int32_t>();
                g.delay = r.num<uint8_t>();
                g.guest_control = r.num<uint8_t>();
                const uint32_t count = r.num<uint32_t>();
                saved_.clear();
                for (uint32_t i = 0; i < count && r.ok; ++i) {
                    SavedFile f;
                    f.path = r.str();
                    f.data = r.bytes();
                    saved_.push_back(std::move(f));
                }
                if (!r.ok) return fail(Text::ErrorLost);
                link_.send(Ready, {});
                log_line("guest: delay %d frames, %zu saved files", g.delay, saved_.size());
            } else if (type == Start) {
                activate();
                return;
            }
        }
    }

    void activate() {
        use_saved_data(std::move(saved_), g.host);
        g.link = std::move(link_);
        g.active = true;
        g.last_heard = now_ms();
        state_ = St::Done;
    }

    Request req_;
    St state_ = St::Start;
    sock::Link link_;
    sock::Handle listener_ = sock::kInvalid;
    std::vector<std::string> lines_;
    uint64_t data_hash_ = 0;
    uint64_t connect_started_ = 0, retry_at_ = 0, step_deadline_ = 0;
    uint64_t worst_rtt_ = 0;
    int pongs_ = 0;
    int guest_control_ = 0;
    std::vector<SavedFile> saved_;
};

}  // namespace

bool take_args(std::vector<std::string>& args) {
    std::vector<std::string> rest;
    for (size_t i = 0; i < args.size(); ++i) {
        const bool has_value = i + 1 < args.size();
        if (args[i] == "--net" && has_value) {
            g_request = parse_request(args[++i]);
        } else if (args[i] == "--net-lang" && has_value) {
            g_language = args[++i];
        } else if (args[i] == "--net-control" && has_value) {
            g_local_control = std::atoi(args[++i].c_str()) == 2 ? 2 : 0;
        } else if (args[i] == "--net-window" && has_value) {
            g_window = std::atoi(args[++i].c_str()) != 0;
        } else if (args[i] == "--net-log" && has_value) {
            g_log_path = args[++i];
        } else {
            rest.push_back(args[i]);
        }
    }
    args = std::move(rest);
    return g_request.has_value();
}

bool requested() { return g_request.has_value(); }

void set_look(Look look) { g_look = std::move(look); }

bool run_lobby(bool& quit, const std::string& shot) {
    quit = false;
    if (!g_request) return false;
    if (!g_log_path.empty()) {
#ifdef _WIN32
        if (fopen_s(&g.log, g_log_path.c_str(), "w") != 0) g.log = nullptr;
#else
        g.log = std::fopen(g_log_path.c_str(), "w");
#endif
    }
    if (!sock::startup()) return false;
    g_screen.load();
    Lobby lobby;
    int failed_steps = 0;
    uint64_t drawn_at = 0;
    for (int step = 0;; ++step) {
        bool escape = false, enter = false;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                quit = true;
                return false;
            }
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) escape = true;
            if (e.type == SDL_EVENT_KEY_DOWN &&
                (e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_KP_ENTER))
                enter = true;
        }
        Lobby::Result result = lobby.step();
        if (result == Lobby::Result::Ready) {
            render::set_overlay(draw_notice);
            return true;
        }
        if (escape || (enter && result == Lobby::Result::Failed)) return false;
        // Automated runs save the screen now and then, and do not wait for a
        // key after an error.
        if (result == Lobby::Result::Failed) ++failed_steps;
        if (failed_steps > 60 && !shot.empty()) return false;
        std::string save;
        if (!shot.empty() && (step % 60 == 0 || failed_steps == 1)) {
            save = shot;
            const size_t hash = save.find('#');
            if (hash != std::string::npos) save.replace(hash, 1, "lobby" + std::to_string(step));
            if (const size_t dot = save.rfind('.'); dot != std::string::npos) save.resize(dot);
            save += ".bmp";
        }
        // Showing the screen waits for the monitor: while the pings are timed,
        // only now and then.
        if (!lobby.talking() || now_ms() - drawn_at >= 250) {
            g_screen.draw(lobby.lines(), save);
            drawn_at = now_ms();
        }
        // Until the next refresh, answer the other side as soon as it speaks:
        // the ping times decide the session's input delay.
        for (uint64_t until = now_ms() + 15, now; result == Lobby::Result::Busy && (now = now_ms()) < until;) {
            sock::wait_readable(lobby.handles(), static_cast<int>(until - now));
            result = lobby.step();
        }
    }
}

bool active() { return g.active; }
bool is_host() { return g.host; }
bool disconnected() { return g.disconnected; }
bool desynced() { return g.desynced; }
uint32_t seed() { return g.seed; }
int guest_control() { return g.guest_control; }
bool local_window() { return g_window != 0; }
const std::string& language() { return g_language; }
int64_t clock_epoch() { return g.epoch; }
int clock_utc_offset() { return g.utc_offset; }

bool exchange(int frame, const InputFrame& local, InputFrame& first, InputFrame& second, bool& quit) {
    quit = false;
    if (!g.active) return false;
    const int ahead = frame + g.delay;
    g.mine[ahead] = local;
    Writer w;
    w.num(static_cast<uint32_t>(ahead)).frame(local);
    g.link.send(Input, w.v);

    for (;;) {
        if (const std::optional<End> why = service_link()) {
            end_session(*why);
            return false;
        }
        if (frame <= g.delay || g.theirs.contains(frame)) break;
        SDL_PumpEvents();
        if (SDL_HasEvent(SDL_EVENT_QUIT)) {
            quit = true;
            end_session(End::Quit);
            return false;
        }
        sock::wait_readable({g.link.handle()}, 2);
    }

    InputFrame mine, theirs;
    if (frame > g.delay) {
        mine = g.mine[frame];
        theirs = g.theirs[frame];
    }
    g.mine.erase(g.mine.begin(), g.mine.lower_bound(frame + 1));
    g.theirs.erase(g.theirs.begin(), g.theirs.lower_bound(frame + 1));
    first = g.host ? mine : theirs;
    second = g.host ? theirs : mine;
    return true;
}

void report_hash(int frame, uint64_t hash) {
    if (!g.active) return;
    log_line("%d %016llx", frame, static_cast<unsigned long long>(hash));
    if (frame % kHashEvery) return;
    g.my_hashes[frame] = hash;
    Writer w;
    w.num(static_cast<uint32_t>(frame)).num(hash);
    g.link.send(Hash, w.v);
    compare_hash(frame);
}

void shutdown() {
    end_session(End::Quit);
    render::set_overlay(nullptr);
    if (g.log) std::fclose(g.log);
    g.log = nullptr;
}

bool relaunch(const std::vector<std::string>& args) {
    if (fx::argv.empty()) return false;
    const char* base = SDL_GetBasePath();
    const std::string program = std::filesystem::path(fx::argv[0]).filename().string();
    std::string exe = base ? std::string(base) + program : fx::argv[0];
    if (!exe.ends_with(".exe") && std::filesystem::exists(exe + ".exe")) exe += ".exe";
    std::vector<const char*> list{exe.c_str()};
    for (const std::string& a : args) list.push_back(a.c_str());
    list.push_back(nullptr);
    SDL_Process* p = SDL_CreateProcess(list.data(), false);
    if (!p) {
        SDL_Log("No se pudo reiniciar el juego: %s", SDL_GetError());
        return false;
    }
    SDL_DestroyProcess(p);  // leaves it running
    return true;
}

}  // namespace fx::net
