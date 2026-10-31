#pragma once
// Online play for two, in lockstep: both machines run the whole game and every
// frame they swap the players' input (and nothing else), so both games stay
// identical. The host is the first player; the guest is the second.
//
// Nobody restarts. The host keeps playing while it waits; when a second player
// joins, their machine starts the game over in place and replays the host's
// journal (engine/journal.hpp) at full speed until both are at the same frame,
// and from then on the two run together.
//
// For automated runs the command line can start it too:
//   --net host[:port]          wait for a player as soon as the game starts (and
//                              again after every session)
//   --net join:<target>        join (an address[:port], or a room code)
//   --net-relay <server[:port]> relay server for room codes
//   --net-log <file>           state fingerprints, for debugging
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/input.hpp"
#include "engine/journal.hpp"

namespace fx::net {

inline constexpr uint16_t kDefaultPort = 7777;       // direct connections
inline constexpr uint16_t kDefaultRelayPort = 7778;  // relay server

// --- What the game's screens call --------------------------------------------------
// While this machine catches up with a host these do nothing: the calls then
// come from the host's past, not from this player.

// Waits for a second player on `port` and, when `relay_server` is not empty,
// also in a room on that relay server (for players who cannot open ports).
void host(uint16_t port, const std::string& relay_server);

// This machine's player, when it joins someone else's game.
struct Me {
    std::string language;  // lng file name: each player reads the texts in their own
    int control = 0;       // 0 keyboard, 2 joystick
    bool window = true;    // this machine's window mode (the host's options don't apply)
};
// Joins `target`: an address[:port], or a room code on `relay_server`.
void join(const std::string& target, const std::string& relay_server, const Me& me);

// Stops waiting or connecting.
void cancel();

// For this machine's own screens. The host's waiting screen must not act on it
// (only on active()): a joining machine replays that screen without a network.
enum class Status { Idle, Waiting, Connecting, Failed, Active };
Status status();

// What the online screens say. The game supplies the words (in the player's
// language) and the look (its font and title picture).
enum class Text {
    YourAddress,     // %s = addresses
    RoomCode,        // %s = code
    RelayConnecting,
    PeerConnecting,
    PeerJoining,     // %s = percent
    Connecting,      // %s = address
    Joining,         // %s = percent
    ErrorPort,       // %s = port
    ErrorConnect,    // %s = detail
    ErrorVersion,
    ErrorData,
    ErrorRoom,
    ErrorRelay,
    ErrorNoServer,
    ErrorLost,
    Desync,
};
struct Look {
    std::string font, palette_font, background;  // Fénix paths
    // `language` "" means the game's current one.
    std::string (*text)(Text id, const std::string& language) = nullptr;
};
void set_look(Look look);

// --- Engine side --------------------------------------------------------------------

// Reads and removes the --net* arguments.
void take_args(std::vector<std::string>& args);
void start_from_args();  // once the game is running

// The host's game, which this machine has to catch up with.
struct Catchup {
    journal::Boot boot;
    std::vector<journal::Run> runs;
    std::vector<uint64_t> hashes;
    int start = 0;  // the frame both run together from (= the journal's length)
};
// Once per frame, before it runs: moves the connection along. Returns the
// host's game when this machine has to catch up with it.
std::optional<Catchup> poll();
// While catching up, now and then: shows the progress and keeps the connection
// alive. False if it has to stop (connection lost; `quit` when the window was
// closed).
bool catching_up(int done, int total, bool& quit);
void catch_up_failed();  // the replayed game did not match the host's
void begin(int frame);   // caught up: the session runs from `frame`

bool active();  // a session is running
bool is_host();
int guest_control();  // the second player's devices: 0 keyboard, 2 joystick
// This machine's own language and window mode once it joined someone's game.
const std::string& own_language();  // "" = the game's
std::optional<bool> own_fullscreen();

// Lockstep, once per frame: sends this machine's input for a frame `delay`
// frames ahead and waits until both players' input for `frame` is known.
// Returns false if the session ended (or the window was closed: `quit`).
bool exchange(int frame, const InputFrame& local, InputFrame& first, InputFrame& second, bool& quit);
// Fingerprint of the game state after `frame` ran; compared with the other side's.
void report_hash(int frame, uint64_t hash);
void shutdown();

}  // namespace fx::net
