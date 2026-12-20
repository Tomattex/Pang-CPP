#pragma once
// Online play for two, in lockstep: both machines run the whole game and every
// frame they swap the players' input (and nothing else), so both games stay
// identical. The host is the first player; the guest is the second.
//
// Others can watch a session: its host lists it on the game server and sends
// each spectator its journal and then every frame as it is played; the
// spectator's machine plays it like a replay (engine/replay.hpp), a little
// behind.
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
//   --net-server <server[:port]> game server (tools/server.cpp): lists the
//                              game, and room codes join through it
//   --net-log <file>           state fingerprints, for debugging
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/input.hpp"
#include "engine/journal.hpp"

namespace fx::net {

inline constexpr uint16_t kDefaultPort = 7777;       // direct connections
inline constexpr uint16_t kDefaultServerPort = 7778;  // game server (list of games and bridge)

// --- What the game's screens call --------------------------------------------------
// While this machine catches up with a host these do nothing: the calls then
// come from the host's past, not from this player.

// Who this machine's player is for the game server: a secret `key` of theirs
// (it keeps their nickname theirs) and their `country` (two letters, or "").
// The key only ever goes to the game server.
void set_identity(const std::string& key, const std::string& country);
const std::string& own_key();
const std::string& own_country();
// The country the system is set to (two letters), "" if it does not say.
std::string system_country();

// How a hosted game shows in the game server's list.
struct Listing {
    std::string nick;
    int mode = 0, level = 0;  // modo_juego, and the level when it means something
};
// Waits for a second player on `port` and, when `server` is not empty, also
// lists the game there (players join it through the server: no ports to open).
void host(uint16_t port, const std::string& server, const Listing& listing);

// This machine's player, when it joins someone else's game.
struct Me {
    std::string nick;
    std::string language;  // lng file name: each player reads the texts in their own
    int control = 0;       // 0 keyboard, 2 joystick
    bool window = true;    // this machine's window mode (the host's options don't apply)
};
// Joins `target`: an address[:port], or a room code on `server`. `label` is
// what the screen calls it meanwhile ("" = the address).
void join(const std::string& target, const std::string& server, const Me& me, const std::string& label = {});

// The games open on `server`, asked for in the background. What the game sees
// of the answer goes into the journal (a replay sees the same list), and
// during a session there is no list.
struct Game {
    std::string code, nick;
    int mode = 0, level = 0;
    bool playing = false;  // a session under way, to watch (nick2: the second player)
    std::string nick2;
    std::string country, country2;  // the players' (two letters, or "")
};
void refresh_games(const std::string& server);
enum class ListStatus { Idle, Loading, Ready, Failed };
ListStatus games_status();
const std::vector<Game>& games();

// Watches the game under way `code` (a playing one of games()). Once it ends
// (or the spectator leaves) the run starts over with `back_arg`.
void spectate(const std::string& code, const std::string& server, const Me& me, const std::string& label,
              const std::string& back_arg);

// During a session, the players' nicknames (0 the host, 1 the guest).
const std::string& player_name(int player);

// Where the online status lines go on screen (their first line's y).
void set_status_place(int y);
int status_place();

// Stops waiting or connecting.
void cancel();

// For this machine's own screens. The host's waiting screen must not act on it
// (only on active()): a joining machine replays that screen without a network.
enum class Status { Idle, Waiting, Connecting, Failed, Active };
Status status();

// What the online screens say. The game supplies the words, in the player's
// language (the look is engine/overlay.hpp's).
enum class Text {
    YourAddress,     // %s = addresses
    Listed,          // %s = nickname, %s = room code
    ServerConnecting,
    PeerConnecting,
    PeerJoining,     // %s = nickname, %s = percent
    Connecting,      // %s = address or nickname
    Joining,         // %s = nickname, %s = percent
    ErrorPort,       // %s = port
    ErrorConnect,    // %s = detail
    ErrorVersion,
    ErrorData,
    ErrorRoom,
    ErrorServer,
    ErrorNoServer,
    ErrorLost,
    Desync,
};
// `language` "" means the game's current one.
void set_words(std::string (*text)(Text id, const std::string& language));

// --- Engine side --------------------------------------------------------------------

// Reads and removes the --net* arguments.
void take_args(std::vector<std::string>& args);
void start_from_args();  // once the game is running

// The host's game, which this machine has to catch up with.
struct Catchup {
    journal::Snapshot journal;
    int start = 0;  // the frame both run together from (= the journal's length)
    // Watching it (net::spectate()), not playing it: it goes on with
    // spectate_more(), and then the run starts over with `back_arg`.
    bool spectating = false;
    std::string back_arg;
};
// Once per frame, before it runs: moves the connection along. Returns the
// host's game when this machine has to catch up with it.
std::optional<Catchup> poll();
// While catching up, now and then: shows the progress and keeps the connection
// alive. False if it has to stop (connection lost; `quit` when the window was
// closed).
bool catching_up(int done, int total, bool& quit);
void catch_up_failed();  // the replayed game did not match the host's
// A journal event of this module's, replayed at its frame.
void apply_event(const journal::Event& e);
void begin(int frame);   // caught up: the session runs from `frame`

// Watching a replay (engine/replay.hpp) is like catching up: the game's calls
// come from someone's past, and what it sees of sessions and lists is what the
// journal says. Afterwards this machine's own run starts anew, with no
// session and no list.
void begin_replay();
void end_replay();

// Spectating: what arrived of the host's game since the last call goes into
// `journal` (`added`: frames). False once it is over (the host's session
// ended, or the connection did).
bool spectate_more(journal::Snapshot& journal, int& added);
// The host, after each frame went into the journal: its spectators get it.
void fed();

// Which build of the game this is: online play only connects the same one,
// and replays note it.
const char* build_id();

// True once (then false) after a session this machine had joined as the
// guest ended: the game it was running is the host's, with the host's saved
// data, so this machine's own starts anew (on the Online screen).
bool guest_session_ended();

// A session is running. While catching up these answer what the host's game
// saw at that frame (its sessions with other players included).
bool active();
bool is_host();
// Catching up with a host's journal: the game is re-running the host's past,
// so it must not write this machine's own files.
bool replaying();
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
