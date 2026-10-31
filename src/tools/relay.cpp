// pixpang-relay: meeting point for online PiX Pang games, for when neither
// player can accept connections (no port forwarding). The host asks for a room
// and gets a short code; the guest joins with that code; from then on the
// relay passes bytes between them without looking at them.
//
//   pixpang-relay [port]          (default 7778)
//
// Protocol, one text line each before the bytes start flowing:
//   client: PXRELAY 1 HOST        server: ROOM <code>  ... later: PEER
//   client: PXRELAY 1 JOIN <code> server: PEER  (or ERROR no such room)
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <list>
#include <map>
#include <random>
#include <string>

#include "engine/socket.hpp"

namespace {

using namespace fx;

constexpr size_t kMaxClients = 60;

struct Client {
    sock::Link link;
    std::string address;
    enum class State { Greeting, Hosting, Paired, Closing } state = State::Greeting;
    std::string room;
    Client* peer = nullptr;
    std::chrono::steady_clock::time_point since = std::chrono::steady_clock::now();
};

std::string new_code(const std::map<std::string, Client*>& rooms) {
    static std::mt19937 rng(std::random_device{}());
    static constexpr char kLetters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";  // nothing that looks alike
    for (;;) {
        std::string code;
        for (int i = 0; i < 4; ++i) code += kLetters[rng() % (sizeof kLetters - 1)];
        if (!rooms.contains(code)) return code;
    }
}

void log(const char* fmt, const std::string& a, const std::string& b = {}) {
    std::printf(fmt, a.c_str(), b.c_str());
    std::printf("\n");
    std::fflush(stdout);
}

}  // namespace

int main(int argc, char** argv) {
    const uint16_t port = argc > 1 ? static_cast<uint16_t>(std::atoi(argv[1])) : 7778;
    if (!sock::startup()) return 1;
    const sock::Handle listener = sock::listen_tcp(port);
    if (listener == sock::kInvalid) {
        std::fprintf(stderr, "No se pudo escuchar en el puerto %u: %s\n", port, sock::last_error().c_str());
        return 1;
    }
    std::printf("pixpang-relay escuchando en el puerto %u\n", port);
    std::fflush(stdout);

    std::list<Client> clients;
    std::map<std::string, Client*> rooms;
    for (;;) {
        std::vector<sock::Handle> handles{listener};
        for (const Client& c : clients) handles.push_back(c.link.handle());
        sock::wait_readable(handles, 50);

        std::string address;
        for (sock::Handle h; (h = sock::accept_tcp(listener, &address)) != sock::kInvalid;) {
            if (clients.size() >= kMaxClients) {  // what select() can watch
                sock::close(h);
                continue;
            }
            Client& c = clients.emplace_back();
            c.link = sock::Link(h);
            c.address = address;
        }

        for (Client& c : clients) {
            if (!c.link.pump()) {
                c.state = Client::State::Closing;
                continue;
            }
            if (c.state == Client::State::Greeting) {
                std::string line;
                if (c.link.next_line(line)) {
                    if (line == "PXRELAY 1 HOST") {
                        c.room = new_code(rooms);
                        rooms[c.room] = &c;
                        c.state = Client::State::Hosting;
                        c.link.send_line("ROOM " + c.room);
                        log("%s crea la sala %s", c.address, c.room);
                    } else if (line.starts_with("PXRELAY 1 JOIN ")) {
                        std::string code = line.substr(15);
                        for (char& ch : code) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                        const auto it = rooms.find(code);
                        if (it == rooms.end()) {
                            c.link.send_line("ERROR no such room");
                            c.link.pump();
                            c.state = Client::State::Closing;
                            log("%s pide la sala %s, que no existe", c.address, code);
                        } else {
                            Client& host = *it->second;
                            rooms.erase(it);
                            host.peer = &c, c.peer = &host;
                            host.state = c.state = Client::State::Paired;
                            host.link.send_line("PEER");
                            c.link.send_line("PEER");
                            log("%s entra en la sala %s", c.address, code);
                        }
                    } else {
                        c.state = Client::State::Closing;
                    }
                } else if (std::chrono::steady_clock::now() - c.since > std::chrono::seconds(30)) {
                    c.state = Client::State::Closing;
                }
            }
            if (c.state == Client::State::Paired && c.peer) {
                std::vector<uint8_t> bytes = c.link.take_input();
                if (!bytes.empty()) {
                    // Right away: every frame of the game waits for these bytes.
                    c.peer->link.send_raw(bytes);
                    c.peer->link.flush();
                }
            }
        }

        // Closed connections take their room or their partner with them.
        for (auto it = clients.begin(); it != clients.end();) {
            if (it->state != Client::State::Closing) {
                ++it;
                continue;
            }
            if (!it->room.empty() && rooms.contains(it->room) && rooms[it->room] == &*it) rooms.erase(it->room);
            if (it->peer) {
                it->peer->link.pump();
                it->peer->peer = nullptr;
                it->peer->state = Client::State::Closing;
                log("partida de la sala %s terminada%s", it->room.empty() ? it->peer->room : it->room);
            }
            it = clients.erase(it);
        }
    }
}
