#include "engine/files.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>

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
    return g_data_dir / rel;
}

bool file_exists(std::string_view fenix_path) {
    std::error_code ec;
    return fs::is_regular_file(resolve(fenix_path), ec);
}

std::optional<std::vector<uint8_t>> read_file(const fs::path& path) {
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

}  // namespace fx
