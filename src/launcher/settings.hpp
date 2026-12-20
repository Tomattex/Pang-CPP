#pragma once
// The few settings the launcher changes, kept where the game itself keeps them
// (all under the data directory, see engine/files.hpp):
//   opciones.dat  the original's options: its "ventana" byte (full screen) and
//                 op_lang, the language the game was set to
//   video.cfg     the port's display settings: colores16=
//   online.cfg    the port's online settings: apodo= (ip= and servidor= kept)
//   launcher.cfg  the launcher's own: version= (the one chosen last) and
//                 musica= (0: no menu music in the launcher)
// opciones.dat is only edited, never created: without it the game starts with
// its first-time tutorial, and the launcher must not skip that.
#include <string>

namespace launcher {

struct Settings {
    bool full_screen = true;  // ventana == 0, the original's default
    bool colors16 = false;
    std::string nick;
    std::string server;  // online.cfg's servidor=, or the one the game was built with
    std::string language;  // lng file name ("espanol"), "" when the game never chose one
    bool has_options = false;  // opciones.dat exists
    std::string version;  // the folder name in versiones/, "" for the port's 2.0
    bool music = true;    // the chosen version's menu music plays in the launcher
};

Settings load_settings();

// Each saves one setting at once. Full screen without opciones.dat is not
// saved: the launcher passes --window instead (see Settings).
void save_full_screen(bool on);
void save_colors16(bool on);
void save_nick(const std::string& nick);
void save_launcher(const std::string& version, bool music);  // launcher.cfg

// The game's own words for its options screen, from the language's lng file:
// "Pantalla completa", "Música", "Sí", "No" (lines 63, 30, 34 and 35, as
// Lee_cadenas reads them).
struct GameWords {
    std::string full_screen = "Full screen", music = "Music", yes = "Yes", no = "No";
    // The ranked modes, as the game names them (lines 8, 9 and 11): locura, aventura, safari.
    std::string modes[3] = {"Panic mode", "Tour mode", "Safari mode"};
};
GameWords game_words(const std::string& language);

}  // namespace launcher
