#include "engine/ranking.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <optional>

#include "engine/bytes.hpp"
#include "engine/net.hpp"
#include "engine/overlay.hpp"
#include "engine/replay.hpp"
#include "engine/socket.hpp"

namespace fx::ranking {

namespace {

constexpr uint64_t kListMs = 8000, kSubmitMs = 60000, kDownloadMs = 30000;  // how long each may take
constexpr size_t kMaxReplay = 4 << 20;  // as the server
constexpr size_t kMaxEntries = 50;

std::string (*g_words)(Text) = nullptr;

std::string text(Text id, const std::string& arg = {}) {
    std::string s = g_words ? g_words(id) : std::string();
    if (const size_t at = s.find("%s"); at != std::string::npos) s.replace(at, 2, arg);
    return s;
}

bool busy() { return net::replaying() || replay::watching(); }

std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> out;
    for (size_t pos = 0;;) {
        const size_t tab = line.find('\t', pos);
        out.push_back(line.substr(pos, tab == std::string::npos ? std::string::npos : tab - pos));
        if (tab == std::string::npos) return out;
        pos = tab + 1;
    }
}

// A connection to the game server for one question.
struct Request {
    sock::Link link;
    bool connected = false;
    uint64_t started = 0, limit = 0;
    std::string greeting;

    Request(const std::string& server, std::string first_line, uint64_t ms) : greeting(std::move(first_line)) {
        started = SDL_GetTicks();
        limit = ms;
        std::string where = server;
        const size_t a = where.find_first_not_of(" \t"), b = where.find_last_not_of(" \t");
        where = a == std::string::npos ? std::string() : where.substr(a, b - a + 1);
        if (where.empty() || !sock::startup()) return;
        const size_t colon = where.rfind(':');
        uint16_t port = net::kDefaultServerPort;
        if (colon != std::string::npos && colon + 1 < where.size()) port = static_cast<uint16_t>(std::atoi(where.c_str() + colon + 1));
        link = sock::Link(sock::connect_tcp(where.substr(0, colon), port));
    }
    // Connects and greets. False when it failed (or took too long); `ready`
    // once lines can be read.
    bool step(bool& ready) {
        ready = false;
        if (SDL_GetTicks() - started > limit || link.handle() == sock::kInvalid) return false;
        if (!connected) {
            const int st = sock::connect_state(link.handle());
            if (st < 0) return false;
            if (st == 0) return true;
            connected = true;
            link.send_line(greeting);
        }
        const bool alive = link.pump();
        ready = true;
        return alive || link.buffered() > 0;
    }
};

// The list.
struct ListRequest : Request {
    int mode = 0;
    std::vector<Entry> entries;
    using Request::Request;
};
std::unique_ptr<ListRequest> g_list;
Status g_status = Status::Idle;
int g_mode = 0;
std::vector<Entry> g_entries;
std::optional<int> g_unreachable;  // refresh() had no server to ask (the mode)

// Sending a score.
struct Submit : Request {
    std::vector<uint8_t> replay;
    bool sent = false;
    using Request::Request;
};
std::vector<std::unique_ptr<Submit>> g_submits;

// A replay on its way to be watched.
struct Download : Request {
    std::string back_arg;
    std::optional<size_t> size;
    std::vector<uint8_t> data;
    using Request::Request;
};
std::unique_ptr<Download> g_download;

// A player's profile.
struct ProfileRequest : Request {
    Profile profile;
    using Request::Request;
};
std::unique_ptr<ProfileRequest> g_profile_request;
ProfileStatus g_profile_status = ProfileStatus::Idle;
Profile g_profile;

// Taking a nickname.
struct ClaimRequest : Request {
    std::string nick;
    using Request::Request;
};
std::unique_ptr<ClaimRequest> g_claim_request;
Claim g_claim = Claim::None;
std::string g_claimed_nick;

std::vector<uint8_t> encode(Status status, int mode, const std::vector<Entry>& entries) {
    Writer w;
    w.num(static_cast<uint8_t>(status)).num(static_cast<int32_t>(mode)).num(static_cast<uint32_t>(entries.size()));
    for (const Entry& e : entries) {
        w.str(e.id).str(e.nick).num(static_cast<int32_t>(e.points)).num(static_cast<int32_t>(e.level));
        w.num(static_cast<int32_t>(e.seconds)).num(static_cast<int32_t>(e.players)).num(e.date);
    }
    for (const Entry& e : entries) w.str(e.country);  // (after: older journals end before them)
    return w.v;
}

void decode(const std::vector<uint8_t>& data) {
    Reader r{data};
    const auto status = static_cast<Status>(r.num<uint8_t>());
    const int mode = r.num<int32_t>();
    std::vector<Entry> entries;
    for (uint32_t i = 0, n = r.num<uint32_t>(); i < n && r.ok && i < kMaxEntries; ++i) {
        Entry e;
        e.id = r.str();
        e.nick = r.str();
        e.points = r.num<int32_t>();
        e.level = r.num<int32_t>();
        e.seconds = r.num<int32_t>();
        e.players = r.num<int32_t>();
        e.date = r.num<int64_t>();
        entries.push_back(std::move(e));
    }
    if (r.ok && r.pos < data.size())
        for (Entry& e : entries) e.country = r.str();
    if (!r.ok) return;
    g_status = status;
    g_mode = mode;
    g_entries = std::move(entries);
}

// What the game sees changes here, at the start of a frame, and goes into the journal.
void publish(Status status, int mode, std::vector<Entry> entries) {
    g_status = status;
    g_mode = mode;
    g_entries = std::move(entries);
    journal::add_event(journal::kEventRanking, encode(g_status, g_mode, g_entries));
}

void list_step() {
    if (g_unreachable) {
        publish(Status::Failed, *g_unreachable, {});
        g_unreachable.reset();
    }
    if (!g_list) return;
    ListRequest& q = *g_list;
    bool ready = false;
    const bool ok = q.step(ready);
    std::string line;
    while (ready && q.link.next_line(line)) {
        if (line == "END") {
            const int mode = q.mode;
            std::vector<Entry> entries = std::move(q.entries);
            g_list.reset();
            return publish(Status::Ready, mode, std::move(entries));
        }
        const std::vector<std::string> f = fields(line);
        if (f[0] == "SCORE" && f.size() >= 8 && q.entries.size() < kMaxEntries) {
            Entry e;
            e.id = f[1];
            e.nick = f[2];
            e.points = std::atoi(f[3].c_str());
            e.level = std::atoi(f[4].c_str());
            e.date = std::atoll(f[5].c_str());
            e.seconds = std::atoi(f[6].c_str());
            e.players = std::atoi(f[7].c_str());
            if (f.size() >= 9) e.country = f[8].substr(0, 2);
            q.entries.push_back(std::move(e));
        }
    }
    if (!ok) {
        const int mode = q.mode;
        g_list.reset();
        publish(Status::Failed, mode, {});
    }
}

// Returns false once the submission is over.
bool submit_step(Submit& q) {
    bool ready = false;
    const bool ok = q.step(ready);
    std::string line;
    while (ready && q.link.next_line(line)) {
        if (line == "SEND" && !q.sent) {
            q.link.send_raw(q.replay);
            q.link.flush();
            q.sent = true;
        } else if (line.starts_with("RANK ")) {
            overlay::notice(text(Text::Entered, line.substr(5)));
            return false;
        } else {
            return false;  // NO, or an error: nothing to say
        }
    }
    return ok;
}

// Returns false once the download is over (watching it, or failed).
bool download_step(Download& q) {
    bool ready = false;
    const bool ok = q.step(ready);
    if (!ready) {
        if (!ok) overlay::notice(text(Text::DownloadFailed));
        return ok;
    }
    std::string line;
    if (!q.size) {
        if (!q.link.next_line(line)) {
            if (!ok) overlay::notice(text(Text::DownloadFailed));
            return ok;
        }
        const std::vector<std::string> f = fields(line);
        const long long size = f.size() >= 2 && f[0] == "DATA" ? std::atoll(f[1].c_str()) : 0;
        if (size <= 0 || size > static_cast<long long>(kMaxReplay)) {
            overlay::notice(text(Text::DownloadFailed));
            return false;
        }
        q.size = static_cast<size_t>(size);
    }
    const std::vector<uint8_t> bytes = q.link.take_input();
    q.data.insert(q.data.end(), bytes.begin(), bytes.begin() + std::min(bytes.size(), *q.size - q.data.size()));
    if (q.data.size() == *q.size) {
        replay::watch_data(std::move(q.data), q.back_arg);
        return false;
    }
    if (!ok) overlay::notice(text(Text::DownloadFailed));
    return ok;
}

std::vector<uint8_t> encode_profile(ProfileStatus status, const Profile& p) {
    Writer w;
    w.num(static_cast<uint8_t>(status)).str(p.asked).str(p.nick).str(p.country).num(p.first);
    w.num(static_cast<int32_t>(p.games)).num(static_cast<int32_t>(p.online)).num(p.seconds);
    w.num(static_cast<uint32_t>(p.best.size()));
    for (const Best& b : p.best) {
        w.num(static_cast<int32_t>(b.mode)).num(static_cast<int32_t>(b.points)).num(static_cast<int32_t>(b.level));
        w.num(static_cast<int32_t>(b.place)).num(b.date).str(b.id);
    }
    w.num(p.achievements);  // (last: older journals end before it)
    return w.v;
}

void decode_profile(const std::vector<uint8_t>& data) {
    Reader r{data};
    const auto status = static_cast<ProfileStatus>(r.num<uint8_t>());
    Profile p;
    p.asked = r.str();
    p.nick = r.str();
    p.country = r.str();
    p.first = r.num<int64_t>();
    p.games = r.num<int32_t>();
    p.online = r.num<int32_t>();
    p.seconds = r.num<int64_t>();
    for (uint32_t i = 0, n = r.num<uint32_t>(); i < n && r.ok && i < 8; ++i) {
        Best b;
        b.mode = r.num<int32_t>();
        b.points = r.num<int32_t>();
        b.level = r.num<int32_t>();
        b.place = r.num<int32_t>();
        b.date = r.num<int64_t>();
        b.id = r.str();
        p.best.push_back(std::move(b));
    }
    if (r.ok && r.pos < data.size()) p.achievements = r.num<uint32_t>();
    if (!r.ok) return;
    g_profile_status = status;
    g_profile = std::move(p);
}

void publish_profile(ProfileStatus status, Profile p) {
    g_profile_status = status;
    g_profile = std::move(p);
    journal::add_event(journal::kEventProfile, encode_profile(g_profile_status, g_profile));
}

void profile_step() {
    if (!g_profile_request) return;
    ProfileRequest& q = *g_profile_request;
    bool ready = false;
    const bool ok = q.step(ready);
    std::string line;
    while (ready && q.link.next_line(line)) {
        const std::vector<std::string> f = fields(line);
        if (line == "END" || line.starts_with("ERROR")) {
            Profile p = std::move(q.profile);
            g_profile_request.reset();
            return publish_profile(line == "END" ? ProfileStatus::Ready : ProfileStatus::Unknown, std::move(p));
        }
        if (f[0] == "PLAYER" && f.size() >= 8) {
            q.profile.country = f[1].substr(0, 2);
            q.profile.first = std::atoll(f[2].c_str());
            q.profile.games = std::atoi(f[4].c_str());
            q.profile.online = std::atoi(f[5].c_str());
            q.profile.seconds = std::atoll(f[6].c_str());
            q.profile.nick = f[7];
        }
        if (f[0] == "LOGROS" && f.size() >= 2) q.profile.achievements = static_cast<uint32_t>(std::strtoul(f[1].c_str(), nullptr, 10));
        if (f[0] == "BEST" && f.size() >= 7 && q.profile.best.size() < 8) {
            Best b;
            b.mode = std::atoi(f[1].c_str());
            b.points = std::atoi(f[2].c_str());
            b.level = std::atoi(f[3].c_str());
            b.date = std::atoll(f[4].c_str());
            b.place = std::atoi(f[5].c_str());
            b.id = f[6] == "-" ? std::string() : f[6];
            q.profile.best.push_back(std::move(b));
        }
    }
    if (!ok) {
        Profile p;
        p.asked = q.profile.asked;
        g_profile_request.reset();
        publish_profile(ProfileStatus::Failed, std::move(p));
    }
}

void publish_claim(Claim claim, const std::string& nick) {
    g_claim = claim;
    g_claimed_nick = nick;
    Writer w;
    w.num(static_cast<uint8_t>(claim)).str(nick);
    journal::add_event(journal::kEventClaim, w.v);
}

void claim_step() {
    if (!g_claim_request) return;
    ClaimRequest& q = *g_claim_request;
    bool ready = false;
    const bool ok = q.step(ready);
    std::string line;
    if (ready && q.link.next_line(line)) {
        const std::string nick = q.nick;
        g_claim_request.reset();
        return publish_claim(line == "OK" ? Claim::Ok : line == "TAKEN" ? Claim::Taken : Claim::Failed, nick);
    }
    if (!ok) {
        const std::string nick = q.nick;
        g_claim_request.reset();
        publish_claim(Claim::Failed, nick);
    }
}

void draw() {
    if (g_download) overlay::lines({text(Text::Downloading)}, net::status_place());
}

}  // namespace

void refresh(const std::string& server, int mode) {
    // Nothing the game sees changes here (it is in the middle of a frame):
    // poll() makes the changes at the start of the next one.
    if (busy() || (g_list && g_list->mode == mode)) return;
    // Another mode's list on its way is no longer wanted: the screen waits for
    // this one (it shows a list only when its mode is the one chosen).
    g_list = std::make_unique<ListRequest>(server, "PXSERVER 1 RANKING\t" + std::to_string(mode), kListMs);
    g_list->mode = mode;
    if (g_list->link.handle() == sock::kInvalid) {
        g_list.reset();
        g_unreachable = mode;
    }
}

Status status() { return g_status; }
int mode() { return g_mode; }
const std::vector<Entry>& entries() { return g_entries; }

void watch(const std::string& server, const std::string& id, const std::string& back_arg) {
    if (busy() || g_download || net::active()) return;
    g_download = std::make_unique<Download>(server, "PXSERVER 1 REPLAY\t" + id, kDownloadMs);
    g_download->back_arg = back_arg;
}

void ask_profile(const std::string& server, const std::string& nick) {
    if (busy() || (g_profile_request && g_profile_request->profile.asked == nick)) return;
    g_profile_request = std::make_unique<ProfileRequest>(server, "PXSERVER 1 PROFILE\t" + nick, kListMs);
    g_profile_request->profile.asked = nick;  // a profile still on its way for someone else is not wanted now
}

ProfileStatus profile_status() { return g_profile_status; }
const Profile& profile() { return g_profile; }

void claim(const std::string& server, const std::string& nick) {
    if (busy() || net::own_key().empty()) return;
    g_claim_request = std::make_unique<ClaimRequest>(
        server, "PXSERVER 1 NICK\t" + nick + "\t" + net::own_key() + "\t" + net::own_country(), kListMs);
    g_claim_request->nick = nick;
}

Claim claimed() { return g_claim; }
const std::string& claimed_nick() { return g_claimed_nick; }

void set_words(std::string (*words)(Text)) {
    g_words = words;
    static bool added = false;
    if (!added) overlay::add_layer(draw);
    added = true;
}

void submit(const std::string& server, std::vector<uint8_t> replay, int player, int mode, int points,
            const std::string& nick, int level, int seconds) {
    if (replay.empty() || replay.size() > kMaxReplay || points <= 0) return;
    const std::string line = "PXSERVER 1 SCORE\t" + std::to_string(player) + "\t" + std::to_string(mode) + "\t" +
                             std::to_string(points) + "\t" + std::to_string(replay.size()) + "\t" + nick + "\t" +
                             net::own_key() + "\t" + net::own_country() + "\t" + std::to_string(level) + "\t" +
                             std::to_string(seconds);
    auto q = std::make_unique<Submit>(server, line, kSubmitMs);
    q->replay = std::move(replay);
    if (q->link.handle() != sock::kInvalid) g_submits.push_back(std::move(q));
}

void poll() {
    // Sending scores and downloading go on whatever the run is doing; the
    // list is the game's, and stays as it is while the run is someone's past.
    std::erase_if(g_submits, [](const std::unique_ptr<Submit>& q) { return !submit_step(*q); });
    if (g_download && !download_step(*g_download)) g_download.reset();
    if (!busy()) {
        list_step();
        profile_step();
        claim_step();
    }
}

void apply_event(const journal::Event& e) {
    if (e.kind == journal::kEventRanking) decode(e.data);
    if (e.kind == journal::kEventProfile) decode_profile(e.data);
    if (e.kind == journal::kEventClaim) {
        Reader r{e.data};
        const auto claim = static_cast<Claim>(r.num<uint8_t>());
        const std::string nick = r.str();
        if (r.ok) g_claim = claim, g_claimed_nick = nick;
    }
}

void new_run() {
    g_list.reset();
    g_unreachable.reset();
    g_status = Status::Idle;
    g_mode = 0;
    g_entries.clear();
    g_profile_request.reset();
    g_profile_status = ProfileStatus::Idle;
    g_profile = Profile{};
    g_claim_request.reset();
    g_claim = Claim::None;
    g_claimed_nick.clear();
}

}  // namespace fx::ranking
