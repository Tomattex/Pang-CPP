#pragma once
// Online play for two, in lockstep: both machines run the whole game from the
// same starting point (seed, clock, saved data) and every frame they swap the
// players' InputFrames, so both simulations stay identical without ever
// sending game state. The host is the first player and drives the menus; the
// guest is the second player.
//
// A session is started from the command line, which the game's menu builds
// before restarting itself (see relaunch()):
//   --net host[:port]                   wait for the other player (direct IP)
//   --net join:<address>[:port]         connect to a host
//   --net relay-host:<server>[:port]    create a room on a relay server
//   --net relay-join:<server>[:port]:<code>   join that room
// plus --net-lang <lng file name>, --net-control <0 keyboard, 2 joystick>,
// --net-window <0|1> and --net-log <file> (frame hashes, for debugging).
#include <cstdint>
#include <string>
#include <vector>

#include "engine/input.hpp"

namespace fx::net {

inline constexpr uint16_t kDefaultPort = 7777;       // direct connections
inline constexpr uint16_t kDefaultRelayPort = 7778;  // relay server

// Reads and removes the --net* arguments. True if a session was requested.
bool take_args(std::vector<std::string>& args);
bool requested();

// What the connection screen says. The game supplies the words (in the
// player's language) and the look (its font and title picture).
enum class Text {
    WaitingPort,     // %s = port
    LocalAddress,    // %s = this machine's addresses
    Connecting,      // %s = address
    RoomCode,        // %s = code
    GiveCode,
    Checking,
    Cancel,
    ErrorConnect,    // %s = detail
    ErrorVersion,
    ErrorData,
    ErrorRoom,
    ErrorRelay,
    ErrorLost,
    Continue,
    Desync,
};
struct Look {
    std::string font, palette_font, background;  // Fénix paths
    std::string (*text)(Text id, const std::string& language) = nullptr;
};
void set_look(Look look);

// Connects and prepares the session before the game starts. Draws its own
// screen and leaves no trace in the game's state. False if it failed or was
// cancelled: the game then starts offline (or ends, with `quit`, when the
// window was closed).
// `shot` (automated runs, --shot's pattern) also saves the screen now and then.
bool run_lobby(bool& quit, const std::string& shot = {});

bool active();  // a session is running
bool is_host();
bool disconnected();  // the session ended while playing
bool desynced();      // the two games stopped matching (that ends the session too)
uint32_t seed();
int guest_control();  // the second player's devices: 0 keyboard, 2 joystick
bool local_window();  // this machine's window mode (the host's options don't apply)
// This machine's language (lng file name): each player reads the texts in
// their own, which changes nothing in the game itself.
const std::string& language();
// The host's clock, so date checks give the same answer on both machines.
int64_t clock_epoch();
int clock_utc_offset();

// Lockstep, once per frame: sends this machine's input for a frame `delay`
// frames ahead and waits until both players' input for `frame` is known.
// Returns false if the connection dropped (the session ends) or the window
// was closed while waiting (`quit` set).
bool exchange(int frame, const InputFrame& local, InputFrame& first, InputFrame& second, bool& quit);
// Fingerprint of the game state after `frame` ran; compared with the other side's.
void report_hash(int frame, uint64_t hash);
void shutdown();

// Starts this program again with `args` (the session's command line).
bool relaunch(const std::vector<std::string>& args);

}  // namespace fx::net
