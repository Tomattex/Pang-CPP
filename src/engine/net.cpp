#include "engine/net.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <memory>

#include "engine/bytes.hpp"
#include "engine/files.hpp"
#include "engine/overlay.hpp"
#include "engine/render.hpp"
#include "engine/socket.hpp"

#ifndef PIXPANG_BUILD_ID
#define PIXPANG_BUILD_ID "dev"
#endif

#ifdef _WIN32
// From winnls.h, without the rest of <windows.h> (its macros clash with names here).
extern "C" __declspec(dllimport) long __stdcall GetUserGeoID(unsigned long geo_class);
extern "C" __declspec(dllimport) int __stdcall GetGeoInfoW(long location, unsigned long geo_type, wchar_t* data, int count,
                                                          unsigned short language);
#endif

namespace fx::net {

namespace {

constexpr uint32_t kMagic = 0x47505850;  // "PXPG"
constexpr uint16_t kProtocol = 3;
constexpr uint64_t kServerPingMs = 15000;  // a host waiting in the server's list says it is still there
constexpr uint64_t kTimeoutMs = 10000;   // silence that ends a session
constexpr uint64_t kConnectMs = 8000;    // how long a guest keeps trying to connect
constexpr uint64_t kHandshakeMs = 15000;
constexpr int kFrameMs = 16;             // the game's frame (set_fps(60))
constexpr int kPings = 5;                // the first one does not count

enum Msg : uint8_t { Hello = 1, Reject, Ping, Pong, Session, Progress, Input, Hash, Bye,
                     Feed, FeedStep, FeedEvent, FeedHash };  // to spectators: the journal, then each frame
enum RejectReason : uint8_t { BadVersion = 1, BadData = 2 };
// Why a session ends (Bye carries it so the other side can tell the player).
enum class End : uint8_t { Quit = 0, Lost, Desync };

uint64_t now_ms() { return SDL_GetTicks(); }

std::string g_log_path;
std::FILE* g_log = nullptr;

void log_line(const char* fmt, auto... args) {
    if (!g_log) return;
    if constexpr (sizeof...(args) == 0) std::fputs(fmt, g_log);
    else std::fprintf(g_log, fmt, args...);
    std::fputc('\n', g_log);
    std::fflush(g_log);
}

// "name[:port]"
void split_address(const std::string& text, std::string& host, uint16_t& port, uint16_t fallback) {
    const size_t colon = text.rfind(':');
    host = text.substr(0, colon);
    port = fallback;
    if (colon != std::string::npos && colon + 1 < text.size())
        port = static_cast<uint16_t>(std::atoi(text.c_str() + colon + 1));
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// Four letters or digits: a relay room, not an address.
bool is_room_code(const std::string& s) {
    return s.size() == 4 && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isalnum(c); });
}

// --- Look ------------------------------------------------------------------------------------

std::string (*g_words)(Text, const std::string&) = nullptr;
Me g_me;
std::string g_key, g_country;  // this machine's player, for the game server
bool g_joined = false;  // this machine joined someone's game: its own language and window apply

std::string text(Text id, const std::string& a = {}, const std::string& b = {}) {
    std::string s = g_words ? g_words(id, g_joined ? g_me.language : std::string()) : std::string();
    size_t at = 0;
    for (const std::string* arg : {&a, &b}) {
        at = s.find("%s", at);
        if (at == std::string::npos) break;
        s.replace(at, 2, *arg);
        at += arg->size();
    }
    return s;
}

// A nickname as it travels: no tabs or line ends (the game server's lines use them).
std::string clean_nick(const std::string& raw) {
    std::string out;
    for (unsigned char c : raw)
        if (c >= 0x20 && c != 0x7f) out.push_back(static_cast<char>(c));
    return out.empty() ? "?" : out.substr(0, 32);
}

int g_status_y = 330;

std::string percent(int done, int total) { return std::to_string(total > 0 ? done * 100 / total : 0) + "%"; }

// Fingerprint of the game's data, to check both players have the same game.
// Reading every file takes a moment, and they do not change while running.
uint64_t data_hash() {
    static const uint64_t h = hash_game_data();
    return h;
}

// --- Session ---------------------------------------------------------------------------------

// The lockstep, once both machines are at the same frame.
struct SessionState {
    bool active = false, host = false, desynced = false;
    sock::Link link;
    int delay = 2;
    int start = 0;  // first frame run together
    int guest_control = 0;
    std::map<int, InputFrame> mine, theirs;
    std::map<int, uint64_t> my_hashes, their_hashes;
    uint64_t last_heard = 0;
    int peer_done = -1, peer_total = 0;  // host: how far the guest got catching up (-1: done)
    std::string names[2];                // nicknames: host, guest
    uint64_t ping_sent = 0;              // when the last ping went out
    int ping_ms = -1;                    // round trip, smoothed (-1: none yet)
};
SessionState g;
bool g_replaying = false;  // catching up: the game's calls come from the host's past
bool g_guest_ended = false;  // a session this machine joined ended (guest_session_ended())

// What the game sees of sessions: active(), is_host(), guest_control(),
// player_name(). Every change goes into the journal, so a machine catching up
// sees, frame by frame, the sessions the host had back then (with other
// players), not its own.
using journal::kEventSession;
struct View {
    bool active = false, host = false;
    int guest_control = 0;
    std::string names[2];
};
View g_view;  // while replaying

void journal_session() {
    Writer w;
    w.num(static_cast<uint8_t>(g.active)).num(static_cast<uint8_t>(g.host)).num(static_cast<uint8_t>(g.guest_control));
    w.str(g.names[0]).str(g.names[1]);
    journal::add_event(kEventSession, w.v);
}

void replay_session(const std::vector<uint8_t>& data) {
    Reader r{data};
    View v;
    v.active = r.num<uint8_t>() != 0;
    v.host = r.num<uint8_t>() != 0;
    v.guest_control = r.num<uint8_t>();
    v.names[0] = r.str();
    v.names[1] = r.str();
    if (r.ok) g_view = std::move(v);
}

// Spectators (below): the host's broadcast of its session.
void start_broadcast(const std::string& server, const std::string& nick, const std::string& nick2,
                     const std::string& country2, const Listing& listing);
void end_broadcast();

void end_session(End why) {
    if (!g.active) return;
    if (!g.host) g_guest_ended = true;
    end_broadcast();
    if (g.link.open() && why != End::Lost) {
        g.link.send(Bye, {static_cast<uint8_t>(why)});
        for (int i = 0; i < 20 && g.link.has_pending_output() && g.link.pump(); ++i) SDL_Delay(5);
    }
    g.link.reset();
    if (why != End::Quit) overlay::notice(text(why == End::Desync ? Text::Desync : Text::ErrorLost));
    g.active = false;
    journal_session();
    g.mine.clear(), g.theirs.clear(), g.my_hashes.clear(), g.their_hashes.clear();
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
            g.peer_done = -1;  // the guest caught up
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
        case Progress: {
            const int done = static_cast<int>(r.num<uint32_t>()), total = static_cast<int>(r.num<uint32_t>());
            if (r.ok && g.peer_done >= 0) g.peer_done = done, g.peer_total = total;
            break;
        }
        case Ping: g.link.send(Pong, payload); break;
        case Pong: {
            const uint64_t sent = r.num<uint64_t>();
            if (!r.ok) break;
            const int rtt = static_cast<int>(now_ms() - sent);
            g.ping_ms = g.ping_ms < 0 ? rtt : (g.ping_ms * 3 + rtt) / 4;
            log_line("ping %d ms", rtt);
            break;
        }
        case Bye:
            // The other player closed the game (or saw the games stop matching).
            bye = !payload.empty() && payload[0] == static_cast<uint8_t>(End::Desync) ? End::Desync : End::Lost;
            break;
        default: break;
    }
}

// Moves messages both ways on `link`. Returns why the session must end, if it must.
std::optional<End> service(sock::Link& link) {
    // What already arrived counts even if the connection closed right after
    // (the other side's last hash and goodbye).
    const bool alive = link.pump();
    uint8_t type = 0;
    std::vector<uint8_t> payload;
    std::optional<End> bye;
    while (!bye && link.next_message(type, payload)) {
        g.last_heard = now_ms();
        handle_message(type, payload, bye);
    }
    if (g.desynced) return End::Desync;
    if (bye) return bye;
    // Still sending (the journal is large on a slow line) counts as alive.
    if (!alive || !link.open() || (now_ms() - g.last_heard > kTimeoutMs && !link.has_pending_output()))
        return End::Lost;
    return std::nullopt;
}

// --- Getting a session going -----------------------------------------------------------------

struct Setup {
    enum class Role { None, Host, Guest, Spectator } role = Role::None;
    enum class Step { Off, Waiting, Connecting, RelayGreeting, Handshake, Failed } step = Step::Off;
    std::string error;  // what Failed shows

    // Host: a listening socket and, optionally, a room in the game server's list.
    sock::Handle listener = sock::kInvalid;
    uint16_t port = kDefaultPort;
    std::string server;
    Listing listing;
    std::vector<std::string> addresses;
    std::string last_error;  // why the previous player could not join
    enum class Relay { None, Connecting, Greeting, Room, Failed } relay_state = Relay::None;
    sock::Link relay;
    std::string room;
    uint64_t next_server_ping = 0;
    std::string peer_nick;     // the other player's
    std::string peer_country;  // and their country

    // Guest (or spectator): where to.
    std::string address;  // what the screen calls it while connecting
    std::string target_host, room_code;
    std::string back_arg;  // spectator: once it is over
    uint16_t target_port = kDefaultPort;
    uint64_t connect_started = 0, retry_at = 0;

    // Both: the other player, once connected.
    sock::Link link;
    uint64_t deadline = 0;
    size_t seen = 0;
    int pongs = 0;
    std::vector<uint64_t> rtts;
    int guest_control = 0, delay = 2;
    std::optional<Catchup> catchup;  // guest: the host's game, received

    ~Setup() { sock::close(listener); }
    Setup() = default;
    Setup(const Setup&) = delete;
    Setup& operator=(const Setup&) = delete;
};
std::unique_ptr<Setup> s = std::make_unique<Setup>();
uint64_t g_catch_up_started = 0;

void fail(Text why, const std::string& detail = {}) {
    const Setup::Role role = s->role;
    s = std::make_unique<Setup>();
    s->role = role;
    s->step = Setup::Step::Failed;
    s->error = text(why, detail);
    log_line("failed: %s", s->error.c_str());
}

// Host: the player who was connecting could not join; wait for another one.
void rehost(const std::string& why) {
    const uint16_t port = s->port;
    const std::string server = s->server;
    const Listing listing = s->listing;
    s = std::make_unique<Setup>();
    host(port, server, listing);
    s->last_error = why;
    log_line("host: %s", why.c_str());
}

void enter_handshake() {
    s->step = Setup::Step::Handshake;
    s->deadline = now_ms() + kHandshakeMs;
    s->seen = 0;
    sock::close(s->listener);
    s->listener = sock::kInvalid;
    s->relay.reset();
    if (s->role == Setup::Role::Guest) {
        Writer w;
        w.num(kMagic).num(kProtocol).str(PIXPANG_BUILD_ID).num(data_hash()).num(static_cast<uint8_t>(g_me.control));
        w.str(clean_nick(g_me.nick)).str(g_country);
        s->link.send(Hello, w.v);
    }
}

void send_ping() {
    Writer w;
    w.num(static_cast<uint64_t>(now_ms()));
    s->link.send(Ping, w.v);
}

// Host: everything the guest needs to run the game up to now, and the session
// starts with the next frame.
void start_session() {
    // The median ping: a single slow one is usually a frame that took long
    // (loading something), not the line. The pings already wait a frame at
    // each end, like the input will.
    std::sort(s->rtts.begin(), s->rtts.end());
    const uint64_t rtt = s->rtts.empty() ? 0 : s->rtts[s->rtts.size() / 2];
    const int one_way = static_cast<int>(rtt / 2);
    const int delay = std::clamp((one_way + kFrameMs - 1) / kFrameMs + 1, 2, 12);
    const int start = journal::frames();
    Writer w;
    w.num(static_cast<uint32_t>(start)).num(static_cast<uint8_t>(delay)).num(static_cast<uint8_t>(s->guest_control));
    w.str(clean_nick(s->listing.nick));
    journal::write(w, journal::snapshot());
    s->link.send(Session, w.v);
    log_line("host: rtt %llu ms, delay %d frames, start at frame %d, %zu bytes", static_cast<unsigned long long>(rtt),
             delay, start, w.v.size());

    g = SessionState{};
    g.link = std::move(s->link);
    g.active = true;
    g.host = true;
    g.start = start;
    g.delay = delay;
    g.guest_control = s->guest_control;
    g.last_heard = now_ms();
    g.peer_done = 0, g.peer_total = start;
    g.names[0] = clean_nick(s->listing.nick);
    g.names[1] = s->peer_nick;
    journal_session();
    start_broadcast(s->server, g.names[0], g.names[1], s->peer_country, s->listing);
    s = std::make_unique<Setup>();
}

bool read_session(const std::vector<uint8_t>& payload) {
    Reader r{payload};
    Catchup c;
    c.start = static_cast<int>(r.num<uint32_t>());
    s->delay = r.num<uint8_t>();
    s->guest_control = r.num<uint8_t>();
    s->peer_nick = clean_nick(r.str());
    if (!journal::read(r, c.journal)) return false;
    log_line("guest: delay %d frames, catching up %d frames", s->delay, c.start);
    s->catchup = std::move(c);
    return true;
}

void host_step() {
    if (s->step == Setup::Step::Waiting) {
        std::string peer;
        if (s->listener != sock::kInvalid) {
            if (const sock::Handle h = sock::accept_tcp(s->listener, &peer); h != sock::kInvalid) {
                s->link = sock::Link(h);
                log_line("host: %s connected", peer.c_str());
                return enter_handshake();
            }
        }
        if (s->relay_state == Setup::Relay::Connecting) {
            const int st = sock::connect_state(s->relay.handle());
            if (st < 0) {
                s->relay_state = Setup::Relay::Failed;
            } else if (st > 0) {
                s->relay.send_line("PXSERVER 1 HOST\t" + clean_nick(s->listing.nick) + "\t" +
                                   std::to_string(s->listing.mode) + "\t" + std::to_string(s->listing.level) + "\t" +
                                   g_key + "\t" + g_country);
                s->relay_state = Setup::Relay::Greeting;
                s->next_server_ping = now_ms() + kServerPingMs;
            }
        }
        if (s->relay_state == Setup::Relay::Room && now_ms() >= s->next_server_ping) {
            s->relay.send_line("PING");
            s->next_server_ping = now_ms() + kServerPingMs;
        }
        if (s->relay_state == Setup::Relay::Greeting || s->relay_state == Setup::Relay::Room) {
            if (!s->relay.pump()) {
                s->relay_state = Setup::Relay::Failed;
            } else {
                std::string line;
                while (s->relay.next_line(line)) {
                    if (line.starts_with("ROOM ")) {
                        s->room = line.substr(5);
                        s->relay_state = Setup::Relay::Room;
                    } else if (line.starts_with("PEER")) {
                        s->peer_nick = clean_nick(line.size() > 5 ? line.substr(5) : std::string());
                        s->link = std::move(s->relay);
                        log_line("host: %s joined room %s", s->peer_nick.c_str(), s->room.c_str());
                        return enter_handshake();
                    } else if (line.starts_with("ERROR")) {
                        s->relay_state = Setup::Relay::Failed;
                        break;
                    }
                }
            }
        }
        if (s->relay_state == Setup::Relay::Failed) s->relay.reset();
        if (s->listener == sock::kInvalid && (s->relay_state == Setup::Relay::None || s->relay_state == Setup::Relay::Failed))
            fail(s->relay_state == Setup::Relay::Failed ? Text::ErrorServer : Text::ErrorPort, std::to_string(s->port));
        return;
    }
    if (s->step != Setup::Step::Handshake) return;
    if (!s->link.pump()) return rehost(text(Text::ErrorLost));  // the guest left before starting
    uint8_t type = 0;
    std::vector<uint8_t> payload;
    while (s->link.next_message(type, payload)) {
        Reader r{payload};
        if (type == Hello) {
            const uint32_t magic = r.num<uint32_t>();
            const uint16_t protocol = r.num<uint16_t>();
            const std::string build = r.str();
            const uint64_t data = r.num<uint64_t>();
            s->guest_control = r.num<uint8_t>() == 2 ? 2 : 0;
            const std::string nick = r.str();
            const std::string country = r.str();
            if (r.ok) s->peer_nick = clean_nick(nick), s->peer_country = country.substr(0, 2);
            const bool version_ok = r.ok && magic == kMagic && protocol == kProtocol && build == PIXPANG_BUILD_ID;
            if (!version_ok || data != data_hash()) {
                s->link.send(Reject, {static_cast<uint8_t>(version_ok ? BadData : BadVersion)});
                s->link.pump();
                return rehost(text(version_ok ? Text::ErrorData : Text::ErrorVersion));
            }
            send_ping();
        } else if (type == Pong) {
            const uint64_t rtt = now_ms() - r.num<uint64_t>();
            // The first one also times both programs warming up: it does not count.
            if (s->pongs > 0) s->rtts.push_back(rtt);
            log_line("host: ping %llu ms", static_cast<unsigned long long>(rtt));
            if (++s->pongs < kPings) send_ping();
            else return start_session();
        }
    }
}

void guest_step() {
    if (s->step == Setup::Step::Connecting) {
        if (s->retry_at) {
            if (now_ms() < s->retry_at) return;
            s->retry_at = 0;
            s->link = sock::Link(sock::connect_tcp(s->target_host, s->target_port));
        }
        const int st = s->link.handle() == sock::kInvalid ? -1 : sock::connect_state(s->link.handle());
        if (st == 0) return;
        if (st < 0) {
            // The host may be a moment away from listening: keep trying a little.
            if (now_ms() - s->connect_started > kConnectMs) return fail(Text::ErrorConnect, sock::last_error());
            s->link.reset();
            s->retry_at = now_ms() + 500;
            return;
        }
        if (s->role == Setup::Role::Spectator) {
            s->link.send_line("PXSERVER 1 WATCH\t" + s->room_code + "\t" + clean_nick(g_me.nick));
            s->step = Setup::Step::RelayGreeting;
        } else if (!s->room_code.empty()) {
            s->link.send_line("PXSERVER 1 JOIN\t" + s->room_code + "\t" + clean_nick(g_me.nick) + "\t" + g_key + "\t" +
                              g_country);
            s->step = Setup::Step::RelayGreeting;
        } else {
            return enter_handshake();
        }
    }
    if (s->step == Setup::Step::RelayGreeting) {
        if (!s->link.pump()) return fail(Text::ErrorServer);
        std::string line;
        while (s->link.next_line(line)) {
            if (line.starts_with("PEER")) return enter_handshake();
            if (line.starts_with("ERROR"))
                return fail(line.find("room") != std::string::npos ? Text::ErrorRoom : Text::ErrorServer);
        }
        return;
    }
    if (s->step != Setup::Step::Handshake || s->catchup) return;
    if (!s->link.pump()) return fail(Text::ErrorLost);
    uint8_t type = 0;
    std::vector<uint8_t> payload;
    while (s->link.next_message(type, payload)) {
        if (type == Reject) return fail(!payload.empty() && payload[0] == BadData ? Text::ErrorData : Text::ErrorVersion);
        if (type == Ping) s->link.send(Pong, payload);
        if (type == Session && s->role == Setup::Role::Guest) {
            if (!read_session(payload)) return fail(Text::ErrorLost);
            return;
        }
        if (type == Feed && s->role == Setup::Role::Spectator) {
            Reader r{payload};
            if (r.str() != PIXPANG_BUILD_ID) return fail(Text::ErrorVersion);  // its journal would not match here
            Catchup c;
            c.start = static_cast<int>(r.num<uint32_t>());
            if (!journal::read(r, c.journal)) return fail(Text::ErrorLost);
            c.spectating = true;
            c.back_arg = s->back_arg;
            log_line("spectator: watching from frame %d", c.start);
            s->catchup = std::move(c);
            return;
        }
    }
}

void draw_overlay() {
    std::vector<std::string> lines;
    if (g.active && g.host && g.peer_done >= 0) {
        lines.push_back(text(Text::PeerJoining, g.names[1], percent(g.peer_done, g.peer_total)));
    } else if (!g.active && !g_replaying) {
        switch (s->step) {
            case Setup::Step::Waiting:
                // Two addresses a line (at most three lines), so they fit on the screen.
                for (size_t i = 0; i < s->addresses.size() && i < 6; i += 2) {
                    std::string pair = s->addresses[i];
                    if (i + 1 < s->addresses.size()) pair += "  " + s->addresses[i + 1];
                    lines.push_back(i == 0 ? text(Text::YourAddress, pair) : pair);
                }
                if (s->listener == sock::kInvalid) lines.push_back(text(Text::ErrorPort, std::to_string(s->port)));
                if (!s->last_error.empty()) lines.push_back(s->last_error);
                if (s->relay_state == Setup::Relay::Connecting || s->relay_state == Setup::Relay::Greeting)
                    lines.push_back(text(Text::ServerConnecting));
                if (s->relay_state == Setup::Relay::Room)
                    lines.push_back(text(Text::Listed, clean_nick(s->listing.nick), s->room));
                if (s->relay_state == Setup::Relay::Failed) lines.push_back(text(Text::ErrorServer));
                break;
            case Setup::Step::Connecting:
            case Setup::Step::RelayGreeting:
            case Setup::Step::Handshake:
                lines.push_back(s->role == Setup::Role::Host ? text(Text::PeerConnecting) : text(Text::Connecting, s->address));
                break;
            case Setup::Step::Failed: lines.push_back(s->error); break;
            case Setup::Step::Off: break;
        }
    }
    if (!lines.empty()) overlay::lines(lines, g_status_y);
    // The round trip to the other player, small in the top right corner.
    if (g.active && g.ping_ms >= 0 && !(g.host && g.peer_done >= 0)) {
        const int ms = g.ping_ms;
        overlay::corner("Ping " + std::to_string(ms) + " ms", ms > 250 ? 0xffff5050u : ms > 150 ? 0xffffe040u : 0xffffffffu);
    }
}

// --net arguments, applied by start_from_args().
std::string g_arg_net, g_arg_server;

// The game server's list, asked for in the background.
struct ListRequest {
    sock::Link link;
    bool connected = false, announced = false;
    uint64_t started = 0;
    std::vector<Game> games;  // as they arrive
};
std::unique_ptr<ListRequest> g_list;
bool g_list_unreachable = false;  // refresh_games() had no server to ask
ListStatus g_list_status = ListStatus::Idle;
std::vector<Game> g_games;

using journal::kEventGames;

std::vector<uint8_t> encode_games(ListStatus status, const std::vector<Game>& games) {
    Writer w;
    w.num(static_cast<uint8_t>(status)).num(static_cast<uint32_t>(games.size()));
    for (const Game& game : games) {
        w.str(game.code).str(game.nick).num(static_cast<int32_t>(game.mode)).num(static_cast<int32_t>(game.level));
        w.num(static_cast<uint8_t>(game.playing)).str(game.nick2);
    }
    for (const Game& game : games) w.str(game.country).str(game.country2);  // (after: older journals end before them)
    return w.v;
}

void decode_games(const std::vector<uint8_t>& data) {
    Reader r{data};
    const auto status = static_cast<ListStatus>(r.num<uint8_t>());
    std::vector<Game> games;
    for (uint32_t i = 0, n = r.num<uint32_t>(); i < n && r.ok && i < 200; ++i) {
        Game game;
        game.code = r.str();
        game.nick = r.str();
        game.mode = r.num<int32_t>();
        game.level = r.num<int32_t>();
        game.playing = r.num<uint8_t>() != 0;
        game.nick2 = r.str();
        games.push_back(std::move(game));
    }
    if (r.ok && r.pos < data.size())
        for (Game& game : games) game.country = r.str(), game.country2 = r.str();
    if (!r.ok) return;
    g_list_status = status;
    g_games = std::move(games);
}

// What the game sees of the list changes here, at the start of a frame, and
// goes into the journal so a replay of the game sees the same.
void publish_games(ListStatus status, std::vector<Game> games) {
    g_list_status = status;
    g_games = std::move(games);
    journal::add_event(kEventGames, encode_games(g_list_status, g_games));
}

void list_step() {
    if (g_replaying || g.active) {
        // No list in a session (both games must see the same), nor while catching up.
        g_list.reset();
        g_list_unreachable = false;
        return;
    }
    if (g_list_unreachable) {
        g_list_unreachable = false;
        publish_games(ListStatus::Failed, {});
    }
    if (!g_list) return;
    ListRequest& q = *g_list;
    if (!q.announced) {
        q.announced = true;
        if (g_list_status != ListStatus::Ready) publish_games(ListStatus::Loading, g_games);  // the last list stays meanwhile
    }
    const auto give_up = [] {
        g_list.reset();
        publish_games(ListStatus::Failed, g_games);
    };
    if (now_ms() - q.started > 8000) return give_up();
    if (!q.connected) {
        const int st = q.link.handle() == sock::kInvalid ? -1 : sock::connect_state(q.link.handle());
        if (st < 0) return give_up();
        if (st == 0) return;
        q.connected = true;
        q.link.send_line("PXSERVER 1 LIST");
    }
    const bool alive = q.link.pump();
    std::string line;
    while (q.link.next_line(line)) {
        if (line == "END") {
            std::vector<Game> games = std::move(q.games);
            g_list.reset();
            publish_games(ListStatus::Ready, std::move(games));
            return;
        }
        const bool playing = line.starts_with("PLAYING\t");
        if (line.starts_with("GAME\t") || playing) {
            std::vector<std::string> f;
            for (size_t pos = line.find('\t') + 1;;) {
                const size_t tab = line.find('\t', pos);
                f.push_back(line.substr(pos, tab == std::string::npos ? std::string::npos : tab - pos));
                if (tab == std::string::npos) break;
                pos = tab + 1;
            }
            const auto country = [&f](size_t i) { return i < f.size() ? f[i].substr(0, 2) : std::string(); };
            if (playing && f.size() >= 5 && q.games.size() < 200)
                q.games.push_back({f[0], clean_nick(f[1]), std::atoi(f[3].c_str()), std::atoi(f[4].c_str()), true,
                                   clean_nick(f[2]), country(5), country(6)});
            else if (!playing && f.size() >= 4 && q.games.size() < 200)
                q.games.push_back({f[0], clean_nick(f[1]), std::atoi(f[2].c_str()), std::atoi(f[3].c_str()), false, {},
                                   country(4), {}});
        }
    }
    if (!alive) give_up();
}

// --- Spectators --------------------------------------------------------------------------------
// The host of a session with a game server lists it there, and opens a feed
// for each spectator: its journal so far, then every frame as it is played.

constexpr size_t kMaxFeedQueue = 8 << 20;  // a spectator this far behind is dropped
constexpr size_t kMaxViewers = 6;          // as the server

struct Viewer {
    sock::Link link;
    std::string id;
    bool connected = false, gone = false;
    size_t events = 0, hashes = 0;  // of the journal, sent
};
struct Broadcast {
    std::string server, live_line;
    sock::Link control;
    bool connected = false;
    uint64_t next_ping = 0;
    std::vector<std::unique_ptr<Viewer>> viewers;
};
std::unique_ptr<Broadcast> g_broadcast;
sock::Link g_feed;      // spectator: the host's feed
int g_feed_frames = 0;  // frames it brought so far

sock::Link connect_server(const std::string& server) {
    std::string name;
    uint16_t port = kDefaultServerPort;
    split_address(trim(server), name, port, kDefaultServerPort);
    return sock::Link(sock::connect_tcp(name, port));
}

void start_broadcast(const std::string& server, const std::string& nick, const std::string& nick2,
                     const std::string& country2, const Listing& listing) {
    if (trim(server).empty()) return;
    g_broadcast = std::make_unique<Broadcast>();
    g_broadcast->server = server;
    g_broadcast->live_line = "PXSERVER 1 LIVE\t" + nick + "\t" + nick2 + "\t" + std::to_string(listing.mode) + "\t" +
                             std::to_string(listing.level) + "\t" + g_key + "\t" + g_country + "\t" + country2;
    g_broadcast->control = connect_server(server);
}

void end_broadcast() {
    if (!g_broadcast) return;
    for (const auto& v : g_broadcast->viewers) {
        if (!v->connected) continue;
        v->link.send(Bye, {static_cast<uint8_t>(End::Quit)});
        v->link.flush();
    }
    g_broadcast.reset();
}

// The host, once per frame of a session: new spectators, and the old ones' connections.
void broadcast_step() {
    if (!g_broadcast) return;
    Broadcast& b = *g_broadcast;
    if (b.control.handle() != sock::kInvalid) {
        if (!b.connected) {
            const int st = sock::connect_state(b.control.handle());
            if (st < 0) {
                b.control.reset();
            } else if (st > 0) {
                b.connected = true;
                b.control.send_line(b.live_line);
                b.next_ping = now_ms() + kServerPingMs;
            }
        }
        if (b.connected) {
            if (now_ms() >= b.next_ping) {
                b.control.send_line("PING");
                b.next_ping = now_ms() + kServerPingMs;
            }
            const bool alive = b.control.pump();
            std::string line;
            while (b.control.next_line(line)) {
                if (!line.starts_with("VIEWER\t") || b.viewers.size() >= kMaxViewers) continue;
                auto v = std::make_unique<Viewer>();
                const size_t tab = line.find('\t', 7);
                v->id = line.substr(7, tab == std::string::npos ? std::string::npos : tab - 7);
                v->link = connect_server(b.server);
                if (v->link.handle() != sock::kInvalid) b.viewers.push_back(std::move(v));
            }
            if (!alive) b.control.reset();  // no new spectators; the ones watching go on
        }
    }
    for (const auto& v : b.viewers) {
        if (!v->connected) {
            const int st = sock::connect_state(v->link.handle());
            if (st < 0) v->gone = true;
            if (st <= 0) continue;
            // Its journal up to now: the frame about to run is the first it gets on its own.
            v->connected = true;
            v->link.send_line("PXSERVER 1 FEED\t" + v->id);
            const journal::Snapshot snap = journal::snapshot();
            Writer w;
            w.str(PIXPANG_BUILD_ID).num(static_cast<uint32_t>(journal::frames()));
            journal::write(w, snap);
            v->link.send(Feed, w.v);
            v->events = snap.events.size();
            v->hashes = snap.hashes.size();
            log_line("host: spectator %s, %zu bytes", v->id.c_str(), w.v.size());
        }
        if (!v->link.pump() || v->link.queued() > kMaxFeedQueue) v->gone = true;
        v->link.take_input();  // the server's PEER line: nothing else comes from a spectator
    }
    std::erase_if(b.viewers, [](const std::unique_ptr<Viewer>& v) { return v->gone; });
}

// The list, as a run starts: none, and nothing on its way.
void forget_games() {
    g_list.reset();
    g_list_unreachable = false;
    g_list_status = ListStatus::Idle;
    g_games.clear();
}

}  // namespace

// --- The game's calls ----------------------------------------------------------------------------

void host(uint16_t port, const std::string& server, const Listing& listing) {
    if (g_replaying || g.active) return;
    if (!sock::startup()) return;
    s = std::make_unique<Setup>();
    s->role = Setup::Role::Host;
    s->step = Setup::Step::Waiting;
    s->port = port;
    s->server = trim(server);
    s->listing = listing;
    s->listener = sock::listen_tcp(port);
    s->addresses = sock::local_addresses();
    if (!s->server.empty()) {
        std::string relay_host;
        uint16_t relay_port = kDefaultServerPort;
        split_address(s->server, relay_host, relay_port, kDefaultServerPort);
        s->relay = sock::Link(sock::connect_tcp(relay_host, relay_port));
        s->relay_state = s->relay.handle() == sock::kInvalid ? Setup::Relay::Failed : Setup::Relay::Connecting;
    }
    log_line("host: waiting on port %u%s", port, s->listener == sock::kInvalid ? " (port in use)" : "");
}

void join(const std::string& target, const std::string& server, const Me& me, const std::string& label) {
    if (g_replaying || g.active) return;
    if (!sock::startup()) return;
    s = std::make_unique<Setup>();
    s->role = Setup::Role::Guest;
    g_me = me;
    const std::string t = trim(target);
    if (is_room_code(t)) {
        if (trim(server).empty()) return fail(Text::ErrorNoServer);
        s->room_code = t;
        for (char& c : s->room_code) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        split_address(trim(server), s->target_host, s->target_port, kDefaultServerPort);
    } else {
        split_address(t, s->target_host, s->target_port, kDefaultPort);
    }
    s->address = label.empty() ? s->target_host + ":" + std::to_string(s->target_port) : label;
    s->step = Setup::Step::Connecting;
    s->connect_started = now_ms();
    s->link = sock::Link(sock::connect_tcp(s->target_host, s->target_port));
    log_line("guest: connecting to %s%s", s->address.c_str(), s->room_code.empty() ? "" : (" room " + s->room_code).c_str());
}

void spectate(const std::string& code, const std::string& server, const Me& me, const std::string& label,
              const std::string& back_arg) {
    if (g_replaying || g.active) return;
    if (!sock::startup()) return;
    s = std::make_unique<Setup>();
    s->role = Setup::Role::Spectator;
    g_me = me;
    if (trim(server).empty()) return fail(Text::ErrorNoServer);
    s->room_code = trim(code);
    s->back_arg = back_arg;
    split_address(trim(server), s->target_host, s->target_port, kDefaultServerPort);
    s->address = label.empty() ? s->room_code : label;
    s->step = Setup::Step::Connecting;
    s->connect_started = now_ms();
    s->link = sock::Link(sock::connect_tcp(s->target_host, s->target_port));
    log_line("spectator: watching %s", s->room_code.c_str());
}

void cancel() {
    if (g_replaying) return;
    s = std::make_unique<Setup>();
}

Status status() {
    if (g.active) return Status::Active;
    switch (s->step) {
        case Setup::Step::Off: return Status::Idle;
        case Setup::Step::Waiting: return Status::Waiting;
        case Setup::Step::Failed: return Status::Failed;
        default: return s->role == Setup::Role::Host ? Status::Waiting : Status::Connecting;
    }
}

void refresh_games(const std::string& server) {
    // Nothing the game sees changes here (it is in the middle of a frame):
    // list_step() makes the changes at the start of the next one.
    if (g_list || g_replaying || g.active) return;
    const std::string where = trim(server);
    if (where.empty() || !sock::startup()) {
        g_list_unreachable = true;
        return;
    }
    std::string name;
    uint16_t port = kDefaultServerPort;
    split_address(where, name, port, kDefaultServerPort);
    g_list = std::make_unique<ListRequest>();
    g_list->link = sock::Link(sock::connect_tcp(name, port));
    g_list->started = now_ms();
}

ListStatus games_status() { return g_list_status; }
const std::vector<Game>& games() { return g_games; }

const std::string& player_name(int player) { return (g_replaying ? g_view.names : g.names)[player == 0 ? 0 : 1]; }

void set_status_place(int y) { g_status_y = y; }
int status_place() { return g_status_y; }

void set_words(std::string (*words)(Text, const std::string&)) {
    g_words = words;
    static bool added = false;
    if (!added) overlay::add_layer(draw_overlay);
    added = true;
}

// --- Engine side ---------------------------------------------------------------------------------

void take_args(std::vector<std::string>& args) {
    std::vector<std::string> rest;
    for (size_t i = 0; i < args.size(); ++i) {
        const bool has_value = i + 1 < args.size();
        if (args[i] == "--net" && has_value) g_arg_net = args[++i];
        else if (args[i] == "--net-server" && has_value) g_arg_server = args[++i];
        else if (args[i] == "--net-log" && has_value) g_log_path = args[++i];
        else rest.push_back(args[i]);
    }
    args = std::move(rest);
    if (!g_log_path.empty() && !g_log) {
#ifdef _WIN32
        if (fopen_s(&g_log, g_log_path.c_str(), "w") != 0) g_log = nullptr;
#else
        g_log = std::fopen(g_log_path.c_str(), "w");
#endif
    }
}

void start_from_args() {
    if (g_arg_net == "host" || g_arg_net.starts_with("host:")) {
        host(g_arg_net.size() > 5 ? static_cast<uint16_t>(std::atoi(g_arg_net.c_str() + 5)) : kDefaultPort, g_arg_server,
             Listing{"host", 1, 0});
    } else if (g_arg_net.starts_with("join:")) {
        Me me;
        me.nick = "guest";
        join(g_arg_net.substr(5), g_arg_server, me);
    }
}

std::optional<Catchup> poll() {
    list_step();
    if (g.active || g_replaying) return std::nullopt;
    // --net host keeps waiting for players, one session after another.
    if (s->step == Setup::Step::Off && (g_arg_net == "host" || g_arg_net.starts_with("host:"))) start_from_args();
    if (s->role == Setup::Role::Host) host_step();
    if (s->role == Setup::Role::Guest || s->role == Setup::Role::Spectator) guest_step();
    if (s->link.open()) {
        s->link.flush();  // what the steps queued (a pong waiting would add to the ping)
        // A large session keeps arriving for a while: only silence counts.
        if (const size_t n = s->link.buffered(); n != s->seen) s->seen = n, s->deadline = now_ms() + kHandshakeMs;
    }
    if (s->step == Setup::Step::Handshake && now_ms() > s->deadline) {
        if (s->role == Setup::Role::Host) rehost(text(Text::ErrorLost));
        else fail(Text::ErrorLost);
    }
    if (s->catchup) {
        g_replaying = true;
        g_view = View{};  // the host's game starts with no session
        g_joined = true;
        // The host's game starts with no list: its own events bring it.
        forget_games();
        g_catch_up_started = now_ms();
        Catchup c = std::move(*s->catchup);
        s->catchup.reset();
        if (c.spectating) {
            g_feed = std::move(s->link);
            g_feed_frames = c.journal.frames();
        }
        return c;
    }
    return std::nullopt;
}

bool catching_up(int done, int total, bool& quit) {
    quit = false;
    SDL_Event e;
    while (SDL_PollEvent(&e))
        if (e.type == SDL_EVENT_QUIT) quit = true;
    if (quit) {
        s = std::make_unique<Setup>();
        g_replaying = false;
        return false;
    }
    // The host's first inputs may already be here: they wait in the session.
    std::optional<End> bye;
    const bool alive = s->link.pump();
    uint8_t type = 0;
    std::vector<uint8_t> payload;
    while (!bye && s->link.next_message(type, payload)) handle_message(type, payload, bye);
    if (!alive || bye) {
        overlay::notice(text(Text::ErrorLost));
        s = std::make_unique<Setup>();
        g_replaying = false;
        g.theirs.clear();
        return false;
    }
    Writer w;
    w.num(static_cast<uint32_t>(done)).num(static_cast<uint32_t>(total));
    s->link.send(Progress, w.v);
    s->link.flush();
    overlay::page({text(Text::Joining, s->peer_nick, percent(done, total))});
    return true;
}

void apply_event(const journal::Event& e) {
    if (e.kind == kEventGames) decode_games(e.data);
    if (e.kind == kEventSession) replay_session(e.data);
}

void catch_up_failed() {
    if (s->link.open()) {
        s->link.send(Bye, {static_cast<uint8_t>(End::Desync)});
        s->link.flush();
    }
    overlay::notice(text(Text::Desync));
    log_line("catch-up did not match the host's game");
    s = std::make_unique<Setup>();
    g_replaying = false;
    g.theirs.clear();
}

void begin(int frame) {
    std::map<int, InputFrame> early = std::move(g.theirs);
    const int delay = s->delay, control = s->guest_control;
    g = SessionState{};
    g.link = std::move(s->link);
    g.active = true;
    g.host = false;
    g.start = frame;
    g.delay = delay;
    g.guest_control = control;
    g.theirs = std::move(early);
    g.last_heard = now_ms();
    g.names[0] = s->peer_nick;
    g.names[1] = clean_nick(g_me.nick);
    journal_session();
    s = std::make_unique<Setup>();
    g_replaying = false;
    log_line("guest: caught up in %llu ms, playing from frame %d",
             static_cast<unsigned long long>(now_ms() - g_catch_up_started), frame);
}

void begin_replay() {
    end_session(End::Quit);
    s = std::make_unique<Setup>();
    g_replaying = true;
    g_view = View{};
    forget_games();
}

void end_replay() {
    g_feed.reset();
    g_replaying = false;
    g_view = View{};
    g_joined = false;  // the new run is this machine's own, with its own options
    forget_games();
}

const char* build_id() { return PIXPANG_BUILD_ID; }

bool guest_session_ended() {
    if (!g_guest_ended) return false;
    g_guest_ended = false;
    g_joined = false;  // the new run is this machine's own, with its own options
    forget_games();
    return true;
}

void set_identity(const std::string& key, const std::string& country) {
    g_key = clean_nick(key);
    g_country = country.size() == 2 ? country : std::string();
}
const std::string& own_key() { return g_key; }
const std::string& own_country() { return g_country; }

std::string system_country() {
    const auto two_letters = [](std::string c) {
        if (c.size() != 2 || !std::isalpha(static_cast<unsigned char>(c[0])) || !std::isalpha(static_cast<unsigned char>(c[1])))
            return std::string();
        for (char& ch : c) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        return c;
    };
#ifdef _WIN32
    // The region in Windows' settings (the language may be another country's).
    constexpr unsigned long kGeoClassNation = 16, kGeoIso2 = 4;
    wchar_t iso[8] = {};
    if (GetGeoInfoW(GetUserGeoID(kGeoClassNation), kGeoIso2, iso, 8, 0) > 0) {
        std::string c;
        for (const wchar_t* p = iso; *p && c.size() < 3; ++p) c.push_back(static_cast<char>(*p));
        if (const std::string out = two_letters(c); !out.empty()) return out;
    }
#endif
    // Elsewhere the locale's (LANG=es_AR.UTF-8).
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    std::string out;
    for (int i = 0; locales && i < count && out.empty(); ++i)
        if (locales[i]->country) out = two_letters(locales[i]->country);
    SDL_free(locales);
    return out;
}

bool spectate_more(journal::Snapshot& j, int& added) {
    added = 0;
    if (g_feed.handle() == sock::kInvalid) return false;
    const bool alive = g_feed.pump();
    uint8_t type = 0;
    std::vector<uint8_t> payload;
    bool over = false;
    while (!over && g_feed.next_message(type, payload)) {
        Reader r{payload};
        if (type == FeedStep) {
            const int frame = static_cast<int>(r.num<uint32_t>());
            journal::Step step;
            step.first = r.frame();
            step.second = r.frame();
            step.elapsed = r.num<uint16_t>();
            if (!r.ok || frame != g_feed_frames) {
                over = true;  // not the next frame: it cannot go on
                break;
            }
            if (!j.runs.empty() && j.runs.back().step == step) ++j.runs.back().count;
            else j.runs.push_back({step, 1});
            ++g_feed_frames;
            ++added;
        } else if (type == FeedEvent) {
            journal::Event e;
            e.frame = static_cast<int>(r.num<uint32_t>());
            e.kind = r.num<uint8_t>();
            e.data = r.bytes();
            if (r.ok) j.events.push_back(std::move(e));
        } else if (type == FeedHash) {
            const uint32_t i = r.num<uint32_t>();
            const uint64_t h = r.num<uint64_t>();
            if (r.ok && i == j.hashes.size()) j.hashes.push_back(h);
        } else if (type == Bye) {
            over = true;
        }
    }
    if (over || !alive) {
        g_feed.reset();
        return false;
    }
    return true;
}

void fed() {
    if (!g_broadcast || g_broadcast->viewers.empty() || journal::runs().empty()) return;
    const journal::Step& step = journal::runs().back().step;
    const uint32_t frame = static_cast<uint32_t>(journal::frames() - 1);
    const std::vector<journal::Event>& events = journal::events();
    const std::vector<uint64_t>& hashes = journal::hashes();
    for (const auto& v : g_broadcast->viewers) {
        if (!v->connected || v->gone) continue;
        for (; v->events < events.size(); ++v->events) {
            const journal::Event& e = events[v->events];
            Writer w;
            w.num(static_cast<uint32_t>(e.frame)).num(e.kind).bytes(e.data);
            v->link.send(FeedEvent, w.v);
        }
        Writer w;
        w.num(frame).frame(step.first).frame(step.second).num(step.elapsed);
        v->link.send(FeedStep, w.v);
        for (; v->hashes < hashes.size(); ++v->hashes) {
            Writer h;
            h.num(static_cast<uint32_t>(v->hashes)).num(hashes[v->hashes]);
            v->link.send(FeedHash, h.v);
        }
        if (!v->link.flush()) v->gone = true;
    }
}

bool active() { return g_replaying ? g_view.active : g.active; }
bool is_host() { return g_replaying ? g_view.host : g.host; }
bool replaying() { return g_replaying; }
int guest_control() { return g_replaying ? g_view.guest_control : g.guest_control; }
const std::string& own_language() {
    static const std::string none;
    return g_joined ? g_me.language : none;
}
std::optional<bool> own_fullscreen() {
    if (!g_joined) return std::nullopt;
    return !g_me.window;
}

bool exchange(int frame, const InputFrame& local, InputFrame& first, InputFrame& second, bool& quit) {
    quit = false;
    if (!g.active) return false;
    if (g.host) broadcast_step();
    const int ahead = frame + g.delay;
    g.mine[ahead] = local;
    Writer w;
    w.num(static_cast<uint32_t>(ahead)).frame(local);
    g.link.send(Input, w.v);
    // Once a second, for the ping shown in the corner (not while the guest is
    // still catching up: it answers on another connection then).
    if (const uint64_t now = now_ms(); now - g.ping_sent >= 1000 && !(g.host && g.peer_done >= 0)) {
        g.ping_sent = now;
        Writer p;
        p.num(now);
        g.link.send(Ping, p.v);
    }

    const bool first_frames = frame < g.start + g.delay;  // nobody's input reached them
    uint64_t drawn_at = now_ms();
    for (;;) {
        if (const std::optional<End> why = service(g.link)) {
            end_session(*why);
            return false;
        }
        if (first_frames || g.theirs.contains(frame)) break;
        SDL_PumpEvents();
        if (SDL_HasEvent(SDL_EVENT_QUIT)) {
            quit = true;
            end_session(End::Quit);
            return false;
        }
        // The host waits here while the guest catches up: keep showing how far it got.
        if (now_ms() - drawn_at > 100) {
            render::draw_frame();
            drawn_at = now_ms();
        }
        sock::wait_readable({g.link.handle()}, 2);
    }

    InputFrame mine, theirs;
    if (!first_frames) {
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
    log_line("%d %016llx", frame, static_cast<unsigned long long>(hash));
    if (!g.active || frame % journal::kHashEvery) return;
    g.my_hashes[frame] = hash;
    Writer w;
    w.num(static_cast<uint32_t>(frame)).num(hash);
    g.link.send(Hash, w.v);
    compare_hash(frame);
}

void shutdown() {
    end_session(End::Quit);
    g_feed.reset();
    s = std::make_unique<Setup>();
    g_list.reset();
    if (g_log) std::fclose(g_log);
    g_log = nullptr;
}

}  // namespace fx::net
