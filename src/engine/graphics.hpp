#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct SDL_Texture;
struct SDL_Renderer;

namespace fx {

// --- Colours -----------------------------------------------------------------
// PiX Pang ran in 16-bit mode, so every colour the game handles (rgb(),
// map_get_pixel(), set_text_color()...) is an RGB565 integer where 0 means
// "transparent". Internally bitmaps are stored as 0xAARRGGBB.

constexpr uint32_t kTransparent = 0;

constexpr int argb_to_565(uint32_t argb) {
    if ((argb >> 24) == 0) return 0;
    const uint32_t r = (argb >> 16) & 0xff, g = (argb >> 8) & 0xff, b = argb & 0xff;
    return static_cast<int>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

constexpr uint32_t rgb565_to_argb(int c) {
    if ((c & 0xffff) == 0) return kTransparent;
    const uint32_t r5 = (c >> 11) & 31, g6 = (c >> 5) & 63, b5 = c & 31;
    const uint32_t r = (r5 << 3) | (r5 >> 2), g = (g6 << 2) | (g6 >> 4), b = (b5 << 3) | (b5 >> 2);
    return 0xff000000u | (r << 16) | (g << 8) | b;
}

// Converts a true-colour pixel the way Fénix's 16-bit mode would see it:
// anything that quantises to RGB565 value 0 (or is mostly transparent) becomes
// the colour key. Visible pixels keep their full 8-bit precision.
constexpr uint32_t to_fenix_pixel(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (a < 128 || ((r >> 3) == 0 && (g >> 2) == 0 && (b >> 3) == 0)) return kTransparent;
    return 0xff000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | b;
}

// Image files (load_png, and load_image from Image.dll) are different: only
// the alpha channel decides transparency, and an opaque pixel that would
// become colour 0 is bumped to colour 1 (the darkest blue) so black stays
// visible. The original shows JPG backgrounds' black as RGB (0,0,8).
constexpr uint32_t image_to_fenix_pixel(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (a < 128) return kTransparent;
    if ((r >> 3) == 0 && (g >> 2) == 0 && (b >> 3) == 0) return rgb565_to_argb(1);
    return 0xff000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | b;
}

int rgb(int r, int g, int b);

// --- Maps ----------------------------------------------------------------------

struct Point {
    int x = 0, y = 0;
};

// A Fénix "map": a bitmap plus control points (point 0 is the drawing centre).
class Map {
public:
    Map(int width, int height);
    ~Map();
    Map(const Map&) = delete;
    Map& operator=(const Map&) = delete;

    int width() const { return w_; }
    int height() const { return h_; }

    uint32_t* pixels() { return px_.data(); }
    const uint32_t* pixels() const { return px_.data(); }
    uint32_t pixel(int x, int y) const;
    void set_pixel(int x, int y, uint32_t argb);
    bool opaque(int x, int y) const { return (px_[static_cast<size_t>(y) * w_ + x] >> 24) != 0; }
    void clear(uint32_t argb = kTransparent);

    // Copies `src` onto this map with its centre at (x, y); transparent pixels skipped.
    void blit(const Map& src, int x, int y);

    // Call after writing through pixels() so the GPU copy is refreshed (and
    // the map counts as modified).
    void mark_dirty() { dirty_ = modified_ = true; }

    // Fénix's GRAPH->modified: the pixels changed since the map was last drawn
    // somewhere (drawing it "analyses" it, which clears this). The screen's
    // dirty zones draw a process again when its graphic changed, and the whole
    // screen when the background did.
    bool modified() const { return modified_; }
    void analyzed() const { modified_ = false; }

    Point control_point(int n) const;
    bool has_control_point(int n) const;
    void set_control_point(int n, Point p);
    int control_point_count() const { return static_cast<int>(cpoints_.size()); }
    Point center() const { return control_point(0); }

    SDL_Texture* texture(SDL_Renderer* renderer);

    // Bits per pixel the game gave it (BennuGD's new_map(), its f32 FPGs and
    // images). Only the 32-bit graphics mode looks at it.
    int depth() const { return depth_; }
    void set_depth(int depth) { depth_ = depth; }

private:
    int w_, h_;
    std::vector<uint32_t> px_;
    std::vector<Point> cpoints_;  // {-1,-1} = undefined
    SDL_Texture* tex_ = nullptr;
    bool dirty_ = true;
    mutable bool modified_ = true;
    uint32_t look_ = 0;  // colors16_generation() of the GPU copy
    int depth_ = 16;
};

// --- The 16-bit look (port option) ---------------------------------------------
// The original drew everything on a 16-bit screen. With this on, the game's
// screen is worked out in RGB565 like that one (render.cpp), and what the engine
// draws over it goes through RGB565 on its way to the GPU (expanded back the way
// the original's screen showed it: argb_to_565() / rgb565_to_argb()), so
// gradients show the same bands. Only how this machine draws: no game state changes.
void set_colors16(bool on);
bool colors16();
uint32_t colors16_generation();  // changes with the setting: textures upload again
// SDL_UpdateTexture() for a whole texture of `w` x `h` ARGB pixels, honouring it.
void upload_pixels(SDL_Texture* tex, const uint32_t* px, int w, int h);

// --- BennuGD's 32-bit graphics --------------------------------------------------
// What PiX Pang 2.1 (BennuGD) draws with: maps keep their alpha channel, only
// a pixel that is 0 is transparent, and the rest are mixed with what is below
// by their alpha, as libblit's 32-bit spans do (render.cpp). Colours the game
// handles are 0xAARRGGBB. Off for the Fénix programs.
void set_true_color(bool on);
bool true_color();

// PNG/JPG bytes as a map, pixels as load_image() makes them; null if unreadable.
std::unique_ptr<Map> image_from_memory(const uint8_t* data, size_t size);

// --- Libraries (FPG files) -----------------------------------------------------

class Library {
public:
    Map* get(int code) const;
    void put(int code, std::unique_ptr<Map> map);
    void remove(int code);
    std::vector<int> codes() const;

private:
    std::map<int, std::unique_ptr<Map>> maps_;
};

// Graphic resources registry. Mirrors Fénix's model: FPGs occupy file slots
// 0, 1, 2... in load order, while loose images and new_map() go to the system
// library, which is reached as file 0 with codes >= 1000.
//
// Loading a file that is already loaded gives back the same FPG slot or image
// code instead of a second copy. PiX Pang loads a background for every level
// and the characters for every demo without ever freeing them, which the
// original survived but which would keep eating memory here. The game never
// draws into those graphics, so sharing them is invisible. FPGs are reference
// counted because the game does unload some of them.
class Graphics {
public:
    Map* get(int file, int graph) const;
    Library* library(int file) const;

    int load_fpg(std::string_view fenix_path);  // -1 on error
    void unload_fpg(int file);
    // A loose PNG/JPG as a Fénix map (see image_to_fenix_pixel()).
    int load_image(std::string_view fenix_path);  // graph code, 0 on error
    int load_map(std::string_view fenix_path);    // a .map/.m16 file; graph code, 0 on error
    int new_map(int width, int height);
    int add_map(std::unique_ptr<Map> map);  // into the system library
    void unload_map(int file, int graph);

    void release_textures();
    void reset();  // nothing loaded, codes start over

private:
    struct FpgSlot {
        std::unique_ptr<Library> lib;
        std::string path;  // resolved file, for sharing repeated loads
        int refs = 0;
    };
    std::vector<FpgSlot> libs_;
    Library system_;
    int next_code_ = 1000;
    std::map<std::string, int> image_codes_;  // resolved file -> system code
};

Graphics& graphics();

// --- Fénix API -----------------------------------------------------------------

enum GraphicInfo { G_WIDE = 0, G_HEIGHT = 1, G_X_CENTER = 2, G_Y_CENTER = 3 };
// Fénix is case-insensitive; the game writes them in lowercase.
inline constexpr int g_wide = G_WIDE, g_width = G_WIDE, g_height = G_HEIGHT, g_x_center = G_X_CENTER,
                     g_y_center = G_Y_CENTER;

Map* map(int file, int graph);
int load_fpg(std::string_view path);
void unload_fpg(int file);
int load_png(std::string_view path);
int load_image(std::string_view path);
int load_map(std::string_view path);
int new_map(int width, int height, int depth = 16);
void unload_map(int file, int graph);
int graphic_info(int file, int graph, int info);
int map_get_pixel(int file, int graph, int x, int y);
void map_put_pixel(int file, int graph, int x, int y, int color);
void map_put(int file, int dest_graph, int src_graph, int x, int y);

}  // namespace fx
