#include "engine/replay.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <fstream>

#include "stb_image.h"

#include "engine/bytes.hpp"
#include "engine/files.hpp"
#include "engine/net.hpp"
#include "engine/overlay.hpp"
#include "engine/ranking.hpp"

// stb_image_write's deflate (stb_impl.cpp), which its header does not declare.
extern "C" unsigned char* stbi_zlib_compress(unsigned char* data, int data_len, int* out_len, int quality);

namespace fx::replay {

namespace {

constexpr uint32_t kMagic = 0x50525850;  // "PXRP"
constexpr uint16_t kVersion = 1;
constexpr const char* kFolder = "rec";
constexpr const char* kExtension = ".pxr";
constexpr uint64_t kAskMs = 30000;  // an unanswered question goes away
constexpr size_t kMaxListed = 500;
constexpr size_t kHeaderBytes = 4096;  // enough for any file's header

std::string (*g_words)(Text) = nullptr;

std::string text(Text id, const std::string& arg = {}) {
    std::string s = g_words ? g_words(id) : std::string();
    if (const size_t at = s.find("%s"); at != std::string::npos) s.replace(at, 2, arg);
    return s;
}

// The game under way in this run, from its first frame.
struct Game {
    Info info;
    int start = 0;
};
std::optional<Game> g_game;

// A game that ended, while its player says whether to keep it.
struct Question {
    journal::Snapshot journal;
    int start = 0;
    Info info;
    uint64_t asked_at = 0;
};
std::optional<Question> g_question;
std::vector<int> g_hidden;  // keys kept from the game until released

bool g_watching = false, g_live = false;

bool g_list_wanted = false;
std::vector<Info> g_list;

struct Request {
    std::string file, back_arg;
    std::vector<uint8_t> bytes;  // instead of a file
};
std::optional<Request> g_request;

bool busy() { return g_watching || net::replaying(); }

void write_info(Writer& w, const Info& info) {
    w.num(info.date).num(static_cast<int32_t>(info.mode)).num(static_cast<int32_t>(info.level));
    w.num(static_cast<int32_t>(info.players)).str(info.names[0]).str(info.names[1]);
    w.num(static_cast<int32_t>(info.points[0])).num(static_cast<int32_t>(info.points[1]));
    w.num(static_cast<int32_t>(info.seconds));
}

Info read_info(Reader& r) {
    Info info;
    info.date = r.num<int64_t>();
    info.mode = r.num<int32_t>();
    info.level = r.num<int32_t>();
    info.players = r.num<int32_t>();
    info.names[0] = r.str();
    info.names[1] = r.str();
    info.points[0] = r.num<int32_t>();
    info.points[1] = r.num<int32_t>();
    info.seconds = r.num<int32_t>();
    return info;
}

// Game time from frame `start` to the end, in seconds.
int seconds_from(const journal::Snapshot& s, int start) {
    uint64_t ms = 0;
    int frame = 0;
    for (const journal::Run& run : s.runs) {
        const int end = frame + static_cast<int>(run.count);
        if (end > start) ms += uint64_t(run.step.elapsed) * (end - std::max(frame, start));
        frame = end;
    }
    return static_cast<int>(ms / 1000);
}

fs::path folder() { return data_dir() / kFolder; }

// A file name in rec/, and nothing that leaves it.
bool plain_name(const std::string& name) {
    return !name.empty() && name.find_first_of("/\\:") == std::string::npos && name.find("..") == std::string::npos &&
           name.ends_with(kExtension);
}

// --- The file ---------------------------------------------------------------------------------
// "PXRP", version, build, what it was (Info), the frame its game started, and
// the journal (deflated).

std::vector<uint8_t> encode(const Question& q) {
    Writer body;
    journal::write(body, q.journal);
    int packed_size = 0;
    unsigned char* packed = stbi_zlib_compress(body.v.data(), static_cast<int>(body.v.size()), &packed_size, 8);
    Writer w;
    w.num(kMagic).num(kVersion).str(net::build_id());
    write_info(w, q.info);
    w.num(static_cast<uint32_t>(q.start)).num(static_cast<uint32_t>(body.v.size()));
    w.bytes(std::vector<uint8_t>(packed, packed + (packed ? packed_size : 0)));
    std::free(packed);
    return w.v;
}

// The header; `r` is left at the frame the game started.
bool read_header(Reader& r, Info& info) {
    if (r.num<uint32_t>() != kMagic || r.num<uint16_t>() != kVersion) return false;
    r.str();  // the build it was recorded with: a different one may still match (the hashes tell)
    info = read_info(r);
    return r.ok;
}

std::optional<Watch> load(const Request& request) {
    std::optional<std::vector<uint8_t>> data = request.bytes;
    if (data->empty()) data = plain_name(request.file) ? read_file(folder() / request.file) : std::nullopt;
    if (!data) return std::nullopt;
    Reader r{*data};
    Watch w;
    if (!read_header(r, w.info)) return std::nullopt;
    w.info.file = request.file;
    w.start = static_cast<int>(r.num<uint32_t>());
    const uint32_t size = r.num<uint32_t>();
    const std::vector<uint8_t> packed = r.bytes();
    if (!r.ok) return std::nullopt;
    int out_size = 0;
    char* out = stbi_zlib_decode_malloc_guesssize(reinterpret_cast<const char*>(packed.data()),
                                                  static_cast<int>(packed.size()), static_cast<int>(size), &out_size);
    if (!out) return std::nullopt;
    const std::vector<uint8_t> body(reinterpret_cast<uint8_t*>(out), reinterpret_cast<uint8_t*>(out) + out_size);
    std::free(out);
    Reader jr{body};
    if (!journal::read(jr, w.journal) || w.start > w.journal.frames()) return std::nullopt;
    w.back_arg = request.back_arg;
    return w;
}

// Writes the replay; returns its file name ("" if it could not).
std::string keep(const Question& q) {
    std::error_code ec;
    fs::create_directories(folder(), ec);
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", &tm);
    std::string name = std::string(stamp) + kExtension;
    for (int n = 2; fs::exists(folder() / name, ec); ++n) name = std::string(stamp) + "_" + std::to_string(n) + kExtension;
    const std::vector<uint8_t> bytes = encode(q);
    std::ofstream out(folder() / name, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return out ? name : std::string();
}

std::vector<Info> read_list() {
    std::vector<Info> out;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(folder(), ec)) {
        if (!e.is_regular_file(ec)) continue;
        const auto u8 = e.path().filename().u8string();
        const std::string name(u8.begin(), u8.end());
        if (!plain_name(name)) continue;
        std::ifstream in(e.path(), std::ios::binary);
        std::vector<uint8_t> head(kHeaderBytes);
        in.read(reinterpret_cast<char*>(head.data()), static_cast<std::streamsize>(head.size()));
        head.resize(static_cast<size_t>(in.gcount()));
        Reader r{head};
        Info info;
        if (!read_header(r, info)) continue;
        info.file = name;
        out.push_back(std::move(info));
    }
    std::sort(out.begin(), out.end(), [](const Info& a, const Info& b) {
        return a.date != b.date ? a.date > b.date : a.file > b.file;
    });
    if (out.size() > kMaxListed) out.resize(kMaxListed);
    return out;
}

std::vector<uint8_t> encode_list(const std::vector<Info>& list) {
    Writer w;
    w.num(static_cast<uint32_t>(list.size()));
    for (const Info& info : list) {
        w.str(info.file);
        write_info(w, info);
    }
    return w.v;
}

void decode_list(const std::vector<uint8_t>& data) {
    Reader r{data};
    std::vector<Info> list;
    for (uint32_t i = 0, n = r.num<uint32_t>(); i < n && r.ok && i < kMaxListed; ++i) {
        const std::string file = r.str();
        Info info = read_info(r);
        info.file = file;
        list.push_back(std::move(info));
    }
    if (r.ok) g_list = std::move(list);
}

void hide(int code) {
    if (std::find(g_hidden.begin(), g_hidden.end(), code) == g_hidden.end()) g_hidden.push_back(code);
}

void draw() {
    if (g_watching) {
        overlay::corner_left(text(g_live ? Text::Live : Text::Watching), 0xffffffffu);
        return;
    }
    if (g_question && !net::replaying()) overlay::panel({text(Text::Keep), text(Text::KeepKeys)}, 70);
}

}  // namespace

// --- The game's calls ------------------------------------------------------------------------

void game_started(const Info& info) {
    if (busy() || g_game) return;
    g_game = Game{info, journal::frames()};
    g_question.reset();  // a new game: the last one's question goes
}

void game_ended(int points0, int points1, int level, const std::string& server, int ranked_player) {
    if (busy() || !g_game) return;
    if (points0 == g_game->info.points[0] && points1 == g_game->info.points[1]) {
        g_game.reset();  // nothing was played: the same score would go in again
        return;
    }
    Question q;
    q.journal = journal::snapshot();
    q.start = g_game->start;
    q.info = g_game->info;
    q.info.points[0] = points0;
    q.info.points[1] = points1;
    q.info.level = level;
    q.info.date = std::time(nullptr);
    q.info.seconds = seconds_from(q.journal, q.start);
    q.asked_at = SDL_GetTicks();
    if (ranked_player == 0 || ranked_player == 1)
        ranking::submit(server, encode(q), ranked_player, q.info.mode, q.info.points[ranked_player],
                        q.info.names[ranked_player], q.info.level, q.info.seconds);
    g_question = std::move(q);
    g_game.reset();
}

void refresh_list() {
    if (!busy()) g_list_wanted = true;
}

const std::vector<Info>& list() { return g_list; }

void remove(const std::string& file) {
    if (busy() || !plain_name(file)) return;
    std::error_code ec;
    fs::remove(folder() / file, ec);
}

void watch(const std::string& file, const std::string& back_arg) {
    if (busy() || net::active()) return;
    g_request = Request{file, back_arg, {}};
}

void watch_data(std::vector<uint8_t> bytes, const std::string& back_arg) {
    if (busy() || net::active() || bytes.empty()) return;
    g_request = Request{{}, back_arg, std::move(bytes)};
}

void set_words(std::string (*words)(Text)) {
    g_words = words;
    static bool added = false;
    if (!added) overlay::add_layer(draw);
    added = true;
}

// --- Engine side -----------------------------------------------------------------------------

void filter_input(InputFrame& f) {
    std::erase_if(g_hidden, [&f](int code) { return !f.has_key(code); });
    if (g_question && SDL_GetTicks() - g_question->asked_at > kAskMs) g_question.reset();
    if (g_question) {
        // S(í), Y(es), O(ui): yes. N(o), Esc: no.
        static constexpr int kYes[] = {_s, _y, _o}, kNo[] = {_n, _esc};
        const auto pressed = [&f](int code) { return f.has_key(code) || f.scan_code == code; };
        bool yes = false, no = false;
        for (int code : kYes) yes |= pressed(code);
        for (int code : kNo) no |= pressed(code);
        if (yes || no) {
            for (int code : kYes)
                if (pressed(code)) hide(code);
            for (int code : kNo)
                if (pressed(code)) hide(code);
            if (yes) {
                const std::string name = keep(*g_question);
                overlay::notice(name.empty() ? text(Text::NotKept) : text(Text::Kept, name));
            }
            g_question.reset();
        }
    }
    for (int code : g_hidden) {
        f.keys[code >> 3] &= static_cast<uint8_t>(~(1 << (code & 7)));
        if (f.scan_code == code) f.scan_code = 0, f.ascii = 0;
    }
}

std::optional<Watch> poll() {
    if (busy()) return std::nullopt;
    if (g_list_wanted) {
        // What the game sees of the list changes here, at the start of a frame.
        g_list_wanted = false;
        g_list = read_list();
        journal::add_event(journal::kEventReplays, encode_list(g_list));
    }
    if (!g_request) return std::nullopt;
    const Request request = std::move(*g_request);
    g_request.reset();
    std::optional<Watch> w = load(request);
    if (!w) overlay::notice(text(Text::Unreadable));
    return w;
}

void apply_event(const journal::Event& e) {
    if (e.kind == journal::kEventReplays) decode_list(e.data);
}

void new_run() {
    g_game.reset();
    g_list.clear();
    g_list_wanted = false;
    g_request.reset();
}

void begin_watch(const Watch& w) {
    g_watching = true;
    g_live = w.live;
    g_question.reset();
}

void end_watch() {
    g_watching = false;
    hide(_esc);  // the Esc that ended it, while still held, is not for the game
}

bool watching() { return g_watching; }

void mismatch() { overlay::notice(text(Text::Mismatch)); }

void live_ended() { overlay::notice(text(Text::LiveEnded)); }

void loading(int done, int total) {
    overlay::page({text(g_live ? Text::LiveLoading : Text::Loading, std::to_string(total > 0 ? done * 100 / total : 0) + "%")});
}

}  // namespace fx::replay
