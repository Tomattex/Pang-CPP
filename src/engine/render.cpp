#include "engine/render.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <vector>

#include "stb_image_write.h"

#include "engine/files.hpp"
#include "engine/graphics.hpp"
#include "engine/input.hpp"
#include "engine/process.hpp"
#include "engine/runtime.hpp"
#include "engine/text.hpp"
#include "engine/transform.hpp"

namespace fx {

namespace {

SDL_Window* g_window = nullptr;
SDL_Renderer* g_renderer = nullptr;
int g_screen_w = 800, g_screen_h = 600;

struct Region {
    int x = 0, y = 0, w = 0, h = 0;
};
std::array<Region, 32> g_regions{};

struct ScrollSetup {
    bool active = false;
    int file = 0, graph = 0, back = 0, region = 0, flags = 0;
};
std::array<ScrollSetup, 10> g_scrolls{};

std::unique_ptr<Map> g_background;
std::string g_screenshot_path;
void (*g_overlay)() = nullptr;

int g_drawing_file = 0, g_drawing_graph = 0;
uint32_t g_drawing_color = 0xffffffffu;

Map& background() {
    if (!g_background || g_background->width() != g_screen_w || g_background->height() != g_screen_h)
        g_background = std::make_unique<Map>(g_screen_w, g_screen_h);
    return *g_background;
}

// The map a drawing function works on; graph 0 is the background.
Map* target_map(int file, int graph) { return graph == 0 ? &background() : map(file, graph); }

Region region_rect(int region) {
    if (region <= 0 || region >= static_cast<int>(g_regions.size())) return {0, 0, g_screen_w, g_screen_h};
    return g_regions[region];
}

void set_clip(int region) {
    if (region <= 0 || region >= static_cast<int>(g_regions.size())) {
        SDL_SetRenderClipRect(g_renderer, nullptr);
        return;
    }
    const Region& r = g_regions[region];
    const SDL_Rect rect{r.x, r.y, r.w, r.h};
    SDL_SetRenderClipRect(g_renderer, &rect);
}

render::Mirror g_mirror;

// `screen`: a process drawn straight on the screen (not inside a scroll), which
// the view mirror applies to.
void draw_process(Process& p, int dx = 0, int dy = 0, bool screen = false) {
    Map* m = map(p.file, p.graph);
    if (!m) return;
    const bool uniform = p.size_x == 100 && p.size_y == 100;
    int px = p.resolution ? p.x / p.resolution : p.x;
    const int py = p.resolution ? p.y / p.resolution : p.y;
    int flags = p.flags;
    if (const int how = screen && g_mirror.process ? g_mirror.process(p) : 0) {
        px = 2 * g_mirror.axis - px;
        if (how == 2) flags ^= 1;
    }
    render::draw_map(*m, px + dx, py + dy, p.angle, uniform ? p.size : p.size_x, uniform ? p.size : p.size_y, flags,
                     p.alpha, p.region);
}

int wrap(int v, int n) { return n > 0 ? ((v % n) + n) % n : 0; }

// Source weight (0..255) Fénix's 16-bit alpha tables give to alpha `a`: the
// 256 levels are grouped in `alpha_steps` bands and each band uses its middle
// value, so alpha 0 still lets a sliver through (2/256 with the game's 64 steps).
int alpha_factor(int a) {
    const int steps = std::clamp(alpha_steps, 1, 128);
    const int inc = 256 / steps;
    const int factor = std::min(256, (a / inc) * inc + inc / 2);
    return std::min(255, factor * 255 / 256);
}

// Fénix's scroll_update(): follow the camera, then wrap or clamp.
void update_scroll(int n) {
    ScrollInfo& s = scroll[n];
    const ScrollSetup& setup = g_scrolls[n];
    const Region r = region_rect(setup.region);
    const Map* fg = map(setup.file, setup.graph);
    if (const Process* cam = scheduler().find(s.camera)) {
        int tx = cam->x - r.w / 2, ty = cam->y - r.h / 2;
        if (s.speed > 0) {
            tx = std::clamp(tx, s.x0 - s.speed, s.x0 + s.speed);
            ty = std::clamp(ty, s.y0 - s.speed, s.y0 + s.speed);
        }
        s.x0 = tx, s.y0 = ty;
    }
    if (fg) {
        if (setup.flags & 1) s.x0 = wrap(s.x0, fg->width());
        else s.x0 = std::clamp(s.x0, 0, std::max(0, fg->width() - r.w));
        if (setup.flags & 2) s.y0 = wrap(s.y0, fg->height());
        else s.y0 = std::clamp(s.y0, 0, std::max(0, fg->height() - r.h));
    }
    s.x1 = s.x0 + r.w;
    s.y1 = s.y0 + r.h;
}

// Like Fénix's gr_scroll_draw(), the plane is always tiled across the region:
// the wrap flags only decide whether the camera position is clamped.
void draw_scroll_plane(Map& m, int x0, int y0, const Region& r) {
    SDL_Texture* tex = m.texture(g_renderer);
    if (!tex) return;
    SDL_SetTextureAlphaMod(tex, 255);
    const int w = m.width(), h = m.height();
    for (int ty = -wrap(y0, h); ty < r.h; ty += h) {
        for (int tx = -wrap(x0, w); tx < r.w; tx += w) {
            const SDL_FRect dst{float(r.x + tx), float(r.y + ty), float(w), float(h)};
            SDL_RenderTexture(g_renderer, tex, nullptr, &dst);
        }
    }
}

void draw_scroll(int n) {
    const ScrollSetup& setup = g_scrolls[n];
    const ScrollInfo& s = scroll[n];
    const Region r = region_rect(setup.region);
    const SDL_Rect clip{r.x, r.y, r.w, r.h};
    SDL_SetRenderClipRect(g_renderer, &clip);
    if (Map* back = map(setup.file, setup.back)) {
        const int ratio = s.ratio ? s.ratio : 100;
        draw_scroll_plane(*back, s.x0 * 100 / ratio, s.y0 * 100 / ratio, r);
    }
    if (Map* fg = map(setup.file, setup.graph)) draw_scroll_plane(*fg, s.x0, s.y0, r);

    std::vector<Process*> procs;
    for (const auto& up : scheduler().instances()) {
        Process* p = up.get();
        const bool visible = p->alive() && (p->status() == Status::Running || p->status() == Status::Frozen);
        if (visible && p->graph > 0 && p->ctype == c_scroll) procs.push_back(p);
    }
    std::stable_sort(procs.begin(), procs.end(), [](const Process* a, const Process* b) { return a->z > b->z; });
    for (Process* p : procs) draw_process(*p, r.x - s.x0, r.y - s.y0);
}

// Draws the whole scene into the current render target: background, then
// processes, texts, scrolls and the mouse sorted by z (higher z is further away).
void compose() {
    SDL_SetRenderClipRect(g_renderer, nullptr);
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);

    if (g_background) {
        if (SDL_Texture* tex = g_background->texture(g_renderer)) {
            SDL_SetTextureAlphaMod(tex, 255);
            SDL_RenderTexture(g_renderer, tex, nullptr, nullptr);
        }
    }

    enum Kind { kProcess, kText, kScroll, kMouse };
    struct Item {
        int z;
        Kind kind;
        Process* proc;
        int n;  // text id or scroll number
    };
    std::vector<Item> items;
    for (const auto& up : scheduler().instances()) {
        Process* p = up.get();
        const bool visible = p->alive() && (p->status() == Status::Running || p->status() == Status::Frozen);
        if (visible && p->graph > 0 && p->ctype == c_screen) items.push_back({p->z, kProcess, p, 0});
    }
    for (const text::Entry& t : text::list()) items.push_back({t.z, kText, nullptr, t.id});
    for (int n = 0; n < static_cast<int>(g_scrolls.size()); ++n)
        if (g_scrolls[n].active) items.push_back({scroll[n].z, kScroll, nullptr, n});
    if (mouse.graph > 0) items.push_back({mouse.z, kMouse, nullptr, 0});
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.z > b.z; });

    for (const Item& it : items) {
        switch (it.kind) {
            case kProcess: draw_process(*it.proc, 0, 0, true); break;
            case kText:
                SDL_SetRenderClipRect(g_renderer, nullptr);
                text::draw(it.n);
                break;
            case kScroll: draw_scroll(it.n); break;
            case kMouse:
                if (Map* m = map(mouse.file, mouse.graph))
                    render::draw_map(*m, mouse.x, mouse.y, mouse.angle, mouse.size, mouse.size, mouse.flags, 255,
                                     mouse.region);
                break;
        }
    }
    SDL_SetRenderClipRect(g_renderer, nullptr);
}

// Renders the scene off-screen at the game's resolution and reads it back.
// The frame as the game draws it; `with_overlay` adds what the engine draws on
// top (screenshots show it, get_screen() does not).
SDL_Surface* capture(bool with_overlay = false) {
    SDL_Texture* target =
        SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, g_screen_w, g_screen_h);
    if (!target) return nullptr;
    SDL_Texture* previous = SDL_GetRenderTarget(g_renderer);
    SDL_SetRenderTarget(g_renderer, target);
    compose();
    if (with_overlay && g_overlay) g_overlay();
    SDL_Surface* shot = SDL_RenderReadPixels(g_renderer, nullptr);
    SDL_SetRenderTarget(g_renderer, previous);
    SDL_DestroyTexture(target);
    if (!shot) return nullptr;
    SDL_Surface* argb = SDL_ConvertSurface(shot, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(shot);
    return argb;
}

bool write_png(const std::string& path, int w, int h, const uint32_t* argb, int pitch_px) {
    std::vector<uint8_t> rgba(size_t(w) * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint32_t c = argb[size_t(y) * pitch_px + x];
            uint8_t* d = &rgba[(size_t(y) * w + x) * 4];
            d[0] = (c >> 16) & 0xff, d[1] = (c >> 8) & 0xff, d[2] = c & 0xff, d[3] = (c >> 24) & 0xff;
        }
    // Through write_file(), so online play keeps the guest's partida.png untouched.
    std::vector<uint8_t> png;
    const auto append = [](void* context, void* data, int size) {
        auto* out = static_cast<std::vector<uint8_t>*>(context);
        const auto* bytes = static_cast<const uint8_t*>(data);
        out->insert(out->end(), bytes, bytes + size);
    };
    if (!stbi_write_png_to_func(append, &png, w, h, 4, rgba.data(), w * 4)) return false;
    const std::u8string u8(path.begin(), path.end());
    return write_file(std::filesystem::path(u8), png.data(), png.size());
}

void save_screenshot(const std::string& path) {
    SDL_Surface* shot = capture(true);
    if (!shot) return;
    std::vector<uint32_t> px(size_t(shot->w) * shot->h);
    for (int y = 0; y < shot->h; ++y)
        for (int x = 0; x < shot->w; ++x)
            px[size_t(y) * shot->w + x] =
                static_cast<const uint32_t*>(shot->pixels)[size_t(y) * (shot->pitch / 4) + x] | 0xff000000u;
    if (!write_png(path, shot->w, shot->h, px.data(), shot->w)) SDL_Log("No se pudo guardar %s", path.c_str());
    SDL_DestroySurface(shot);
}

}  // namespace

// --- Fénix API -------------------------------------------------------------------

void define_region(int n, int x, int y, int width, int height) {
    if (n > 0 && n < static_cast<int>(g_regions.size())) g_regions[n] = {x, y, width, height};
}

// Clears the background and draws the map centred on the screen (its control
// point does not matter).
void put_screen(int file, int graph) {
    Map& bg = background();
    bg.clear();  // put_screen(0, 0) draws the (now empty) background onto itself
    const Map* m = map(file, graph);
    if (!m) return;
    const Point c = m->center();
    bg.blit(*m, (g_screen_w - m->width()) / 2 + c.x, (g_screen_h - m->height()) / 2 + c.y);
}

void clear_screen() {
    if (g_background) g_background->clear();
}

void xput(int file, int graph, int x, int y, int angle, int size, int flags, int /*region*/) {
    const Map* m = map(file, graph);
    if (!m) return;
    Map& bg = background();
    const SpriteTransform t = SpriteTransform::make(*m, x, y, angle, size, size, flags);
    const BoundingBox b = t.bounds().clipped(0, 0, bg.width(), bg.height());
    for (int py = b.y0; py < b.y1; ++py)
        for (int px = b.x0; px < b.x1; ++px) {
            int sx, sy;
            if (t.source_pixel(px, py, sx, sy) && m->opaque(sx, sy)) bg.pixels()[size_t(py) * bg.width() + px] = m->pixel(sx, sy);
        }
    bg.mark_dirty();
}

int get_screen() {
    SDL_Surface* shot = capture();
    if (!shot) return 0;
    auto m = std::make_unique<Map>(shot->w, shot->h);
    for (int y = 0; y < shot->h; ++y) {
        const auto* row = reinterpret_cast<const uint8_t*>(shot->pixels) + size_t(y) * shot->pitch;
        for (int x = 0; x < shot->w; ++x) {
            const uint32_t c = reinterpret_cast<const uint32_t*>(row)[x];
            // Black is colour 0 in 16-bit Fénix, so it turns transparent.
            m->pixels()[size_t(y) * shot->w + x] = to_fenix_pixel((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff, 255);
        }
    }
    SDL_DestroySurface(shot);
    m->mark_dirty();
    return graphics().add_map(std::move(m));
}

bool save_png(int file, int graph, std::string_view path) {
    const Map* m = target_map(file, graph);
    if (!m) return false;
    const auto u8 = resolve(path).u8string();
    return write_png(std::string(u8.begin(), u8.end()), m->width(), m->height(), m->pixels(), m->width());
}

void drawing_map(int file, int graph) { g_drawing_file = file, g_drawing_graph = graph; }

void drawing_color(int color565) { g_drawing_color = rgb565_to_argb(color565); }

void draw_fcircle(int x, int y, int radius) {
    Map* m = target_map(g_drawing_file, g_drawing_graph);
    if (!m) return;
    for (int dy = -radius; dy <= radius; ++dy) {
        const int dx = static_cast<int>(std::sqrt(double(radius) * radius - double(dy) * dy));
        for (int px = x - dx; px <= x + dx; ++px) m->set_pixel(px, y + dy, g_drawing_color);
    }
}

void map_block_copy(int file, int dst_graph, int dst_x, int dst_y, int src_graph, int x, int y, int w, int h,
                    int flags) {
    Map* dst = target_map(file, dst_graph);
    const Map* src = target_map(file, src_graph);
    if (!dst || !src || w <= 0 || h <= 0) return;
    const bool copy_zero = flags & 128;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const int sx = (flags & 1) ? x + w - 1 - i : x + i, sy = (flags & 2) ? y + h - 1 - j : y + j;
            const int dx = dst_x + i, dy = dst_y + j;
            if (sx < 0 || sy < 0 || sx >= src->width() || sy >= src->height()) continue;
            if (dx < 0 || dy < 0 || dx >= dst->width() || dy >= dst->height()) continue;
            const uint32_t c = src->pixel(sx, sy);
            if ((c >> 24) || copy_zero) dst->set_pixel(dx, dy, c);
        }
}

void start_scroll(int n, int file, int graph, int back_graph, int region, int flags) {
    if (n < 0 || n >= static_cast<int>(g_scrolls.size())) return;
    g_scrolls[n] = {true, file, graph, back_graph, region, flags};
    scroll[n].x0 = scroll[n].y0 = 0;
}

void stop_scroll(int n) {
    if (n >= 0 && n < static_cast<int>(g_scrolls.size())) g_scrolls[n].active = false;
}

// --- Renderer --------------------------------------------------------------------

namespace render {

bool init(const char* title, int width, int height, bool fullscreen) {
    g_screen_w = width, g_screen_h = height;
    g_regions[0] = {0, 0, width, height};
    SDL_WindowFlags wf = SDL_WINDOW_RESIZABLE | (fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
    if (!SDL_CreateWindowAndRenderer(title, width, height, wf, &g_window, &g_renderer)) {
        SDL_Log("No se pudo crear la ventana: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderLogicalPresentation(g_renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_SetRenderVSync(g_renderer, 0);  // pacing is done by the runtime
    SDL_HideCursor();                   // gr_init(): SDL_ShowCursor(0); the game draws its own pointer
    return true;
}

void shutdown() {
    g_background.reset();
    if (g_renderer) SDL_DestroyRenderer(g_renderer);
    if (g_window) SDL_DestroyWindow(g_window);
    g_renderer = nullptr, g_window = nullptr;
}

SDL_Renderer* renderer() { return g_renderer; }
SDL_Window* window() { return g_window; }
int width() { return g_screen_w; }
int height() { return g_screen_h; }

void set_fullscreen(bool on) {
    if (g_window) SDL_SetWindowFullscreen(g_window, on);
}

void set_title(const char* title) {
    if (g_window) SDL_SetWindowTitle(g_window, title);
}

void window_to_logical(float wx, float wy, float& lx, float& ly) {
    if (!g_renderer || !SDL_RenderCoordinatesFromWindow(g_renderer, wx, wy, &lx, &ly)) lx = wx, ly = wy;
}

void draw_map(Map& m, int x, int y, int angle, int size_x, int size_y, int flags, int alpha, int region) {
    if (size_x <= 0 || size_y <= 0 || alpha <= 0) return;
    SDL_Texture* tex = m.texture(g_renderer);
    if (!tex) return;

    const SpriteTransform t = SpriteTransform::make(m, x, y, angle, size_x, size_y, flags);
    const float sx = size_x / 100.0f, sy = size_y / 100.0f;
    const SDL_FRect dst{x - t.cx * sx, y - t.cy * sy, m.width() * sx, m.height() * sy};
    const SDL_FPoint pivot{t.cx * sx, t.cy * sy};

    // Fénix's draw_instance(): an alpha below 255 becomes flag 8 (B_ALPHA)
    // with the alpha in bits 8-15, and the blitter honours B_ALPHA before the
    // 50% translucency of flag 4. The game also sets flag 8 itself (its trail
    // sprites add 4 to their flags twice), which means alpha 0: nearly invisible.
    if (alpha < 255) flags |= B_ALPHA | (alpha << 8);
    int a = 255;
    if (flags & B_ALPHA) a = alpha_factor((flags >> 8) & 0xff);
    else if (flags & B_TRANSLUCENT) a = 128;
    SDL_SetTextureAlphaMod(tex, static_cast<Uint8>(a));

    int flip = SDL_FLIP_NONE;
    if (flags & B_HMIRROR) flip |= SDL_FLIP_HORIZONTAL;
    if (flags & B_VMIRROR) flip |= SDL_FLIP_VERTICAL;

    set_clip(region);
    SDL_RenderTextureRotated(g_renderer, tex, nullptr, &dst, -angle / 1000.0, &pivot, static_cast<SDL_FlipMode>(flip));
}

void draw_frame() {
    for (int n = 0; n < static_cast<int>(g_scrolls.size()); ++n)
        if (g_scrolls[n].active) update_scroll(n);
    if (!g_screenshot_path.empty()) {
        save_screenshot(g_screenshot_path);
        g_screenshot_path.clear();
    }
    compose();
    if (g_overlay) g_overlay();
    SDL_RenderPresent(g_renderer);
}

void set_overlay(void (*draw)()) { g_overlay = draw; }

void set_mirror(Mirror m) { g_mirror = m; }
const Mirror& mirror() { return g_mirror; }

void reset() {
    g_regions = {};
    g_scrolls = {};
    for (ScrollInfo& s : scroll) s = ScrollInfo{};
    g_background.reset();
    g_drawing_file = g_drawing_graph = 0;
    g_drawing_color = 0xffffffffu;
}

void request_screenshot(std::string path) { g_screenshot_path = std::move(path); }

}  // namespace render
}  // namespace fx
