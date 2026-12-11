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
// FADE(r, g, b, speed): towards those percentages of every colour (see render.cpp).
void fade(int r, int g, int b, int speed);
bool fading();  // the FADING global
void xput(int file, int graph, int x, int y, int angle, int size, int flags, int region);

// Copy of the screen as last drawn, as a new system map; returns its code.
int get_screen();
bool save_png(int file, int graph, std::string_view path);

// Primitives drawn into a map (drawing_map) with the drawing_color().
void drawing_map(int file, int graph);
void drawing_color(int color565);
void draw_fcircle(int x, int y, int radius);
void draw_box(int x0, int y0, int x1, int y1);  // filled, BennuGD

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

// Draws the whole frame like Fénix did, pixel by pixel with its software
// blitter (engine/blit.hpp): background, processes and texts sorted by z, mouse.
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
    // Whether anything is mirrored now (such a view is drawn whole every frame).
    bool (*active)() = nullptr;
};
void set_mirror(Mirror mirror);
const Mirror& mirror();
// Regions, scrolls, background and drawing target as at start-up (the window
// and the overlay stay).
void reset();

// Saves the next drawn frame as a PNG.
void request_screenshot(std::string path);

// --- Fénix's object list ---------------------------------------------------------
// The order things are drawn in is kept from one frame to the next (see
// render.cpp); these say what changed.
// Something appeared, went, was signalled or changed visibility: build it again.
void object_list_dirty();
// A process changed its z: sort it again.
void object_list_unsorted();
// gr_new_object(): the id of a new object (texts are objects), which also
// means building the list again.
int new_object();

// --- Fénix's dirty zones -----------------------------------------------------------
// What has to be drawn again in the next frame (see render.cpp).
// gr_mark_rect(): the zones under a `width` x `height` box at (x, y).
void mark_rect(int x, int y, int width, int height);
// gr_mark_instance(): the zones under where the process was last looked at.
void mark_process(const Process& p);
// instance_update_bbox(): looks at where the process' graphic is now.
void update_process_box(Process& p);

}  // namespace render
}  // namespace fx
