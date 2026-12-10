#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace fx {

// Decodes the next UTF-8 code point of `s` starting at `i` (advances `i`).
// Invalid sequences yield U+FFFD.
char32_t next_code_point(std::string_view s, size_t& i);

struct Glyph {
    int width = 0, height = 0;
    int xoffset = 0;   // from the pen to the glyph's left edge (FNX fonts)
    int yoffset = 0;   // distance from the text's top line to the glyph's top
    int xadvance = 0;  // horizontal pen advance
    int atlas_x = 0, atlas_y = 0;
    bool present() const { return width > 0 && height > 0; }
};

enum class Charset { Iso8859_1, Cp850, DosToWin };

// A bitmap font. Font 0 is Fénix's own 8x8 system font (tinted with the text
// colour); the rest are DIV .FNT files.
class Font {
public:
    static constexpr int kSystemCharSize = 8;

    static std::unique_ptr<Font> system();
    // `palette` (256 ARGB colours) replaces the file's own one when given:
    // Fénix only honours the first palette it loads.
    static std::unique_ptr<Font> load_fnt(const std::vector<uint8_t>& data, const uint32_t* palette = nullptr);
    // Reads the palette of an FNT file; false if it is not one.
    static bool read_palette(const std::vector<uint8_t>& data, uint32_t out[256]);
    ~Font();

    bool is_system() const { return system_; }
    // Painted in the text colour (set_text_color()): the system font and 1-bit FNX fonts.
    bool tinted() const { return tinted_; }
    Charset charset() const { return charset_; }
    void set_charset(Charset c) { charset_ = c; }

    // Glyph index used to draw Unicode code point `cp`, or -1 if unavailable.
    int glyph_index(char32_t cp) const;
    const Glyph& glyph(int index) const { return glyphs_[index]; }

    int text_width(std::string_view utf8) const;
    int text_height(std::string_view utf8) const;
    // Lowest glyph bottom (yoffset + height) in the whole font: what Fénix uses
    // to align texts vertically.
    int max_height() const;

    // Draws `utf8` with its top-left corner at (x, y). `color` (0xAARRGGBB) only
    // tints the system font, like Fénix's set_text_color().
    void draw(SDL_Renderer* renderer, std::string_view utf8, float x, float y, uint32_t color);

    // Renders into a CPU bitmap (used by write_in_map()).
    void draw_to(uint32_t* pixels, int pitch_px, int width, int height, std::string_view utf8, int x, int y,
                 uint32_t color) const;

private:
    Font() = default;
    static std::unique_ptr<Font> load_fnx(const std::vector<uint8_t>& data, const uint32_t* palette);
    SDL_Texture* atlas(SDL_Renderer* renderer);

    bool system_ = false;
    bool tinted_ = false;
    Charset charset_ = Charset::Iso8859_1;
    std::array<Glyph, 256> glyphs_{};
    std::vector<uint32_t> atlas_px_;
    int atlas_w_ = 0, atlas_h_ = 0;
    SDL_Texture* atlas_tex_ = nullptr;
    uint32_t atlas_look_ = 0;  // colors16_generation() of atlas_tex_
};

class Fonts {
public:
    Fonts();
    Font* get(int id) const;
    int load(std::string_view fenix_path);  // returns font id, -1 on error
    void unload(int id);
    void release_textures();
    void reset();  // only the system font, and no palette chosen yet
    // Fénix 0.93 (PiX Pang 2.1) colours each 8-bit font with its own palette.
    void set_own_palettes(bool on) { own_palettes_ = on; }

private:
    std::vector<std::unique_ptr<Font>> fonts_;
    uint32_t palette_[256] = {};
    bool has_palette_ = false;
    bool own_palettes_ = false;
};

Fonts& fonts();

// --- Fénix API ---
int load_fnt(std::string_view path);
void unload_fnt(int id);

}  // namespace fx
