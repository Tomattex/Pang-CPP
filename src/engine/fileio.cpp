#include "engine/fileio.hpp"

#include <algorithm>
#include <cctype>
#include <map>

#include "engine/font.hpp"

namespace fx {

namespace {

struct OpenFile {
    fs::path path;
    std::vector<uint8_t> data;
    size_t pos = 0;
    bool writing = false;
};

std::map<int, OpenFile> g_files;
int g_next_handle = 1;

std::string lower(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return out;
}

bool is_utf8(std::string_view s) {
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const int extra = c < 0x80 ? 0 : (c & 0xe0) == 0xc0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : (c & 0xf8) == 0xf0 ? 3 : -1;
        if (extra < 0 || i + extra >= s.size()) return false;
        for (int k = 1; k <= extra; ++k)
            if ((static_cast<unsigned char>(s[i + k]) & 0xc0) != 0x80) return false;
        i += extra + 1;
    }
    return true;
}

// The game's text files are Latin-1, except france.lng and portuguese.lng,
// which were saved as UTF-8 at some point (Fénix showed those accents as two
// garbage characters). Lines that are valid UTF-8 are kept as they are.
std::string latin1_to_utf8(std::string_view s) {
    if (is_utf8(s)) return std::string(s);
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (c < 0x80) {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back(static_cast<char>(0xc0 | (c >> 6)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
        }
    }
    return out;
}

std::string path_string(const fs::path& p) {
    const auto u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
}

// Case-insensitive match of `name` against a pattern with * and ?.
bool wildcard_match(std::string_view pat, std::string_view name) {
    size_t p = 0, n = 0, star = std::string_view::npos, mark = 0;
    while (n < name.size()) {
        if (p < pat.size() && (pat[p] == '?' || std::tolower((unsigned char)pat[p]) == std::tolower((unsigned char)name[n]))) {
            ++p, ++n;
        } else if (p < pat.size() && pat[p] == '*') {
            star = p++, mark = n;
        } else if (star != std::string_view::npos) {
            p = star + 1, n = ++mark;
        } else {
            return false;
        }
    }
    while (p < pat.size() && pat[p] == '*') ++p;
    return p == pat.size();
}

struct GlobState {
    std::string pattern;
    std::vector<fs::directory_entry> matches;
    size_t next = 0;
    bool active = false;
};
GlobState g_glob;

}  // namespace

// --- Text files ----------------------------------------------------------------------

int fopen(std::string_view path, int mode) {
    OpenFile f;
    f.path = resolve(path);
    f.writing = mode == O_WRITE || mode == O_ZWRITE;
    if (mode == O_READ || mode == O_ZREAD || mode == O_READWRITE) {
        auto data = mode == O_ZREAD ? read_maybe_gzip(f.path) : read_file(f.path);
        if (!data) return 0;
        f.data = std::move(*data);
    }
    const int h = g_next_handle++;
    g_files.emplace(h, std::move(f));
    return h;
}

void fclose(int handle) {
    auto it = g_files.find(handle);
    if (it == g_files.end()) return;
    if (it->second.writing) write_file(it->second.path, it->second.data.data(), it->second.data.size());
    g_files.erase(it);
}

std::string fgets(int handle) {
    auto it = g_files.find(handle);
    if (it == g_files.end()) return {};
    OpenFile& f = it->second;
    std::string out;
    for (;;) {
        std::string line;
        while (f.pos < f.data.size()) {
            const char c = static_cast<char>(f.data[f.pos++]);
            if (c == '\n') {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                line.push_back('\n');
                break;
            }
            line.push_back(c);
        }
        // A backslash right before the newline joins the next line (Fénix).
        const bool joins = line.size() > 1 && line.back() == '\n' && line[line.size() - 2] == '\\';
        if (joins) line.resize(line.size() - 2);
        out += line;
        if (!joins) break;
    }
    return latin1_to_utf8(out);
}

std::string read_line(int handle) {
    auto it = g_files.find(handle);
    if (it == g_files.end()) return {};
    OpenFile& f = it->second;
    std::string line;
    while (f.pos < f.data.size()) {
        line.push_back(static_cast<char>(f.data[f.pos++]));
        if (line.back() == '\n') break;
    }
    return line;
}

size_t fwrite(int handle, const void* data, size_t size) {
    auto it = g_files.find(handle);
    if (it == g_files.end() || !it->second.writing) return 0;
    const auto* bytes = static_cast<const uint8_t*>(data);
    it->second.data.insert(it->second.data.end(), bytes, bytes + size);
    return size;
}

bool feof(int handle) {
    auto it = g_files.find(handle);
    return it == g_files.end() || it->second.pos >= it->second.data.size();
}

// --- Directories -----------------------------------------------------------------------

std::string glob(std::string_view pattern) {
    if (!g_glob.active || g_glob.pattern != pattern) {
        g_glob = {};
        g_glob.pattern = std::string(pattern);
        g_glob.active = true;
        std::string p(pattern);
        std::replace(p.begin(), p.end(), '\\', '/');
        const size_t slash = p.find_last_of('/');
        const std::string dir = slash == std::string::npos ? "." : p.substr(0, slash);
        const std::string mask = slash == std::string::npos ? p : p.substr(slash + 1);
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(resolve(dir), ec)) {
            const auto u8 = e.path().filename().u8string();
            if (wildcard_match(mask, std::string_view(reinterpret_cast<const char*>(u8.data()), u8.size())))
                g_glob.matches.push_back(e);
        }
        std::sort(g_glob.matches.begin(), g_glob.matches.end(), [](const auto& a, const auto& b) {
            return lower(path_string(a.path().filename())) < lower(path_string(b.path().filename()));
        });
    }
    if (g_glob.next >= g_glob.matches.size()) {
        g_glob.active = false;
        return {};
    }
    const fs::directory_entry& e = g_glob.matches[g_glob.next++];
    std::error_code ec;
    fileinfo = {};
    fileinfo.name = path_string(e.path().filename());
    fileinfo.path = path_string(e.path().parent_path()) + "/";
    fileinfo.directory = e.is_directory(ec);
    fileinfo.size = fileinfo.directory ? 0 : static_cast<int>(e.file_size(ec));
    return fileinfo.name;
}

bool mkdir(std::string_view path) {
    std::error_code ec;
    return fs::create_directories(resolve(path), ec);
}

int len(std::string_view utf8) {
    int n = 0;
    for (size_t i = 0; i < utf8.size(); ++n) next_code_point(utf8, i);
    return n;
}

// --- save() / load() -------------------------------------------------------------------

void SaveWriter::operator()(const std::string& s) {
    (*this)(static_cast<int32_t>(s.size()));
    data.insert(data.end(), s.begin(), s.end());
}

void SaveReader::operator()(std::string& s) {
    int32_t n = 0;
    (*this)(n);
    if (n < 0 || pos_ + static_cast<size_t>(n) > data_.size()) {
        pos_ = data_.size();
        return;
    }
    s.assign(reinterpret_cast<const char*>(data_.data() + pos_), static_cast<size_t>(n));
    pos_ += static_cast<size_t>(n);
}

void reset_files() {
    g_files.clear();
    g_next_handle = 1;
    g_glob = GlobState{};
    fileinfo = FileInfo{};
}

}  // namespace fx
