// pixpang-server: where online PiX Pang games meet. Hosts open a room and it
// shows in the list every player's Online screen asks for; whoever picks it
// joins through here, so nobody has to open ports and nobody sees anyone
// else's address. Once two players are paired the server just passes bytes
// between them without looking at them.
//
// Games under way can be watched: the host of a session keeps a connection
// here that lists it, and for every spectator it opens another one, a feed,
// which the server pairs with the spectator like two players.
//
// It also keeps the online ranking: the best score of each player in each
// mode, each with the replay of its game (engine/replay.hpp), and the
// players' profiles, in a folder of its own.
//
//   pixpang-server [port] [ranking folder]     (default 7778, ./ranking)
//
// Protocol: one text line from the client ('\t' between fields), then:
//   PXSERVER 1 HOST <nick> <mode> <level> <key> <country>
//                                           ROOM <code>, then PEER <guest's nick> when someone joins;
//                                           the host sends PING lines while it waits
//   PXSERVER 1 LIST                         GAME <code> <nick> <mode> <level> <country> per open room,
//                                           PLAYING <code> <nick> <nick 2> <mode> <level> <country>
//                                           <country 2> per game that can be watched, END
//   PXSERVER 1 JOIN <code> <nick> <key> <country>
//                                           PEER <host's nick>  (or ERROR room)
//   PXSERVER 1 LIVE <nick> <nick 2> <mode> <level> <key> <country> <country 2>
//                                           (a session's host) ROOM <code>, then VIEWER <id> <nick>
//                                           for every spectator; PING lines keep it listed
//   PXSERVER 1 WATCH <code> <nick>          PEER <host's nick> once the host's feed arrives (or ERROR room)
//   PXSERVER 1 FEED <id>                    (the host, for spectator <id>) PEER <spectator's nick>
//   PXSERVER 1 SCORE <player> <mode> <points> <bytes> <nick> <key> <country> <level> <seconds>
//                                           SEND if it makes the ranking (else NO); then the client
//                                           sends the replay's bytes and gets RANK <place> (or NO)
//   PXSERVER 1 RANKING <mode>               SCORE <id> <nick> <points> <level> <date> <seconds> <players>
//                                           <country> per score, best first, END
//   PXSERVER 1 REPLAY <id>                  DATA <bytes> and the replay's bytes (or ERROR replay)
//   PXSERVER 1 NICK <nick> <key> <country>  OK, or TAKEN when the nickname is another player's
//   PXSERVER 1 PROFILE <nick>               PLAYER <country> <first seen> <last seen> <games> <online games>
//                                           <seconds> <nick>, BEST <mode> <points> <level> <date> <place>
//                                           <score id> per mode played (place 0 and id "-": not in the
//                                           ranking), LOGROS <bits> (the achievements), END
//                                           (or ERROR player)
// <key> is a player's secret (the game keeps it in online.cfg): the first key
// to use a nickname keeps it. <country> is two letters (ISO 3166), or empty.
// Older games leave out the fields from <key> (or <nick>, in SCORE) on.
// After PEER the connection carries the game's own messages, untouched (a
// feed's go to its spectator).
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
#include <ctime>
#include <filesystem>
#include <fstream>
#include <list>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "engine/bytes.hpp"
#include "engine/sha256.hpp"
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
namespace fs = std::filesystem;

constexpr size_t kMaxClients = 500;         // stays well under the default 1024 open files
constexpr int kMaxPerAddress = 16;          // connections from one address (a host: game, list, feeds)
constexpr int kMaxRoomsPerAddress = 3;
constexpr size_t kMaxLine = 512;            // before the game's messages start
constexpr size_t kReadChunk = 64 * 1024;    // per connection and turn
constexpr size_t kHighWater = 256 * 1024;   // queued for a player: stop reading the other one
constexpr auto kGreetingTimeout = seconds(10);
constexpr auto kHostTimeout = seconds(45);  // a waiting host pings every 15 s
constexpr auto kPairTimeout = seconds(120); // nothing either way
constexpr auto kListTimeout = seconds(10);
constexpr auto kFeedTimeout = seconds(15);  // a spectator waiting for the host's feed
constexpr int kMaxViewers = 6;              // spectators of one game
constexpr size_t kNickBytes = 32;
constexpr size_t kMaxReplay = 4 << 20;       // bytes of a replay sent to the ranking
constexpr size_t kMaxTransfers = 32 << 20;   // replays on their way, in and out, all together
constexpr auto kTransferTimeout = seconds(60);
constexpr int kTop = 10;                     // scores kept per mode
constexpr int kRankedModes[] = {1, 2, 3};    // locura, aventura, safari (custom levels differ per player)
constexpr size_t kMaxPlayers = 100000;

struct Client {
    sock::Link link;
    std::string address;
    // Live: a session's host, listed for spectators. Watching: a spectator
    // waiting for the host's feed.
    enum class State { Greeting, Hosting, Paired, Uploading, Live, Watching, Closing } state = State::Greeting;
    std::string room;  // hosting or live: its code; watching: the viewer id
    std::string nick, nick2;
    std::string owner;              // the player it is (their key's hash), if it said
    std::string country, country2;  // hosting or live: the players'
    int mode = 0, level = 0;
    std::string watches;  // a spectator (waiting or paired with its feed): the game's code
    Client* peer = nullptr;
    Clock::time_point since = Clock::now(), heard = Clock::now();
    bool hangs_up = false;  // close once its output has gone (LIST answers, errors, partner gone)
    // A replay on its way, either way (uploading: `expect` bytes for `player`'s `points`).
    bool transfer = false;
    size_t expect = 0;
    int player = 0, points = 0;
    std::vector<uint8_t> upload;
};

std::list<Client> g_clients;
std::map<std::string, Client*> g_rooms;  // code -> the host waiting in it
std::vector<std::string> g_room_order;   // codes, oldest first (the list's order)
std::map<std::string, Client*> g_lives;    // code -> a session's host, for spectators
std::vector<std::string> g_live_order;
std::map<std::string, Client*> g_viewers;  // viewer id -> the spectator waiting for its feed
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

// --- Players ---------------------------------------------------------------------------------
// Whoever sends a key (a random secret the game keeps in its online.cfg) is a
// player: the first key to use a nickname keeps it, and its games, best
// scores and country make its profile. players.tsv, in the ranking folder,
// holds a line per player with the key's hash, never the key.

struct Best {
    int points = 0, level = 0;
    int64_t date = 0;
};
struct Player {
    std::string hash, nick, country;
    int64_t first = 0, last = 0, seconds = 0;  // seconds played in the games it finished
    int games = 0, online = 0;                  // games finished; online sessions
    Best best[4];                               // by mode (kRankedModes)
    int tour = 0;                               // the furthest level reached in the adventure
    uint32_t logros = 0;                        // the achievements earned (kLogro...), for good
};

// The achievements, as the game's profile card lists them. The adventure's
// bosses are on levels 5 (the ghost), 10 (the martians), 15 (the worm), 20
// (Ultraball) and 80 (Maskara, the last one): a game that got past one reached
// the next level; finishing the adventure reports level 81.
enum : uint32_t {
    kLogroFirstGame = 1u << 0, kLogroGames50 = 1u << 1, kLogroFirstOnline = 1u << 2, kLogroOnline20 = 1u << 3,
    kLogroGhost = 1u << 4, kLogroMartians = 1u << 5, kLogroWorm = 1u << 6, kLogroUltraball = 1u << 7,
    kLogroTourDone = 1u << 8, kLogroPoints100k = 1u << 9, kLogroPoints1M = 1u << 10, kLogroNumberOne = 1u << 11,
};

void award(Player& p) {
    int points = 0;
    for (const Best& b : p.best) points = std::max(points, b.points);
    p.tour = std::max(p.tour, p.best[2].level);
    const std::pair<bool, uint32_t> earned[] = {
        {p.games >= 1, kLogroFirstGame},   {p.games >= 50, kLogroGames50},     {p.online >= 1, kLogroFirstOnline},
        {p.online >= 20, kLogroOnline20},  {p.tour >= 6, kLogroGhost},         {p.tour >= 11, kLogroMartians},
        {p.tour >= 16, kLogroWorm},        {p.tour >= 21, kLogroUltraball},    {p.tour >= 81, kLogroTourDone},
        {points >= 100000, kLogroPoints100k}, {points >= 1000000, kLogroPoints1M},
    };
    for (const auto& [yes, bit] : earned)
        if (yes) p.logros |= bit;
}
std::map<std::string, Player> g_players;          // by key hash
std::map<std::string, std::string> g_nick_owners;  // folded nickname -> key hash
fs::path g_ranking_dir;
bool g_ranking_ok = false;

bool ranked_mode(int mode) { return std::find(std::begin(kRankedModes), std::end(kRankedModes), mode) != std::end(kRankedModes); }

// Nicknames are one player's whatever their case.
std::string fold(const std::string& nick) {
    std::string out = nick;
    for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

bool valid_key(const std::string& key) {
    return key.size() >= 16 && key.size() <= 64 &&
           std::all_of(key.begin(), key.end(), [](unsigned char ch) { return std::isalnum(ch) != 0; });
}

// Two letters, upper case; "" for anything else.
std::string valid_country(const std::string& raw) {
    if (raw.size() != 2 || !std::isalpha(static_cast<unsigned char>(raw[0])) || !std::isalpha(static_cast<unsigned char>(raw[1])))
        return {};
    return {static_cast<char>(std::toupper(static_cast<unsigned char>(raw[0]))),
            static_cast<char>(std::toupper(static_cast<unsigned char>(raw[1])))};
}

// Writes `lines` to `name` in the ranking folder whole, or leaves it as it was.
bool save_table(const char* name, const std::string& lines) {
    const fs::path tmp = g_ranking_dir / (std::string(name) + ".tmp");
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out << lines;
        if (!out) return false;
    }
    std::error_code ec;
    fs::rename(tmp, g_ranking_dir / name, ec);
    return !ec;
}

void save_players() {
    std::string lines;
    for (const auto& [hash, p] : g_players) {
        lines += hash + '\t' + std::to_string(p.first) + '\t' + std::to_string(p.last) + '\t' + std::to_string(p.seconds) +
                 '\t' + std::to_string(p.games) + '\t' + std::to_string(p.online) + '\t' + p.country;
        for (int mode : kRankedModes)
            lines += '\t' + std::to_string(p.best[mode].points) + '\t' + std::to_string(p.best[mode].level) + '\t' +
                     std::to_string(p.best[mode].date);
        // After the nickname (the last field before there were achievements).
        lines += '\t' + p.nick + '\t' + std::to_string(p.tour) + '\t' + std::to_string(p.logros) + '\n';
    }
    save_table("players.tsv", lines);
}

void load_players() {
    std::ifstream in(g_ranking_dir / "players.tsv", std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        const std::vector<std::string> f = fields(line);
        if (f.size() < 17 || f[0].size() != 64) continue;
        Player p;
        p.hash = f[0];
        p.first = std::atoll(f[1].c_str());
        p.last = std::atoll(f[2].c_str());
        p.seconds = std::atoll(f[3].c_str());
        p.games = std::atoi(f[4].c_str());
        p.online = std::atoi(f[5].c_str());
        p.country = valid_country(f[6]);
        for (size_t i = 0; i < std::size(kRankedModes); ++i) {
            Best& b = p.best[kRankedModes[i]];
            b.points = std::atoi(f[7 + 3 * i].c_str());
            b.level = std::atoi(f[8 + 3 * i].c_str());
            b.date = std::atoll(f[9 + 3 * i].c_str());
        }
        p.nick = f[16];
        if (f.size() >= 19) p.tour = std::atoi(f[17].c_str()), p.logros = static_cast<uint32_t>(std::strtoul(f[18].c_str(), nullptr, 10));
        award(p);
        if (g_nick_owners.contains(fold(p.nick))) continue;
        g_nick_owners[fold(p.nick)] = p.hash;
        g_players[p.hash] = std::move(p);
    }
}

void adopt_scores(Player& p);

// The player with `key`, now called `nick` (and from `country`, when it says),
// made one if new; null when the nickname is another player's (or there is no
// key). The caller saves the players.
Player* claim(const std::string& key, const std::string& nick, const std::string& country) {
    if (!g_ranking_ok || !valid_key(key)) return nullptr;
    const std::string hash = sha256_hex(key), folded = fold(nick);
    if (const auto owner = g_nick_owners.find(folded); owner != g_nick_owners.end() && owner->second != hash) return nullptr;
    if (!g_players.contains(hash) && g_players.size() >= kMaxPlayers) return nullptr;
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    Player& p = g_players[hash];
    if (p.hash.empty()) p.hash = hash, p.first = now;
    if (p.nick != nick) {
        if (!p.nick.empty()) g_nick_owners.erase(fold(p.nick));
        p.nick = nick;
        g_nick_owners[folded] = hash;
        adopt_scores(p);
    }
    if (const std::string c = valid_country(country); !c.empty()) p.country = c;
    p.last = now;
    return &p;
}

const Player* player_of(const std::string& hash) {
    const auto it = g_players.find(hash);
    return it == g_players.end() ? nullptr : &it->second;
}

// --- Ranking ---------------------------------------------------------------------------------
// The folder holds index.tsv (a line per score, best first within each mode)
// and <id>.pxr, each score's replay as the game wrote it. Each player is in
// each mode once, with their best; scores from before keys (or from older
// games) belong to their nickname instead.

struct Score {
    std::string id, nick, build;
    std::string owner;  // the player's key hash; "" for a nickname's score
    int mode = 0, points = 0, level = 0, seconds = 0, players = 1;
    int64_t date = 0;
};
std::vector<Score> g_scores;  // the best kTop of each mode, best first

fs::path replay_path(const std::string& id) { return g_ranking_dir / (id + ".pxr"); }

// Whose a score is: a player's, or else a nickname's.
std::string group_of(const std::string& owner, const std::string& nick) { return owner.empty() ? "nick:" + fold(nick) : owner; }
std::string group_of(const Score& sc) { return group_of(sc.owner, sc.nick); }

// What a score shows: its player's nickname and country as they are now.
std::string shown_nick(const Score& sc) {
    const Player* p = player_of(sc.owner);
    return p ? p->nick : sc.nick;
}
std::string shown_country(const Score& sc) {
    const Player* p = player_of(sc.owner);
    return p ? p->country : std::string();
}

const Score* score_of(int mode, const std::string& group) {
    for (const Score& sc : g_scores)
        if (sc.mode == mode && group_of(sc) == group) return &sc;
    return nullptr;
}

// Where `points` would land in `mode` (0 = first) among everybody else's
// scores; kTop if it does not make it. A tie goes after the scores already there.
int place_for(int mode, int points, const std::string& group) {
    int place = 0;
    for (const Score& sc : g_scores)
        if (sc.mode == mode && sc.points >= points && group_of(sc) != group) ++place;
    return std::min(place, kTop);
}

std::string clean_field(const std::string& raw) {
    std::string out;
    for (unsigned char c : raw)
        if (c >= 0x20 && c != 0x7f) out.push_back(static_cast<char>(c));
    return out.substr(0, 64);
}

bool save_index() {
    std::string lines;
    for (const Score& sc : g_scores)
        lines += sc.id + '\t' + std::to_string(sc.mode) + '\t' + std::to_string(sc.points) + '\t' + std::to_string(sc.level) +
                 '\t' + std::to_string(sc.seconds) + '\t' + std::to_string(sc.players) + '\t' + std::to_string(sc.date) +
                 '\t' + sc.build + '\t' + sc.nick + '\t' + sc.owner + '\n';
    return save_table("index.tsv", lines);
}

// Best first in each mode, each player (or nickname) once, kTop a mode: the
// rest goes, with its replay. True if anything went.
bool tidy_scores() {
    std::stable_sort(g_scores.begin(), g_scores.end(),
                     [](const Score& a, const Score& b) { return a.mode != b.mode ? a.mode < b.mode : a.points > b.points; });
    std::map<int, int> kept;
    std::map<std::pair<int, std::string>, bool> seen;
    const size_t before = g_scores.size();
    std::error_code ec;
    std::erase_if(g_scores, [&](const Score& sc) {
        bool& was_seen = seen[{sc.mode, group_of(sc)}];
        const bool drop = was_seen || kept[sc.mode] >= kTop;
        was_seen = true;
        if (drop) fs::remove(replay_path(sc.id), ec);
        else ++kept[sc.mode];
        return drop;
    });
    return g_scores.size() != before;
}

// Whoever is first in a mode has been number one.
void award_number_one() {
    std::map<int, bool> seen;
    for (const Score& sc : g_scores) {
        if (seen[sc.mode]) continue;
        seen[sc.mode] = true;
        if (const auto p = g_players.find(sc.owner); p != g_players.end()) p->second.logros |= kLogroNumberOne;
    }
}

// A nickname's scores become its player's when the player takes the nickname.
void adopt_scores(Player& p) {
    bool adopted = false;
    for (Score& sc : g_scores) {
        if (!sc.owner.empty() || fold(sc.nick) != fold(p.nick)) continue;
        sc.owner = p.hash;
        adopted = true;
        Best& b = p.best[sc.mode];
        if (sc.points > b.points) b = {sc.points, sc.level, sc.date};
        if (sc.mode == 2) p.tour = std::max(p.tour, sc.level);
    }
    if (!adopted) return;
    tidy_scores();
    save_index();
    award(p);
    award_number_one();
}

void load_ranking(const fs::path& dir) {
    g_ranking_dir = dir;
    std::error_code ec;
    fs::create_directories(dir, ec);
    g_ranking_ok = fs::is_directory(dir, ec);
    if (!g_ranking_ok) return;
    load_players();
    std::ifstream in(dir / "index.tsv", std::ios::binary);
    for (std::string line; std::getline(in, line);) {
        const std::vector<std::string> f = fields(line);
        if (f.size() < 9) continue;
        Score sc;
        sc.id = f[0];
        sc.mode = std::atoi(f[1].c_str());
        sc.points = std::atoi(f[2].c_str());
        sc.level = std::atoi(f[3].c_str());
        sc.seconds = std::atoi(f[4].c_str());
        sc.players = std::atoi(f[5].c_str());
        sc.date = std::atoll(f[6].c_str());
        sc.build = f[7];
        sc.nick = f[8];
        if (f.size() > 9 && player_of(f[9])) sc.owner = f[9];
        if (ranked_mode(sc.mode) && fs::is_regular_file(replay_path(sc.id), ec)) g_scores.push_back(std::move(sc));
    }
    in.close();  // (Windows does not replace a file that is open)
    // Scores from before each player was in the ranking once.
    if (tidy_scores()) save_index();
    award_number_one();
}

std::string new_score_id() {
    static constexpr char kLetters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    std::error_code ec;
    for (;;) {
        std::string id;
        for (int i = 0; i < 8; ++i) id += kLetters[g_rng() % (sizeof kLetters - 1)];
        if (!fs::exists(replay_path(id), ec)) return id;
    }
}

// The replay arrived: its header must say what the SCORE line said. Answers RANK <place> or NO.
void finish_upload(Client& c) {
    Reader r{c.upload};
    const bool header_ok = r.num<uint32_t>() == 0x50525850 /* "PXRP" */ && r.num<uint16_t>() == 1;
    const std::string build = r.str();
    r.num<int64_t>();  // the client's date: the server's counts
    const int mode = r.num<int32_t>(), level = r.num<int32_t>(), players = r.num<int32_t>();
    const std::string names[2] = {r.str(), r.str()};
    const int points[2] = {r.num<int32_t>(), r.num<int32_t>()};
    const int secs = r.num<int32_t>();
    c.hangs_up = true;
    c.since = Clock::now();
    if (!header_ok || !r.ok || mode != c.mode || points[c.player] != c.points) return c.link.send_line("ERROR replay");
    const std::string nick = clean_nick(names[c.player]);
    // Without a player (an older game), never under a player's nickname.
    if (c.owner.empty() && g_nick_owners.contains(fold(nick))) return c.link.send_line("NO");
    const std::string group = group_of(c.owner, nick);
    if (const Score* old = score_of(mode, group); old && old->points >= c.points) return c.link.send_line("NO");
    if (place_for(mode, c.points, group) >= kTop) return c.link.send_line("NO");
    Score sc;
    sc.id = new_score_id();
    sc.nick = nick;
    sc.owner = c.owner;
    sc.build = clean_field(build);
    sc.mode = mode;
    sc.points = c.points;
    sc.level = std::clamp(level, 0, 999);
    sc.seconds = std::max(0, secs);
    sc.players = std::clamp(players, 1, 3);
    sc.date = static_cast<int64_t>(std::time(nullptr));
    {
        std::ofstream out(replay_path(sc.id), std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(c.upload.data()), static_cast<std::streamsize>(c.upload.size()));
        if (!out) return c.link.send_line("ERROR disk");
    }
    // In at its place (after any tie); the player's older score goes, and so
    // does the one pushed out of the top, with their replays.
    g_scores.push_back(sc);
    tidy_scores();
    save_index();
    int place = 1;
    for (const Score& other : g_scores) {
        if (other.id == sc.id) break;
        place += other.mode == mode;
    }
    if (place == 1 && !sc.owner.empty()) award_number_one(), save_players();
    c.link.send_line("RANK " + std::to_string(place));
    note("%s entra al ranking del modo %d en el puesto %d (%d puntos)", c.address.c_str(), mode, place, c.points);
}

// Replays on their way right now, in and out.
size_t transfers() {
    size_t n = 0;
    for (const Client& c : g_clients)
        if (c.transfer) n += c.state == Client::State::Uploading ? c.expect : c.link.queued();
    return n;
}

std::string new_code() {
    static constexpr char kLetters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";  // nothing that looks alike
    for (;;) {
        std::string code;
        for (int i = 0; i < 4; ++i) code += kLetters[g_rng() % (sizeof kLetters - 1)];
        if (!g_rooms.contains(code) && !g_lives.contains(code) && !g_viewers.contains(code)) return code;
    }
}

int rooms_of(const std::string& address) {  // open rooms and games under way
    int n = 0;
    for (const auto& [code, host] : g_rooms) n += host->address == address;
    for (const auto& [code, host] : g_lives) n += host->address == address;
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
                             std::to_string(host.level) + "\t" + host.country);
        }
        for (const std::string& code : g_live_order) {
            const Client& host = *g_lives.at(code);
            c.link.send_line("PLAYING\t" + code + "\t" + host.nick + "\t" + host.nick2 + "\t" + std::to_string(host.mode) +
                             "\t" + std::to_string(host.level) + "\t" + host.country + "\t" + host.country2);
        }
        c.link.send_line("END");
        c.hangs_up = true;
    } else if (command == "PXSERVER 1 HOST" && f.size() >= 4) {
        if (rooms_of(c.address) >= kMaxRoomsPerAddress) return refuse(c, "too many rooms");
        c.nick = clean_nick(f[1]);
        c.mode = small_number(f[2]);
        c.level = small_number(f[3]);
        if (f.size() >= 6) {
            c.country = valid_country(f[5]);
            if (Player* p = claim(f[4], c.nick, c.country)) c.owner = p->hash, save_players();
        }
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
        if (f.size() >= 5) {
            c.country = valid_country(f[4]);
            if (Player* p = claim(f[3], c.nick, c.country)) c.owner = p->hash;
        }
        // An online game for each of the two players.
        for (const std::string& owner : {host.owner, c.owner})
            if (const auto p = g_players.find(owner); p != g_players.end()) ++p->second.online, award(p->second);
        if (!host.owner.empty() || !c.owner.empty()) save_players();
        host.peer = &c, c.peer = &host;
        host.state = c.state = Client::State::Paired;
        host.heard = c.heard = Clock::now();
        host.link.send_line("PEER\t" + c.nick);
        c.link.send_line("PEER\t" + host.nick);
        note("%s entra en la sala %s", c.address.c_str(), code.c_str());
    } else if (command == "PXSERVER 1 LIVE" && f.size() >= 5) {
        if (rooms_of(c.address) >= kMaxRoomsPerAddress) return refuse(c, "too many rooms");
        c.nick = clean_nick(f[1]);
        c.nick2 = clean_nick(f[2]);
        c.mode = small_number(f[3]);
        c.level = small_number(f[4]);
        if (f.size() >= 8) c.country = valid_country(f[6]), c.country2 = valid_country(f[7]);
        c.room = new_code();
        c.state = Client::State::Live;
        g_lives[c.room] = &c;
        g_live_order.push_back(c.room);
        c.link.send_line("ROOM " + c.room);
        note("%s transmite la partida %s", c.address.c_str(), c.room.c_str());
    } else if (command == "PXSERVER 1 WATCH" && f.size() >= 3) {
        std::string code = f[1];
        for (char& ch : code) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        const auto it = g_lives.find(code);
        if (it == g_lives.end()) return refuse(c, "room");
        Client& host = *it->second;
        int viewers = 0;
        for (const Client& other : g_clients) viewers += other.watches == code;
        if (viewers >= kMaxViewers) return refuse(c, "full");
        c.nick = clean_nick(f[2]);
        c.watches = code;
        c.room = new_code() + new_code();
        c.state = Client::State::Watching;
        c.since = Clock::now();
        g_viewers[c.room] = &c;
        host.link.send_line("VIEWER\t" + c.room + "\t" + c.nick);
        note("%s mira la partida %s", c.address.c_str(), code.c_str());
    } else if (command == "PXSERVER 1 FEED" && f.size() >= 2) {
        const auto it = g_viewers.find(f[1]);
        if (it == g_viewers.end()) return refuse(c, "viewer");
        Client& viewer = *it->second;
        g_viewers.erase(it);
        viewer.room.clear();
        c.peer = &viewer, viewer.peer = &c;
        c.state = viewer.state = Client::State::Paired;
        c.heard = viewer.heard = Clock::now();
        c.link.send_line("PEER\t" + viewer.nick);
        const auto live = g_lives.find(viewer.watches);
        viewer.link.send_line("PEER\t" + (live != g_lives.end() ? live->second->nick : std::string("?")));
    } else if (command == "PXSERVER 1 SCORE" && f.size() >= 5) {
        const int player = std::atoi(f[1].c_str()), mode = std::atoi(f[2].c_str()), points = std::atoi(f[3].c_str());
        const long long size = std::atoll(f[4].c_str());
        if (!g_ranking_ok) return refuse(c, "ranking");
        if ((player != 0 && player != 1) || !ranked_mode(mode) || points <= 0 || size <= 0 ||
            size > static_cast<long long>(kMaxReplay))
            return refuse(c, "score");
        // A player's game counts in their profile, whether it makes the ranking or not.
        std::string group;
        if (f.size() >= 10) {
            const std::string nick = clean_nick(f[5]);
            Player* p = claim(f[6], nick, f[7]);
            if (!p && valid_key(f[6])) {  // the nickname is someone else's
                c.link.send_line("NO");
                c.hangs_up = true;
                return;
            }
            if (p) {
                ++p->games;
                p->seconds += std::clamp(std::atoll(f[9].c_str()), 0LL, 86400LL);
                Best& b = p->best[mode];
                if (points > b.points) b = {points, small_number(f[8]), static_cast<int64_t>(std::time(nullptr))};
                if (mode == 2) p->tour = std::max(p->tour, small_number(f[8]));
                award(*p);
                save_players();
                c.owner = p->hash;
                group = group_of(c.owner, nick);
            }
        }
        const Score* old = group.empty() ? nullptr : score_of(mode, group);
        if ((old && old->points >= points) || place_for(mode, points, group) >= kTop) {
            c.link.send_line("NO");
            c.hangs_up = true;
            return;
        }
        if (transfers() + static_cast<size_t>(size) > kMaxTransfers) return refuse(c, "busy");
        c.state = Client::State::Uploading;
        c.transfer = true;
        c.expect = static_cast<size_t>(size);
        c.player = player, c.mode = mode, c.points = points;
        c.since = Clock::now();
        c.link.send_line("SEND");
    } else if (command == "PXSERVER 1 RANKING" && f.size() >= 2) {
        const int mode = std::atoi(f[1].c_str());
        for (const Score& sc : g_scores)
            if (sc.mode == mode)
                c.link.send_line("SCORE\t" + sc.id + "\t" + shown_nick(sc) + "\t" + std::to_string(sc.points) + "\t" +
                                 std::to_string(sc.level) + "\t" + std::to_string(sc.date) + "\t" +
                                 std::to_string(sc.seconds) + "\t" + std::to_string(sc.players) + "\t" + shown_country(sc));
        c.link.send_line("END");
        c.hangs_up = true;
    } else if (command == "PXSERVER 1 NICK" && f.size() >= 4) {
        if (!g_ranking_ok) return refuse(c, "ranking");
        if (!valid_key(f[2])) return refuse(c, "key");
        Player* p = claim(f[2], clean_nick(f[1]), f[3]);
        if (p) save_players();
        c.link.send_line(p ? "OK" : "TAKEN");
        c.hangs_up = true;
    } else if (command == "PXSERVER 1 PROFILE" && f.size() >= 2) {
        const std::string folded = fold(clean_nick(f[1]));
        const auto owner = g_nick_owners.find(folded);
        const Player* p = owner == g_nick_owners.end() ? nullptr : player_of(owner->second);
        const auto place_of = [](const Score* sc) {
            int place = 1;
            for (const Score& other : g_scores) {
                if (&other == sc) break;
                place += other.mode == sc->mode;
            }
            return place;
        };
        if (p) {
            c.link.send_line("PLAYER\t" + p->country + "\t" + std::to_string(p->first) + "\t" + std::to_string(p->last) +
                             "\t" + std::to_string(p->games) + "\t" + std::to_string(p->online) + "\t" +
                             std::to_string(p->seconds) + "\t" + p->nick);
            for (int mode : kRankedModes) {
                const Best& b = p->best[mode];
                if (b.points <= 0) continue;
                const Score* sc = score_of(mode, p->hash);
                const bool ranked = sc && sc->points == b.points;  // the best is the score in the ranking
                c.link.send_line("BEST\t" + std::to_string(mode) + "\t" + std::to_string(b.points) + "\t" +
                                 std::to_string(b.level) + "\t" + std::to_string(b.date) + "\t" +
                                 std::to_string(ranked ? place_of(sc) : 0) + "\t" + (ranked ? sc->id : "-"));
            }
            c.link.send_line("LOGROS\t" + std::to_string(p->logros));
        } else {
            // A nickname nobody took (scores from older games): what the ranking has of it.
            std::string nick;
            for (const Score& sc : g_scores)
                if (sc.owner.empty() && fold(sc.nick) == folded) nick = sc.nick;
            if (nick.empty()) return refuse(c, "player");
            c.link.send_line("PLAYER\t\t0\t0\t0\t0\t0\t" + nick);
            for (int mode : kRankedModes)
                if (const Score* sc = score_of(mode, "nick:" + folded))
                    c.link.send_line("BEST\t" + std::to_string(mode) + "\t" + std::to_string(sc->points) + "\t" +
                                     std::to_string(sc->level) + "\t" + std::to_string(sc->date) + "\t" +
                                     std::to_string(place_of(sc)) + "\t" + sc->id);
        }
        c.link.send_line("END");
        c.hangs_up = true;
    } else if (command == "PXSERVER 1 REPLAY" && f.size() >= 2) {
        const auto it = std::find_if(g_scores.begin(), g_scores.end(), [&](const Score& sc) { return sc.id == f[1]; });
        std::ifstream in(it == g_scores.end() ? fs::path() : replay_path(it->id), std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (it == g_scores.end() || bytes.empty() || bytes.size() > kMaxReplay) return refuse(c, "replay");
        if (transfers() + bytes.size() > kMaxTransfers) return refuse(c, "busy");
        c.link.send_line("DATA\t" + std::to_string(bytes.size()));
        c.link.send_raw(bytes);
        c.transfer = true;
        c.hangs_up = true;
    } else {
        c.state = Client::State::Closing;  // not a PiX Pang
    }
}

// An upload's bytes, as they come.
void receive(Client& c) {
    const std::vector<uint8_t> bytes = c.link.take_input();
    c.upload.insert(c.upload.end(), bytes.begin(), bytes.begin() + std::min(bytes.size(), c.expect - c.upload.size()));
    if (c.upload.size() < c.expect) return;
    c.state = Client::State::Greeting;  // done receiving: it only waits for the answer now
    finish_upload(c);
    c.upload.clear();
    c.upload.shrink_to_fit();
    c.transfer = false;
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
    if (c.state == Client::State::Uploading) return receive(c);
    std::string line;
    while (c.state != Client::State::Closing && !c.hangs_up && c.link.next_line(line)) {
        c.heard = Clock::now();
        if (c.state == Client::State::Greeting) greet(c, line);
        else if ((c.state == Client::State::Hosting || c.state == Client::State::Live) && line != "PING")
            c.state = Client::State::Closing;
        else if (c.state == Client::State::Watching) c.state = Client::State::Closing;
        if (c.state == Client::State::Uploading) return receive(c);  // the bytes after the line are the replay's
        if (c.state == Client::State::Paired && c.peer) {
            // Whatever came after the JOIN (or FEED) line already belongs to the game.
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
    if (c.hangs_up) late = now - c.since > (c.transfer ? kTransferTimeout : kListTimeout);
    else if (c.state == Client::State::Uploading) late = now - c.since > kTransferTimeout;
    else if (c.state == Client::State::Greeting) late = now - c.since > kGreetingTimeout;
    else if (c.state == Client::State::Hosting || c.state == Client::State::Live) late = now - c.heard > kHostTimeout;
    else if (c.state == Client::State::Watching) late = now - c.since > kFeedTimeout;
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
        if (const auto live = g_lives.find(c.room); live != g_lives.end() && live->second == &c) {
            g_lives.erase(live);
            std::erase(g_live_order, c.room);
            // Spectators still waiting for this host's feed will not get one.
            for (auto v = g_viewers.begin(); v != g_viewers.end();) {
                if (v->second->watches == c.room) {
                    refuse(*v->second, "room");
                    v->second->since = Clock::now();
                    v = g_viewers.erase(v);
                } else {
                    ++v;
                }
            }
            note("transmisión %s terminada", c.room.c_str());
        }
        if (const auto viewer = g_viewers.find(c.room); viewer != g_viewers.end() && viewer->second == &c) g_viewers.erase(viewer);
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
    const fs::path ranking_dir = argc > 2 ? fs::path(argv[2]) : fs::path("ranking");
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
    load_ranking(ranking_dir);
    if (g_ranking_ok)
        note("ranking en %s (%zu puntajes, %zu jugadores)", ranking_dir.string().c_str(), g_scores.size(), g_players.size());
    else note("sin ranking: no se pudo usar la carpeta %s", ranking_dir.string().c_str());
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
    g_lives.clear();
    g_live_order.clear();
    g_viewers.clear();
    g_clients.clear();
    g_per_address.clear();
    g_scores.clear();
    g_players.clear();
    g_nick_owners.clear();
    sock::close(listener);
    return 0;
}
