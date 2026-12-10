// Updates of the port (see update.hpp).
#include "launcher/update.hpp"

#include <SDL3/SDL.h>

#include <atomic>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#endif

#include "engine/files.hpp"

#ifndef PIXPANG_VERSION
#define PIXPANG_VERSION "dev"
#endif
#ifndef PIXPANG_UPDATE_URL
#define PIXPANG_UPDATE_URL ""
#endif

namespace launcher::update {
namespace {

namespace fs = std::filesystem;

constexpr uint64_t kManifestLimit = 64 * 1024;
constexpr uint64_t kFileLimit = 256ull * 1024 * 1024;

// --- SHA-256 -------------------------------------------------------------------------

std::string sha256(const std::vector<uint8_t>& data) {
    static constexpr uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::vector<uint8_t> m(data);
    const uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    m.push_back(0x80);
    while (m.size() % 64 != 56) m.push_back(0);
    for (int i = 7; i >= 0; --i) m.push_back(static_cast<uint8_t>(bits >> (i * 8)));
    for (size_t off = 0; off < m.size(); off += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            const uint8_t* p = &m[off + 4 * i];
            w[i] = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = std::rotr(w[i - 15], 7) ^ std::rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = std::rotr(w[i - 2], 17) ^ std::rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t s1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
            const uint32_t t1 = hh + s1 + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const uint32_t t2 = (std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += hh;
    }
    std::string hex;
    char part[9];
    for (uint32_t v : h) {
        std::snprintf(part, sizeof part, "%08x", v);
        hex += part;
    }
    return hex;
}

// --- HTTP ------------------------------------------------------------------------------

using Progress = std::function<void(uint64_t done, uint64_t total)>;

#ifdef _WIN32

std::wstring widen(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

struct Handle {
    HINTERNET h = nullptr;
    Handle(HINTERNET handle) : h(handle) {}
    Handle(const Handle&) = delete;
    ~Handle() {
        if (h) WinHttpCloseHandle(h);
    }
};

// The body of `url` (WinHTTP: HTTPS and the system's proxy settings).
std::optional<std::vector<uint8_t>> http_get(const std::string& url, uint64_t limit, const Progress& progress,
                                             std::string& why) {
    const std::wstring wurl = widen(url);
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof uc;
    uc.dwSchemeLength = uc.dwHostNameLength = uc.dwUrlPathLength = uc.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) {
        why = "bad address";
        return std::nullopt;
    }
    const std::wstring host(uc.lpszHostName, uc.dwHostNameLength);
    std::wstring path(uc.lpszUrlPath, uc.dwUrlPathLength);
    path += std::wstring(uc.lpszExtraInfo, uc.dwExtraInfoLength);
#ifdef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
    const DWORD access = WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
#else
    const DWORD access = WINHTTP_ACCESS_TYPE_DEFAULT_PROXY;
#endif
    const std::wstring agent = widen("Mozilla/5.0 (compatible; PiXPang-launcher/" PIXPANG_VERSION ")");
    Handle session(WinHttpOpen(agent.c_str(), access, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session.h) {
        why = "WinHttpOpen " + std::to_string(GetLastError());
        return std::nullopt;
    }
    WinHttpSetTimeouts(session.h, 10000, 10000, 15000, 30000);
    Handle connection(WinHttpConnect(session.h, host.c_str(), uc.nPort, 0));
    Handle request(connection.h ? WinHttpOpenRequest(connection.h, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                                     WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                     uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)
                                 : nullptr);
    if (!request.h ||
        !WinHttpSendRequest(request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.h, nullptr)) {
        why = "no connection (" + std::to_string(GetLastError()) + ")";
        return std::nullopt;
    }
    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                        &status, &size, WINHTTP_NO_HEADER_INDEX);
    if (status != 200) {
        why = "HTTP " + std::to_string(status);
        return std::nullopt;
    }
    DWORD length = 0;
    size = sizeof length;
    const uint64_t total = WinHttpQueryHeaders(request.h, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                                               WINHTTP_HEADER_NAME_BY_INDEX, &length, &size, WINHTTP_NO_HEADER_INDEX)
                               ? length
                               : 0;
    std::vector<uint8_t> body;
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.h, &available)) {
            why = "connection lost (" + std::to_string(GetLastError()) + ")";
            return std::nullopt;
        }
        if (available == 0) break;
        const size_t had = body.size();
        if (had + available > limit) {
            why = "too big";
            return std::nullopt;
        }
        body.resize(had + available);
        DWORD got = 0;
        if (!WinHttpReadData(request.h, body.data() + had, available, &got)) {
            why = "connection lost (" + std::to_string(GetLastError()) + ")";
            return std::nullopt;
        }
        body.resize(had + got);
        if (progress) progress(body.size(), total);
    }
    return body;
}

#else

// The body of `url`, through curl (installed almost everywhere).
std::optional<std::vector<uint8_t>> http_get(const std::string& url, uint64_t limit, const Progress&,
                                             std::string& why) {
    const std::string max = std::to_string(limit);
    const char* args[] = {"curl", "-fsSL", "--max-time", "900", "--max-filesize", max.c_str(), url.c_str(), nullptr};
    SDL_Process* process = SDL_CreateProcess(args, true);
    if (!process) {
        why = std::string("curl: ") + SDL_GetError();
        return std::nullopt;
    }
    size_t size = 0;
    int code = -1;
    void* out = SDL_ReadProcess(process, &size, &code);
    std::optional<std::vector<uint8_t>> body;
    if (out && code == 0) body.emplace(static_cast<uint8_t*>(out), static_cast<uint8_t*>(out) + size);
    else why = "curl exit " + std::to_string(code);
    SDL_free(out);
    SDL_DestroyProcess(process);
    return body;
}

#endif

// --- What the server offers ------------------------------------------------------------

struct File {
    std::string name, sha256, url;
    uint64_t size = 0;
};

struct Manifest {
    std::string version;
    std::vector<File> files;
};

// A plain file name: no folders, nothing hidden.
bool valid_name(const std::string& name) {
    if (name.empty() || name.size() > 64 || name[0] == '.') return false;
    for (char c : name)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
              c == '-'))
            return false;
    return true;
}

bool valid_hash(const std::string& hex) {
    if (hex.size() != 64) return false;
    for (char c : hex)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

// `url` as written in the manifest: relative ones are next to the manifest.
std::string resolve_url(const std::string& url, const std::string& manifest_url) {
    if (url.find("://") != std::string::npos) return url;
    const std::string base = manifest_url.substr(0, manifest_url.find('?'));
    return base.substr(0, base.rfind('/') + 1) + url;
}

std::optional<Manifest> parse(const std::string& text, const std::string& url, std::string& why) {
    Manifest m;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.starts_with("version=")) m.version = line.substr(8);
        if (!line.starts_with("archivo=")) continue;
        File f;
        std::istringstream fields(line.substr(8));
        std::string where;
        if (!(fields >> f.name >> f.size >> f.sha256 >> where)) {
            why = "bad line: " + line;
            return std::nullopt;
        }
        f.url = resolve_url(where, url);
        if (!valid_name(f.name) || !valid_hash(f.sha256) || f.size == 0 || f.size > kFileLimit) {
            why = "bad file: " + line;
            return std::nullopt;
        }
        m.files.push_back(std::move(f));
    }
    if (m.version.empty() || m.files.empty()) {
        why = "no version or no files";
        return std::nullopt;
    }
    return m;
}

// --- State shared with the background work ---------------------------------------------

struct Shared {
    std::mutex mutex;
    State state = State::Idle;
    Manifest manifest;
    std::string error;
    std::atomic<float> progress{0};
};

// Never destroyed: a download may still be running when the program ends.
Shared& shared() {
    static Shared* s = new Shared;
    return *s;
}

void set_state(State state, const std::string& error = {}) {
    std::lock_guard lock(shared().mutex);
    shared().state = state;
    if (!error.empty()) {
        shared().error = error;
        SDL_Log("update: %s", error.c_str());
    }
}

fs::path launcher_dir() {
    const char* base = SDL_GetBasePath();
    if (!base) return fs::current_path();
    const std::string b(base);
    return fs::path(std::u8string(b.begin(), b.end()));
}

std::string utf8(const fs::path& p) {
    const auto u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
}

void look(const std::string& url) {
    // A different address each time, so no cache in between answers with an old copy.
    const std::string fresh =
        url + (url.find('?') == std::string::npos ? "?" : "&") + std::to_string(std::time(nullptr));
    std::string why;
    const auto body = http_get(fresh, kManifestLimit, nullptr, why);
    const auto manifest = body ? parse(std::string(body->begin(), body->end()), url, why) : std::nullopt;
    if (!manifest) {
        set_state(State::UpToDate, url + ": " + why);
        return;
    }
    std::lock_guard lock(shared().mutex);
    shared().manifest = *manifest;
    shared().state = compare_versions(manifest->version, PIXPANG_VERSION) > 0 ? State::Available : State::UpToDate;
}

// Puts every downloaded <name>.new in place of <name>, keeping the current one
// as <name>.old. All or nothing: a failure puts back what was already moved.
bool swap_in(const fs::path& dir, const std::vector<File>& files, std::string& why) {
    std::vector<std::pair<fs::path, fs::path>> kept;  // current file, where it went
    std::vector<fs::path> placed;
    auto undo = [&] {
        std::error_code ec;
        for (const fs::path& p : placed) fs::remove(p, ec);
        for (const auto& [current, old] : kept) fs::rename(old, current, ec);
    };
    for (const File& f : files) {
        const fs::path target = dir / f.name;
        std::error_code ec;
        if (fs::exists(target, ec)) {
            fs::path old = dir / (f.name + ".old");
            fs::remove(old, ec);  // fails while that program still runs: take another name
            for (int i = 2; fs::exists(old, ec); ++i) old = dir / (f.name + ".old" + std::to_string(i));
            fs::rename(target, old, ec);
            if (ec) {
                why = "cannot move " + f.name + ": " + ec.message();
                undo();
                return false;
            }
            kept.emplace_back(target, old);
        }
        fs::rename(dir / (f.name + ".new"), target, ec);
        if (ec) {
            why = "cannot place " + f.name + ": " + ec.message();
            undo();
            return false;
        }
        placed.push_back(target);
#ifndef _WIN32
        fs::permissions(target, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec,
                        fs::perm_options::add, ec);
#endif
    }
    return true;
}

void download(Manifest manifest) {
    const fs::path dir = launcher_dir();
    uint64_t total = 0, done = 0;
    for (const File& f : manifest.files) total += f.size;
    auto fail = [&](const std::string& why) {
        std::error_code ec;
        for (const File& f : manifest.files) fs::remove(dir / (f.name + ".new"), ec);
        set_state(State::Failed, why);
    };
    for (const File& f : manifest.files) {
        std::string why;
        const auto body = http_get(f.url, f.size, [&](uint64_t got, uint64_t) {
            shared().progress = static_cast<float>(done + got) / static_cast<float>(total);
        }, why);
        if (!body) return fail(f.url + ": " + why);
        if (body->size() != f.size || sha256(*body) != f.sha256) return fail(f.name + ": wrong size or SHA-256");
        if (!fx::write_file(dir / (f.name + ".new"), body->data(), body->size()))
            return fail("cannot write " + utf8(dir / (f.name + ".new")));
        done += f.size;
        shared().progress = static_cast<float>(done) / static_cast<float>(total);
    }
    std::string why;
    if (!swap_in(dir, manifest.files, why)) return fail(why);
    set_state(State::Installed);
}

}  // namespace

void check(const std::string& url) {
    const std::string where = url.empty() ? PIXPANG_UPDATE_URL : url;
    if (where.empty()) return;
    set_state(State::Checking);
    std::thread(look, where).detach();
}

void install() {
    Manifest manifest;
    {
        std::lock_guard lock(shared().mutex);
        if (shared().state != State::Available && shared().state != State::Failed) return;
        if (shared().manifest.files.empty()) return;
        manifest = shared().manifest;
        shared().state = State::Downloading;
        shared().progress = 0;
    }
    std::thread(download, std::move(manifest)).detach();
}

State state() {
    std::lock_guard lock(shared().mutex);
    return shared().state;
}

std::string latest() {
    std::lock_guard lock(shared().mutex);
    return shared().manifest.version;
}

float progress() { return shared().progress; }

std::string error() {
    std::lock_guard lock(shared().mutex);
    return shared().error;
}

void clean_up() {
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(launcher_dir(), ec)) {
        const std::string name = utf8(entry.path().filename());
        const size_t dot = name.rfind(".old");
        bool old = dot != std::string::npos && dot > 0;
        for (size_t i = dot + 4; old && i < name.size(); ++i) old = name[i] >= '0' && name[i] <= '9';
        if (old || (name.size() > 4 && name.ends_with(".new"))) fs::remove(entry.path(), ec);
    }
}

int compare_versions(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() || j < b.size()) {
        long long x = 0, y = 0;
        for (; i < a.size() && a[i] != '.'; ++i)
            if (a[i] >= '0' && a[i] <= '9') x = x * 10 + (a[i] - '0');
        for (; j < b.size() && b[j] != '.'; ++j)
            if (b[j] >= '0' && b[j] <= '9') y = y * 10 + (b[j] - '0');
        if (x != y) return x < y ? -1 : 1;
        ++i, ++j;
    }
    return 0;
}

}  // namespace launcher::update
