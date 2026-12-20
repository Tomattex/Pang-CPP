// The settings the launcher changes (see settings.hpp).
#include "launcher/settings.hpp"

#include <vector>

#include "engine/fileio.hpp"

#ifndef PIXPANG_DEFAULT_SERVER
#define PIXPANG_DEFAULT_SERVER ""
#endif

namespace launcher {
namespace {

constexpr const char* kOptions = "./opciones.dat";
constexpr const char* kVideo = "./video.cfg";
constexpr const char* kOnline = "./online.cfg";
constexpr const char* kLauncher = "./launcher.cfg";
// Byte offsets in opciones.dat (Ops in game/globals.hpp, saved packed).
constexpr size_t kLangOffset = 0, kWindowOffset = 11, kOptionsSize = 31;

std::string read_text(const char* path) {
    const auto data = fx::read_file(fx::resolve(path));
    return data ? std::string(data->begin(), data->end()) : std::string();
}

void write_text(const char* path, const std::string& text) {
    fx::write_file(fx::resolve(path), text.data(), text.size());
}

// The value of `key=` in a config file of the port ("" when missing).
std::string value_of(const std::string& text, const std::string& key) {
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.starts_with(key + "=")) return line.substr(key.size() + 1);
        pos = end + 1;
    }
    return {};
}

// lng/*.lng in the order the game lists them (op_lang indexes this).
std::vector<std::string> languages() {
    std::vector<std::string> names;
    // glob() returns "" at the end, which also starts the next search over.
    for (std::string name = fx::glob("lng/*.lng"); !name.empty(); name = fx::glob("lng/*.lng"))
        if (names.size() < 30) names.push_back(fx::fileinfo.name.substr(0, fx::fileinfo.name.size() - 4));
    return names;
}

}  // namespace

Settings load_settings() {
    Settings s;
    if (const auto ops = fx::read_file(fx::resolve(kOptions)); ops && ops->size() >= kOptionsSize) {
        s.has_options = true;
        s.full_screen = (*ops)[kWindowOffset] == 0;
        const int lang = static_cast<int>((*ops)[kLangOffset] | ((*ops)[kLangOffset + 1] << 8) |
                                          ((*ops)[kLangOffset + 2] << 16) | ((*ops)[kLangOffset + 3] << 24));
        const auto names = languages();
        if (lang >= 0 && lang < static_cast<int>(names.size())) s.language = names[lang];
    }
    s.colors16 = read_text(kVideo).find("colores16=1") != std::string::npos;
    s.nick = value_of(read_text(kOnline), "apodo");
    s.server = value_of(read_text(kOnline), "servidor");
    if (s.server.find_first_not_of(" \t") == std::string::npos) s.server = PIXPANG_DEFAULT_SERVER;
    s.version = value_of(read_text(kLauncher), "version");
    s.music = value_of(read_text(kLauncher), "musica") != "0";
    return s;
}

void save_full_screen(bool on) {
    auto ops = fx::read_file(fx::resolve(kOptions));
    if (!ops || ops->size() < kOptionsSize) return;
    (*ops)[kWindowOffset] = on ? 0 : 1;
    fx::write_file(fx::resolve(kOptions), ops->data(), ops->size());
}

void save_colors16(bool on) { write_text(kVideo, std::string("colores16=") + (on ? "1" : "0") + "\n"); }

void save_nick(const std::string& nick) {
    // The same layout the game writes (game/online.cpp write_config()).
    const std::string old = read_text(kOnline);
    write_text(kOnline, "apodo=" + nick + "\nip=" + value_of(old, "ip") + "\nservidor=" + value_of(old, "servidor") +
                            "\nclave=" + value_of(old, "clave") + "\npais=" + value_of(old, "pais") + "\n");
}

void save_launcher(const std::string& version, bool music) {
    write_text(kLauncher, "version=" + version + "\nmusica=" + (music ? "1" : "0") + "\n");
}

GameWords game_words(const std::string& language) {
    GameWords w;
    if (language.empty()) return w;
    const int fp = fx::fopen("lng/" + language + ".lng", fx::O_READ);
    if (!fp) return w;
    std::vector<std::string> lines;
    while (!fx::feof(fp) && lines.size() < 70) {
        std::string line = fx::fgets(fp);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        lines.push_back(line);
    }
    fx::fclose(fp);
    if (lines.size() >= 63) {
        w.yes = lines[33];
        w.no = lines[34];
        w.full_screen = lines[62];
        w.music = lines[29];
        w.modes[0] = lines[7], w.modes[1] = lines[8], w.modes[2] = lines[10];
    }
    return w;
}

}  // namespace launcher
