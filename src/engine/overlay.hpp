#pragma once
// What the engine draws over the game, outside the game's own state: the
// online status lines, the ping, notices, the replay prompt and pages of its
// own while the game is not drawn (catching up, loading a replay). Screenshots
// show it; get_screen() does not.
#include <cstdint>
#include <string>
#include <vector>

namespace fx {
class Map;
}

namespace fx::overlay {

// The game's look: its font (and the font whose palette that one uses) and a
// picture for whole pages. Fénix paths.
struct Look {
    std::string font, palette_font, background;
};
void set_look(Look look);

// Something that draws over every frame shown. Layers draw in the order added.
void add_layer(void (*draw)());

// --- For the layers' draw functions --------------------------------------------------

// Centred lines from `y` down, in the game's font.
void lines(const std::vector<std::string>& text, int y);
// Lines like lines(), over a dark band across the frame so they read on anything.
void panel(const std::vector<std::string>& text, int y);
// A band across the top of the frame with `text` in it.
void band(const std::string& text, float opacity = 1.0f);
// Small text in the top right corner (0xAARRGGBB), in the system font.
void corner(const std::string& text, uint32_t color);
// Small text in the top left corner.
void corner_left(const std::string& text, uint32_t color);
// `map` with its top left corner at (x, y), `scale` times its size (nearest
// pixel), in the game's coordinates.
void image(Map& map, int x, int y, int scale = 1);

// A whole page of its own, shown at once (the game is not drawn meanwhile).
void page(const std::vector<std::string>& text);

// A notice in the band at the top for a few seconds (drawn by this module).
void notice(const std::string& text);

}  // namespace fx::overlay
