// pixpang-server: where online PiX Pang games meet. Hosts open a room and it
// shows in the list every player's Online screen asks for; whoever picks it
// joins through here, so nobody has to open ports and nobody sees anyone
// else's address. Once two players are paired the server just passes bytes
// between them without looking at them.
//
//   pixpang-server [port]          (default 7778)
//
// Protocol: one text line from the client ('\t' between fields), then:
//   PXSERVER 1 HOST <nick> <mode> <level>   ROOM <code>, then PEER <guest's nick> when someone joins;
//                                           the host sends PING lines while it waits
//   PXSERVER 1 LIST                         GAME <code> <nick> <mode> <level> per open room, END
//   PXSERVER 1 JOIN <code> <nick>           PEER <host's nick>  (or ERROR room)
// After PEER the connection carries the game's own messages, untouched.
//
// Built to run unattended for months: every connection has a timeout in every
// state, memory per connection is bounded (a side that sends faster than the
// other reads simply stops being read; TCP slows it down), and connections per
// address and in total are capped.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <list>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "engine/socket.hpp"

#if defined(_WIN32) && defined(_DEBUG)
#include <crtdbg.h>
#endif
#ifdef __GLIBC__
#include <malloc.h>  // malloc_trim
#endif

namespace {

using namespace fx;
using Clock = std::chrono::steady_clock;
using std::chrono::seconds;

constexpr size_t kMaxClients = 500;         // stays well under the default 1024 open files
constexpr int kMaxPerAddress = 8;           // connections from one address
constexpr int kMaxRoomsPerAddress = 3;
constexpr size_t kMaxLine = 512;            // before the game's messages start
constexpr size_t kReadChunk = 64 * 1024;    // per connection and turn
constexpr size_t kHighWater = 256 * 1024;   // queued for a player: stop reading the other one
constexpr auto kGreetingTimeout = seconds(10);
constexpr auto kHostTimeout = seconds(45);  // a waiting host pings every 15 s
constexpr auto kPairTimeout = seconds(120); // nothing either way
constexpr auto kListTimeout = seconds(10);
constexpr size_t kNickBytes = 32;

struct Client {
    sock::Link link;
    std::string address;
    enum class State { Greeting, Hosting, Paired, Closing } state = State::Greeting;
    std::string room;  // hosting: its code
    std::string nick;
    int mode = 0, level = 0;
    Client* peer = nullptr;
    Clock::time_point since = Clock::now(), heard = Clock::now();
    bool hangs_up = false;  // close once its output has gone (LIST answers, errors, partner gone)
};

std::list<Client> g_clients;
std::map<std::string, Client*> g_rooms;  // code -> the host waiting in it
std::vector<std::string> g_room_order;   // codes, oldest first (the list's order)
std::map<std::string, int> g_per_address;
std::mt19937 g_rng(std::random_device{}());
volatile std::sig_atomic_t g_stop = 0;  // SIGINT / SIGTERM: close everything and exit

void on_signal(int) { g_stop = 1; }

void note(const char* fmt, auto... args) {
    std::printf(fmt, args...);
    std::printf("\n");
    std::fflush(stdout);
}

std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> out;
    size_t pos = 0;
    for (;;) {
        const size_t tab = line.find('\t', pos);
        out.push_back(line.substr(pos, tab == std::string::npos ? std::string::npos : tab - pos));
        if (tab == std::string::npos) return out;
        pos = tab + 1;
    }
}

// What other players will read: no control characters, a sane length, and a
// UTF-8 sequence never cut in half.
std::string clean_nick(const std::string& raw) {
    std::string out;
    for (unsigned char c : raw)
        if (c >= 0x20 && c != 0x7f) out.push_back(static_cast<char>(c));
    if (out.size() > kNickBytes) {
        out.resize(kNickBytes);
        while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xc0) == 0x80) out.pop_back();
        if (!out.empty() && static_cast<unsigned char>(out.back()) >= 0xc0) out.pop_back();
    }
    const size_t a = out.find_first_not_of(' '), b = out.find_last_not_of(' ');
    out = a == std::string::npos ? std::string() : out.substr(a, b - a + 1);
    return out.empty() ? "?" : out;
}

int small_number(const std::string& s) { return std::clamp(std::atoi(s.c_str()), 0, 999); }

std::string new_code() {
    static constexpr char kLetters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";  // nothing that looks alike
    for (;;) {
        std::string code;
        for (int i = 0; i < 4; ++i) code += kLetters[g_rng() % (sizeof kLetters - 1)];
        if (!g_rooms.contains(code)) return code;
    }
}

int rooms_of(const std::string& address) {
    int n = 0;
    for (const auto& [code, host] : g_rooms) n += host->address == address;
    return n;
}

void refuse(Client& c, const char* why) {
    c.link.send_line(std::string("ERROR ") + why);
    c.hangs_up = true;
}

void greet(Client& c, const std::string& line) {
    const std::vector<std::string> f = fields(line);
    const std::string& command = f[0];
    if (command == "PXSERVER 1 LIST") {
        for (const std::string& code : g_room_order) {
            const Client& host = *g_rooms.at(code);
            c.link.send_line("GAME\t" + code + "\t" + host.nick + "\t" + std::to_string(host.mode) + "\t" +
                             std::to_string(host.level));
        }
        c.link.send_line("END");
        c.hangs_up = true;
    } else if (command == "PXSERVER 1 HOST" && f.size() >= 4) {
        if (rooms_of(c.address) >= kMaxRoomsPerAddress) return refuse(c, "too many rooms");
        c.nick = clean_nick(f[1]);
        c.mode = small_number(f[2]);
        c.level = small_number(f[3]);
        c.room = new_code();
        c.state = Client::State::Hosting;
        g_rooms[c.room] = &c;
        g_room_order.push_back(c.room);
        c.link.send_line("ROOM " + c.room);
        note("%s abre la sala %s", c.address.c_str(), c.room.c_str());
    } else if (command == "PXSERVER 1 JOIN" && f.size() >= 3) {
        std::string code = f[1];
        for (char& ch : code) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        const auto it = g_rooms.find(code);
        if (it == g_rooms.end()) return refuse(c, "room");
        Client& host = *it->second;
        host.link.take_input();  // half a PING at most: the game's bytes start after PEER
        g_rooms.erase(it);
        std::erase(g_room_order, code);
        c.nick = clean_nick(f[2]);
        host.peer = &c, c.peer = &host;
        host.state = c.state = Client::State::Paired;
        host.heard = c.heard = Clock::now();
        host.link.send_line("PEER\t" + c.nick);
        c.link.send_line("PEER\t" + host.nick);
        note("%s entra en la sala %s", c.address.c_str(), code.c_str());
    } else {
        c.state = Client::State::Closing;  // not a PiX Pang
    }
}

// One turn for a connection that had something to say (or bytes to send).
void serve(Client& c, bool readable) {
    if (c.state == Client::State::Paired && c.peer) {
        // Only read while the other side keeps up; otherwise just send.
        const bool ok = readable && c.peer->link.queued() < kHighWater ? c.link.pump(kReadChunk) : c.link.flush();
        // What arrived goes on even when the connection closed right after it
        // (a player's goodbye).
        std::vector<uint8_t> bytes = c.link.take_input();
        if (!bytes.empty()) {
            c.heard = c.peer->heard = Clock::now();
            c.peer->link.send_raw(bytes);
            c.peer->link.flush();
        }
        if (!ok) c.state = Client::State::Closing;
        return;
    }
    if (!(readable ? c.link.pump(kReadChunk) : c.link.flush())) {
        c.state = Client::State::Closing;
        return;
    }
    if (c.hangs_up) {
        c.link.take_input();  // nothing more to hear from it
        if (!c.link.has_pending_output()) c.state = Client::State::Closing;
        return;
    }
    std::string line;
    while (c.state != Client::State::Closing && !c.hangs_up && c.link.next_line(line)) {
        c.heard = Clock::now();
        if (c.state == Client::State::Greeting) greet(c, line);
        else if (c.state == Client::State::Hosting && line != "PING") c.state = Client::State::Closing;
        if (c.state == Client::State::Paired) {
            // Whatever came after the JOIN line already belongs to the game.
            if (std::vector<uint8_t> rest = c.link.take_input(); !rest.empty()) {
                c.peer->link.send_raw(rest);
                c.peer->link.flush();
            }
            return;
        }
    }
    if (c.link.buffered() > kMaxLine) c.state = Client::State::Closing;  // a line that never ends
}

void check_timeouts(Client& c, Clock::time_point now) {
    if (c.state == Client::State::Closing) return;
    bool late = false;
    if (c.hangs_up) late = now - c.since > kListTimeout;
    else if (c.state == Client::State::Greeting) late = now - c.since > kGreetingTimeout;
    else if (c.state == Client::State::Hosting) late = now - c.heard > kHostTimeout;
    else if (c.state == Client::State::Paired) late = now - c.heard > kPairTimeout;
    if (late) c.state = Client::State::Closing;
}

// Closed connections take their room, or their partner, with them.
void sweep() {
    for (auto it = g_clients.begin(); it != g_clients.end();) {
        Client& c = *it;
        if (c.state != Client::State::Closing) {
            ++it;
            continue;
        }
        if (const auto room = g_rooms.find(c.room); room != g_rooms.end() && room->second == &c) {
            g_rooms.erase(room);
            std::erase(g_room_order, c.room);
            note("sala %s cerrada", c.room.c_str());
        }
        if (c.peer) {
            // The one left behind still gets what was on its way (the other's
            // goodbye) before its connection closes too.
            Client& left = *c.peer;
            left.peer = nullptr;
            left.hangs_up = true;
            left.since = Clock::now();
            if (!left.link.flush() || !left.link.has_pending_output()) left.state = Client::State::Closing;
            note("partida terminada (%s)", c.address.c_str());
        }
        if (--g_per_address[c.address] <= 0) g_per_address.erase(c.address);
        // Read what it still sent first: closing with unread bytes resets the
        // connection, and a reset can throw away what was just sent to it.
        c.link.pump(kReadChunk);
        it = g_clients.erase(it);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const uint16_t port = argc > 1 ? static_cast<uint16_t>(std::atoi(argv[1])) : 7778;
#if defined(_WIN32) && defined(_DEBUG)
    // Debug builds (testing): the heap checks itself every 128 allocations.
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_CHECK_EVERY_128_DF);
#endif
#ifndef _WIN32
    std::signal(SIGPIPE, SIG_IGN);
#endif
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);
    if (!sock::startup()) return 1;
    const sock::Handle listener = sock::listen_tcp(port, sock::kLongBacklog);  // bursts of players are not refused
    if (listener == sock::kInvalid) {
        std::fprintf(stderr, "No se pudo escuchar en el puerto %u: %s\n", port, sock::last_error().c_str());
        return 1;
    }
    note("pixpang-server escuchando en el puerto %u", port);

    std::vector<sock::Watch> watches;
    std::vector<Client*> watched;
    auto pause_accepting_until = Clock::now();
    while (!g_stop) {
        const bool accepting = Clock::now() >= pause_accepting_until;
        watches.clear();
        watched.clear();
        if (accepting) watches.push_back({listener, true, false});
        for (Client& c : g_clients) {
            sock::Watch w;
            w.h = c.link.handle();
            w.read = !(c.state == Client::State::Paired && c.peer && c.peer->link.queued() >= kHighWater);
            w.write = c.link.has_pending_output();
            watches.push_back(w);
            watched.push_back(&c);
        }
        sock::poll(watches, 1000);

        if (accepting && watches[0].readable) {
            std::string address;
            for (int n = 0; n < 64; ++n) {
                const sock::Handle h = sock::accept_tcp(listener, &address);
                if (h == sock::kInvalid) {
                    // Out of descriptors (or similar) with a connection still waiting:
                    // do not spin on it, try again in a moment.
                    if (sock::accept_failed()) pause_accepting_until = Clock::now() + seconds(1);
                    break;
                }
                if (g_clients.size() >= kMaxClients || g_per_address[address] >= kMaxPerAddress) {
                    sock::close(h);
                    if (g_per_address[address] == 0) g_per_address.erase(address);
                    continue;
                }
                Client& c = g_clients.emplace_back();
                c.link = sock::Link(h);
                c.address = address;
                ++g_per_address[address];
            }
        }

        const size_t first = accepting ? 1 : 0;
        for (size_t i = 0; i < watched.size(); ++i) {
            Client& c = *watched[i];
            const sock::Watch& w = watches[first + i];
            if (c.state == Client::State::Closing) continue;  // its partner left this turn
            if (w.failed) {
                c.state = Client::State::Closing;
                continue;
            }
            if (w.readable || w.writable) serve(c, w.readable);
        }
        const auto now = Clock::now();
        for (Client& c : g_clients) check_timeouts(c, now);
        const bool was_busy = !g_clients.empty();
        sweep();
#ifdef __GLIBC__
        // Nobody left: hand the memory the last burst used back to the system
        // (glibc keeps freed pages otherwise, and the server lives for months).
        if (was_busy && g_clients.empty()) malloc_trim(0);
#endif
    }
    note("cerrando (%zu conexiones abiertas)", g_clients.size());
    g_rooms.clear();
    g_room_order.clear();
    g_clients.clear();
    g_per_address.clear();
    sock::close(listener);
    return 0;
}
