// The port's display settings (see video.hpp).
#include "game/video.hpp"

#include "engine/net.hpp"
#include "game/game.hpp"

namespace {

constexpr const char* kFile = "./video.cfg";

void save() {
    const std::string text = std::string("colores16=") + (fx::colors16() ? "1" : "0") + "\n";
    fx::write_file(fx::resolve(kFile), text.data(), text.size());
}

}  // namespace

void load_video_settings() {
    const auto data = fx::read_file(fx::resolve(kFile));
    if (!data) return;
    const std::string text(data->begin(), data->end());
    if (text.find("colores16=1") != std::string::npos) fx::set_colors16(true);
}

std::string colors16_label() {
    const std::string lang = shown_language();
    if (lang == "espanol") return "Colores de 16 bits";
    if (lang == "catala") return "Colors de 16 bits";
    if (lang == "galego") return "Cores de 16 bits";
    if (lang == "portuguese") return "Cores de 16 bits";
    if (lang == "italiano") return "Colori a 16 bit";
    if (lang == "france") return "Couleurs 16 bits";
    return "16-bit colours";
}

void toggle_colors16() {
    // The menus run on both machines during a session: only the host's own
    // choice counts, and a replay of someone else's past never does.
    if (fx::net::replaying() || (fx::net::active() && !fx::net::is_host())) return;
    fx::set_colors16(!fx::colors16());
    save();
}
