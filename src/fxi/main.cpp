// pixpang-fxi: runs a compiled Fénix 0.83/0.84 program (.dcb) on the port's
// runtime, for the versions of PiX Pang that are not translated (vm.hpp).
//
//   pixpang-fxi <game.dcb> [arguments for the game...]
//
// Like Fénix's fxi it works in the DCB's folder: the game finds its fpg/,
// wav/... next to it. The runtime's own options (--window, --shot...) work too,
// --colores16 draws in 16 bits like the original (the port's option) and
// --window keeps the game in a window, whatever its own options say.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "engine/fenix.hpp"
#include "fxi/dcb.hpp"
#include "fxi/sysprocs.hpp"
#include "fxi/vm.hpp"

namespace {

namespace fs = std::filesystem;

std::string g_dcb;  // as given on the command line

fs::path utf8_path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

bool is_dcb(const std::string& arg) {
    std::string lower = arg;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower.size() > 4 && lower.ends_with(".dcb");
}

void boot() {
    const fs::path path = utf8_path(g_dcb);
    const auto data = fx::read_file(path);
    if (!data) throw std::runtime_error("No se pudo abrir " + g_dcb);
    std::string error;
    auto dcb = fxi::load_dcb(*data, error);
    if (!dcb) throw std::runtime_error(g_dcb + ": " + error);
    fxi::set_vm(std::make_unique<fxi::Vm>(std::move(*dcb)));
    fxi::setup_sysprocs(fxi::vm());

    // ARGV: the interpreter, then what follows the DCB (fxi's main()), but not
    // the port's own options: 2.1 takes any argument for a LAN game to join.
    static const std::vector<std::string> kWithValue = {"--shot", "--frames", "--keys", "--mouse", "--seed", "--winpos"};
    static const std::vector<std::string> kAlone = {"--fast", "--paced", "--window", "--colores16"};
    const auto has = [](const std::vector<std::string>& v, const std::string& a) {
        return std::find(v.begin(), v.end(), a) != v.end();
    };
    std::vector<std::string> args;
    for (size_t i = 0; i < fx::argv.size(); ++i) {
        const std::string& a = fx::argv[i];
        if (has(kWithValue, a)) ++i;
        else if (a != g_dcb && !has(kAlone, a)) args.push_back(fxi::to_latin1(a));
    }
    fxi::vm().start(args);
}

}  // namespace

int main(int argc, char** args) {
    for (int i = 1; i < argc; ++i) {
        if (is_dcb(args[i]) && g_dcb.empty()) g_dcb = args[i];
        // The port's 16-bit colours (the launcher passes the game's setting).
        if (std::string(args[i]) == "--colores16") fx::set_colors16(true);
        if (std::string(args[i]) == "--window") fxi::force_window(true);
    }
    if (g_dcb.empty()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PiX Pang", "Uso: pixpang-fxi <juego.dcb>", nullptr);
        return 1;
    }
    // --scan: what the program does that the interpreter treats specially, and nothing else.
    for (int i = 1; i < argc; ++i)
        if (std::string(args[i]) == "--scan") {
            const auto data = fx::read_file(utf8_path(g_dcb));
            std::string error;
            auto dcb = data ? fxi::load_dcb(*data, error) : std::nullopt;
            if (!dcb) return std::fprintf(stderr, "%s: %s\n", g_dcb.c_str(), error.c_str()), 1;
            std::printf("%s", fxi::Vm(std::move(*dcb)).scan().c_str());
            return 0;
        }
    // The game's folder is where it runs, as when fxi was started there: its
    // relative paths and Fénix 0.92's cd() start from it.
    fx::set_data_dir(fs::absolute(utf8_path(g_dcb)).parent_path());
    std::error_code ec;
    fs::current_path(fx::data_dir(), ec);
    fx::RunOptions options;
    options.title = "Fenix";
    return fx::run(argc, args, options, boot);
}
