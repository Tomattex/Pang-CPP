#pragma once
// The port's own display settings, an addition of the port: video.cfg next to
// opciones.dat (which keeps the original's format).
//   colores16=1   draw in 16 bits like the original (fx::set_colors16())
// They only change how this machine draws, never the game: while replaying
// someone's journal, or as the guest of a session, they are not touched.
#include <string>

void load_video_settings();
// The options screen's row for it: its name in the game's language, and
// switching it (this machine only; saved at once).
std::string colors16_label();
void toggle_colors16();
