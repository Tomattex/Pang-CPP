#pragma once
#include <cstdint>
#include <string>
#include <string_view>

struct SDL_Renderer;
struct SDL_Window;

namespace fx {

class Map;
class Process;

// Fénix drawing flags (the `flags` local).
enum DrawFlags {
    B_HMIRROR = 1,
    B_VMIRROR = 2,
    B_TRANSLUCENT = 4,  // 50% see-through
    B_ALPHA = 8,        // alpha in bits 8-15 (set from the alpha local too)
};

// Values of the `ctype` local.
inline constexpr int c_screen = 0, c_scroll = 1;

// --- Fénix API ---
void define_region(int n, int x, int y, int width, int height);
void put_screen(int file, int graph);  // draws a map centred on the background
void clear_screen();
void xput(int file, int graph, int x, int y, int angle, int size, int flags, int region);

// Copy of the screen as last drawn, as a new system map; returns its code.
int get_screen();
bool save_png(int file, int graph, std::string_view path);

// Primitives drawn into a map (drawing_map) with the drawing_color().
void drawing_map(int file, int graph);
void drawing_color(int color565);
void draw_fcircle(int x, int y, int radius);

// Copies a w x h block at (x, y) of map `src_graph` (0 = background) into
// `dst_graph` at (dst_x, dst_y). flags: 1/2 mirror, 128 = also copy colour 0.
void map_block_copy(int file, int dst_graph, int dst_x, int dst_y, int src_graph, int x, int y, int w, int h,
                    int flags);

// --- Scrolls ---
// Fénix's scroll[n] global. A process with ctype = c_scroll is drawn relative to
// the scroll; `camera` (a process id) keeps the view centred on that process.
struct ScrollInfo {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int z = 512;
    int camera = 0;
    int ratio = 200;
    int speed = 0;
    int region1 = -1, region2 = -1;
    int flags1 = 0, flags2 = 0;
};
inline ScrollInfo scroll[10];

// flags: 1/2 = foreground wraps horizontally/vertically, 4/8 = background.
void start_scroll(int n, int file, int graph, int back_graph, int region, int flags);
void stop_scroll(int n);

namespace render {

bool init(const char* title, int width, int height, bool fullscreen);
void shutdown();
SDL_Renderer* renderer();
SDL_Window* window();
int width();
int height();
void set_fullscreen(bool on);
void set_title(const char* title);

// Converts window pixel coordinates to game coordinates.
void window_to_logical(float wx, float wy, float& lx, float& ly);

// Draws the whole frame: background, processes and texts sorted by z, mouse.
void draw_frame();
// Something the engine draws on top of every frame shown (not in get_screen()).
void set_overlay(void (*draw)());

// Another view of the same game: some things drawn mirrored across the
// vertical line x = axis, without touching the game state (online, the second
// player sees the players' HUD swapped, so each one finds themselves on the left).
struct Mirror {
    int axis = 0;
    // 0 drawn as it is, 1 mirrored, 2 mirrored and flipped horizontally.
    int (*process)(const Process& p) = nullptr;
    bool (*text)(int x, int y, int align) = nullptr;
};
void set_mirror(Mirror mirror);
const Mirror& mirror();
// Regions, scrolls, background and drawing target as at start-up (the window
// and the overlay stay).
void reset();

// Saves the next drawn frame as a PNG.
void request_screenshot(std::string path);

// Draws `m` the way Fénix draws a process graphic: (x, y) is where control point 0
// lands, angle in thousandths of a degree, sizes in percent.
void draw_map(Map& m, int x, int y, int angle, int size_x, int size_y, int flags, int alpha, int region);

}  // namespace render
}  // namespace fx
