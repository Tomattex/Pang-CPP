#include "engine/files.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>

#include <SDL3/SDL.h>

#include "stb_image.h"

namespace fx {

namespace {
fs::path g_data_dir = fs::current_path();

std::string lower(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

// Online play: the host's saved data, by relative path (see use_saved_data()).
struct SavedData {
    bool active = false, write_through = false;
    std::map<std::string, std::vector<uint8_t>> files;
} g_saved;

// What PiX Pang writes or a player adds: everything else is the game itself.
// (rec/ holds the port's replays, which the game never reads: they stay out of
// journals, or every replay would carry all the earlier ones.)
constexpr std::string_view kSavedFiles[] = {"opciones.dat", "records.dat", "chetos",
                                            "tour.sav",     "partida.dat", "partida.png"};
constexpr std::string_view kSavedDirs[] = {"pantallas/", "custom/"};
constexpr std::string_view kGameDirs[] = {"fpg", "fnt", "wav", "cd-ogg", "tour", "cosas", "fondos", "lng"};

// `path` relative to the data directory, lower case with '/'; "" if outside.
std::string relative_key(const fs::path& path) {
    std::error_code ec;
    const fs::path abs = fs::absolute(path, ec).lexically_normal();
    const fs::path rel = abs.lexically_relative(fs::absolute(g_data_dir, ec).lexically_normal());
    const auto u8 = rel.generic_u8string();
    std::string key(u8.begin(), u8.end());
    if (key.empty() || key == "." || key.starts_with("..")) return {};
    return lower(key);
}

bool is_saved_data(std::string_view key) {
    for (std::string_view f : kSavedFiles)
        if (key == f) return true;
    for (std::string_view d : kSavedDirs)
        if (key.starts_with(d)) return true;
    return false;
}

// True when a session serves `path` from the host's saved data; sets its key.
bool from_saved_data(const fs::path& path, std::string& key) {
    if (!g_saved.active) return false;
    key = relative_key(path);
    return !key.empty() && is_saved_data(key);
}

void hash_bytes(uint64_t& h, const void* data, size_t size) {
    const auto* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) h = (h ^ p[i]) * 0x100000001b3ull;  // FNV-1a
}
}  // namespace

const fs::path& data_dir() { return g_data_dir; }
void set_data_dir(fs::path dir) { g_data_dir = std::move(dir); }

std::optional<fs::path> find_data_dir(const fs::path& start, const fs::path& marker) {
    std::error_code ec;
    for (fs::path dir = fs::absolute(start, ec); !dir.empty(); dir = dir.parent_path()) {
        if (fs::exists(dir / marker, ec)) return dir;
        if (dir == dir.parent_path()) break;
    }
    return std::nullopt;
}

bool locate_data_dir(const fs::path& marker) {
    auto dir = find_data_dir(fs::current_path(), marker);
    if (!dir) {
        if (const char* base = SDL_GetBasePath()) {
            const std::string_view b(base);
            dir = find_data_dir(fs::path(std::u8string(b.begin(), b.end())), marker);
        }
    }
    if (dir) g_data_dir = *dir;
    return dir.has_value();
}

fs::path resolve(std::string_view fenix_path) {
    std::string p(fenix_path);
    std::replace(p.begin(), p.end(), '\\', '/');

    std::string_view rest = p;
    static constexpr std::string_view kInstallDir = "c:/pixpang/";
    if (lower(rest.substr(0, kInstallDir.size())) == kInstallDir) rest.remove_prefix(kInstallDir.size());
    while (rest.starts_with("./")) rest.remove_prefix(2);

    fs::path rel(std::u8string(rest.begin(), rest.end()));  // game strings are UTF-8
    if (rel.is_absolute()) return rel;
#ifdef _WIN32
    return g_data_dir / rel;
#else
    // The games were written for Windows, whose file names ignore case
    // ("cosas/music5.iT"): each part that is not there as written is looked
    // for in its folder whatever its case. What is not found stays as written
    // (a file about to be created).
    std::error_code ec;
    fs::path out = g_data_dir;
    if (fs::exists(out / rel, ec)) return out / rel;
    for (const fs::path& part : rel) {
        fs::path next = out / part;
        if (!fs::exists(next, ec) && fs::is_directory(out, ec)) {
            const auto part8 = part.u8string();
            const std::string want = lower(std::string(part8.begin(), part8.end()));
            for (const auto& e : fs::directory_iterator(out, ec)) {
                const auto name = e.path().filename().u8string();
                if (lower(std::string(name.begin(), name.end())) == want) {
                    next = e.path();
                    break;
                }
            }
        }
        out = std::move(next);
    }
    return out;
#endif
}

bool file_exists(std::string_view fenix_path) {
    const fs::path path = resolve(fenix_path);
    if (std::string key; from_saved_data(path, key)) return g_saved.files.contains(key);
    std::error_code ec;
    return fs::is_regular_file(path, ec);
}

std::optional<std::vector<uint8_t>> read_file(const fs::path& path) {
    if (std::string key; from_saved_data(path, key)) {
        const auto it = g_saved.files.find(key);
        if (it == g_saved.files.end()) return std::nullopt;
        return it->second;
    }
    return read_disk_file(path);
}

std::optional<std::vector<uint8_t>> read_disk_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    in.seekg(0, std::ios::end);
    const auto size = static_cast<size_t>(in.tellg());
    in.seekg(0);
    std::vector<uint8_t> data(size);
    if (size && !in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(size)))
        return std::nullopt;
    return data;
}

bool write_file(const fs::path& path, const void* data, size_t size) {
    if (std::string key; from_saved_data(path, key)) {
        const auto* p = static_cast<const uint8_t*>(data);
        g_saved.files[key].assign(p, p + size);
        if (!g_saved.write_through) return true;
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    return static_cast<bool>(out);
}

std::optional<std::vector<uint8_t>> read_maybe_gzip(const fs::path& path) {
    auto raw = read_file(path);
    if (!raw || raw->size() < 18 || (*raw)[0] != 0x1f || (*raw)[1] != 0x8b) return raw;

    const auto& b = *raw;
    const uint8_t flags = b[3];
    size_t off = 10;
    if (flags & 0x04) off += 2 + (b[off] | (b[off + 1] << 8));                 // FEXTRA
    if (flags & 0x08) while (off < b.size() && b[off++]) {}                    // FNAME
    if (flags & 0x10) while (off < b.size() && b[off++]) {}                    // FCOMMENT
    if (flags & 0x02) off += 2;                                                // FHCRC
    if (off >= b.size() - 8) return std::nullopt;

    // Raw deflate, trailer (CRC32 + ISIZE) ignored on purpose.
    int out_len = 0;
    char* out = stbi_zlib_decode_noheader_malloc(reinterpret_cast<const char*>(b.data() + off),
                                                 static_cast<int>(b.size() - 8 - off), &out_len);
    if (!out) return std::nullopt;
    std::vector<uint8_t> data(reinterpret_cast<uint8_t*>(out), reinterpret_cast<uint8_t*>(out) + out_len);
    std::free(out);
    return data;
}

// --- Online play -------------------------------------------------------------------------

std::vector<SavedFile> collect_saved_data() {
    // From disk even while another run's saved data is in use: after watching
    // a replay, this machine's own run must not start with the replay's saves
    // (and then write them over its own).
    std::vector<SavedFile> out;
    std::error_code ec;
    for (std::string_view name : kSavedFiles)
        if (auto data = read_disk_file(g_data_dir / name)) out.push_back({std::string(name), std::move(*data)});
    for (std::string_view dir : kSavedDirs) {
        const fs::path root = g_data_dir / dir;
        if (!fs::is_directory(root, ec)) continue;
        for (const auto& e : fs::recursive_directory_iterator(root, ec)) {
            if (!e.is_regular_file(ec)) continue;
            if (auto data = read_disk_file(e.path())) out.push_back({relative_key(e.path()), std::move(*data)});
        }
    }
    std::sort(out.begin(), out.end(), [](const SavedFile& a, const SavedFile& b) { return a.path < b.path; });
    return out;
}

void use_saved_data(std::vector<SavedFile> files, bool write_through) {
    g_saved = SavedData{};
    g_saved.active = true;
    g_saved.write_through = write_through;
    for (SavedFile& f : files) g_saved.files[lower(f.path)] = std::move(f.data);
}

uint64_t hash_game_data() {
    std::vector<std::pair<std::string, fs::path>> files;
    std::error_code ec;
    for (std::string_view dir : kGameDirs) {
        const fs::path root = g_data_dir / dir;
        if (!fs::is_directory(root, ec)) continue;
        for (const auto& e : fs::recursive_directory_iterator(root, ec))
            if (e.is_regular_file(ec)) files.emplace_back(relative_key(e.path()), e.path());
    }
    std::sort(files.begin(), files.end());
    uint64_t h = 0xcbf29ce484222325ull;
    for (const auto& [key, path] : files) {
        hash_bytes(h, key.data(), key.size());
        if (auto data = read_file(path)) {
            const uint64_t size = data->size();
            hash_bytes(h, &size, sizeof size);
            hash_bytes(h, data->data(), data->size());
        }
    }
    return h;
}

}  // namespace fx
