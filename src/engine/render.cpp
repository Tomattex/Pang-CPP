#include "engine/render.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <vector>

#include "stb_image_write.h"

#include "engine/blit.hpp"
#include "engine/files.hpp"
#include "engine/graphics.hpp"
#include "engine/input.hpp"
#include "engine/msvcrt_sort.hpp"
#include "engine/process.hpp"
#include "engine/runtime.hpp"
#include "engine/text.hpp"

namespace fx {

namespace {

SDL_Window* g_window = nullptr;
SDL_Renderer* g_renderer = nullptr;
int g_screen_w = 800, g_screen_h = 600;

// Fénix's regions[]: 0 is the whole screen; one never defined is the pixel at
// (0, 0), as the zeroed array left it.
std::array<blit::Region, 32> g_regions;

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

// The screen, drawn in memory the way Fénix drew its own (see compose()), and
// the texture that shows it.
std::vector<uint32_t> g_frame;
SDL_Texture* g_frame_tex = nullptr;

Map& background() {
    if (!g_background || g_background->width() != g_screen_w || g_background->height() != g_screen_h)
        g_background = std::make_unique<Map>(g_screen_w, g_screen_h);
    return *g_background;
}

// The map a drawing function works on; graph 0 is the background.
Map* target_map(int file, int graph) { return graph == 0 ? &background() : map(file, graph); }

void reset_regions() {
    g_regions.fill({0, 0, 0, 0});
    g_regions[0] = {0, 0, g_screen_w - 1, g_screen_h - 1};
}

const blit::Region& region(int n) { return g_regions[n < 1 || n > 31 ? 0 : n]; }

render::Mirror g_mirror;

// Something drawn on: the screen being composed, or a map.
struct Canvas {
    uint32_t* px;
    int w, h;
};

Canvas canvas(Map& m) { return {m.pixels(), m.width(), m.height()}; }

// gr_blit() or gr_rotated_blit() of `m` with its control point 0 on (x, y),
// chosen like draw_instance() does. With the 16-bit colours on, blends work on
// RGB565 like Fénix's screen (compose() quantises plain copies at the end).
void blit_map(Canvas dst, const blit::Region& clip, const Map& m, int x, int y, int flags, int angle, int scalex,
              int scaley) {
    m.analyzed();
    if (true_color()) {
        const blit::Ink32 k = blit::ink32(flags);
        const auto put = [&](int px, int py, uint32_t c) {
            uint32_t& d = dst.px[static_cast<size_t>(py) * dst.w + px];
            d = blit::mix32(k, c, d);
        };
        if (angle || scalex != 100 || scaley != 100)
            blit::rotated(m, clip, dst.w, dst.h, x, y, flags, angle, scalex, scaley, put);
        else
            blit::plain(m, clip, dst.w, dst.h, x, y, flags, put);
        return;
    }
    const blit::Ink k = blit::ink(flags, alpha_steps);
    const bool key = !(flags & blit::B_NOCOLORKEY), c16 = colors16();
    const auto put = [&](int px, int py, uint32_t c) {
        if (key && !(c >> 24)) return;
        uint32_t& d = dst.px[static_cast<size_t>(py) * dst.w + px];
        if (k.plain()) d = c;
        else if (c16) d = rgb565_to_argb(blit::mix565(k, argb_to_565(c), argb_to_565(d | 0xff000000u)));
        else d = blit::mix888(k, c, d);
    };
    if (angle || scalex != 100 || scaley != 100)
        blit::rotated(m, clip, dst.w, dst.h, x, y, flags, angle, scalex, scaley, put);
    else
        blit::plain(m, clip, dst.w, dst.h, x, y, flags, put);
}

// draw_instance(): a process graphic as it is shown, clipped to `clip` and
// moved by (dx, dy). `screen`: drawn straight on the screen (not inside a
// scroll), which the view mirror applies to.
void draw_process(Canvas dst, const Process& p, const blit::Region& clip, int dx = 0, int dy = 0,
                  bool screen = false) {
    const Map* m = map(p.file, p.graph);
    if (!m || p.alpha <= 0) return;
    int x = p.resolution ? p.x / p.resolution : p.x;
    const int y = p.resolution ? p.y / p.resolution : p.y;
    int flags = p.flags;
    if (const int how = screen && g_mirror.process ? g_mirror.process(p) : 0) {
        x = 2 * g_mirror.axis - x;
        if (how == 2) flags ^= B_HMIRROR;
    }
    // An alpha below 255 becomes flag 8 (B_ALPHA) with the alpha in bits 8-15,
    // and the blitter honours B_ALPHA before the 50% translucency of flag 4. The
    // game also sets flag 8 itself (its trail sprites add 4 to their flags
    // twice), which means alpha 0: nearly invisible.
    if (p.alpha < 255) flags |= B_ALPHA | (p.alpha << 8);
    const bool uniform = p.size_x == 100 && p.size_y == 100;
    blit_map(dst, clip, *m, x + dx, y + dy, flags, p.angle, uniform ? p.size : p.size_x, uniform ? p.size : p.size_y);
}

// --- Dirty zones -------------------------------------------------------------------
// With restore_type and dump_type at 0 (their default) Fénix does not draw the
// whole screen every frame. The screen is split in 16 x 8 zones; each frame
// marks the zones under whatever changed (where it was and where it is now),
// gives only those zones their background back and draws again only what
// touches them, clipped to them. The rest keeps the pixels it had. That shows:
// a scaled graphic clipped at a zone's edge samples its texture slightly
// differently, and whatever nothing marked stays on screen.

using Zones = std::array<uint8_t, 16>;
Zones g_zones;        // zonearray: bit y of g_zones[x] is zone (x, y)
Zones g_extra_zones;  // the same for the port's own processes (Process::extra)
bool g_background_black = true;   // background_is_black
bool g_background_dirty = false;  // the whole screen gets its background back next time
blit::Region g_mouse_box{-2, -2, -2, -2};  // last_mouse_bbox
uint32_t g_look = 0;                       // colors16_generation() g_frame was drawn with

// The zones from (x0, y0) to (x1, y1), both included, walked like Fénix's loops.
// A zone row past the 8th still counts as 1 << row in a byte: the x86 took the
// shift count modulo 32.
void mark_box(long long x0, long long y0, long long x1, long long y1, Zones& zones = g_zones) {
    const int w = g_screen_w / 16, h = g_screen_h / 8;
    if (w <= 0 || h <= 0) return;
    uint8_t rows = 0;
    for (long long k = y0 / h, n = 0; k * h <= y1 && n < 32; ++k, ++n)
        if ((k & 31) < 8) rows |= static_cast<uint8_t>(1u << (k & 31));
    if (!rows) return;
    for (long long k = std::max(x0 / w, 0LL); k * w <= x1 && k < 16; ++k) zones[k] |= rows;
}

// instance_update_bbox(): where the process' graphic is now, on the screen.
void update_box(Process& p) {
    const Map* m = map(p.file, p.graph);
    if (!m) return;
    int x = p.x, y = p.y;
    if (p.resolution) x /= p.resolution, y /= p.resolution;
    const bool uniform = p.size_x == 100 && p.size_y == 100;
    blit::Region b = blit::bbox(*m, x, y, p.flags, p.angle, uniform ? p.size : p.size_x, uniform ? p.size : p.size_y);
    if (p.ctype == c_scroll) {  // (always the first scroll's position)
        b.x -= scroll[0].x0, b.x2 -= scroll[0].x0;
        b.y -= scroll[0].y0, b.y2 -= scroll[0].y0;
    }
    p.box = {b.x, b.y, b.x2, b.y2};
}

void mark_box(const Process& p) {
    mark_box(p.box.x0, p.box.y0, p.box.x1, p.box.y1, p.extra ? g_extra_zones : g_zones);
}

// As gr_init() leaves things: a black screen with every zone to draw.
void reset_screen() {
    g_frame.assign(static_cast<size_t>(g_screen_w) * g_screen_h, 0);
    g_zones.fill(0xff), g_extra_zones.fill(0);
    g_background_black = true, g_background_dirty = false;
    g_mouse_box = {-2, -2, -2, -2};
}

// instance_poschanged(): drawn differently from last time (z and the region
// do not count), or its graphic was modified since it was last drawn.
bool moved(const Process& p) {
    if (const Map* m = map(p.file, p.graph); m && m->modified()) return true;
    const Process::Saved& s = p.saved;
    return s.x != p.x || s.y != p.y || s.graph != p.graph || s.angle != p.angle || s.alpha != p.alpha ||
           s.size != p.size || s.size_x != p.size_x || s.size_y != p.size_y || s.flags != p.flags || s.file != p.file;
}

// instance_posupdate().
void remember(Process& p) {
    p.saved = {p.x, p.y, p.graph, p.angle, p.alpha, p.size, p.size_x, p.size_y, p.flags, p.file};
}

int wrap(int v, int n) { return n > 0 ? ((v % n) + n) % n : 0; }

// The first part of Fénix's gr_scroll_draw(): the camera, then the limits of a
// plane that does not wrap around. A wrapping plane keeps counting (x0 can go
// past its width), so the processes in it stay where they are.
void update_scroll(int n) {
    ScrollInfo& s = scroll[n];
    const ScrollSetup& setup = g_scrolls[n];
    const Map* fg = map(setup.file, setup.graph);
    if (!fg) return;
    const blit::Region& r = region(setup.region);
    const int w = r.x2 - r.x + 1, h = r.y2 - r.y + 1;
    if (Process* cam = scheduler().find(s.camera)) {
        update_box(*cam);
        const int speed = s.speed ? s.speed : 9999999;
        int cx = cam->x, cy = cam->y;
        if (cam->resolution) cx /= cam->resolution, cy /= cam->resolution;
        cx -= w / 2, cy -= h / 2;
        if (s.x0 < cx) s.x0 = std::min(s.x0 + speed, cx);
        if (s.y0 < cy) s.y0 = std::min(s.y0 + speed, cy);
        if (s.x0 > cx) s.x0 = std::max(s.x0 - speed, cx);
        if (s.y0 > cy) s.y0 = std::max(s.y0 - speed, cy);
    }
    if (!(setup.flags & 1)) s.x0 = std::max(0, std::min(s.x0, fg->width() - w));
    if (!(setup.flags & 2)) s.y0 = std::max(0, std::min(s.y0, fg->height() - h));
    if (s.ratio) s.x1 = s.x0 * 100 / s.ratio, s.y1 = s.y0 * 100 / s.ratio;
    if (const Map* back = map(setup.file, setup.back)) {
        if (!(setup.flags & 4)) s.x1 = std::max(0, std::min(s.x1, back->width() - w));
        if (!(setup.flags & 8)) s.y1 = std::max(0, std::min(s.y1, back->height() - h));
    }
}

// gr_scroll_draw(): the scroll follows its camera (every time it is drawn),
// then each plane is tiled across the region (whether it wraps or not), and
// the processes in the scroll go on top, all clipped to the region and `clip`.
void draw_scroll(Canvas dst, int n, const blit::Region* clip) {
    update_scroll(n);
    const ScrollSetup& setup = g_scrolls[n];
    const ScrollInfo& s = scroll[n];
    const Map* fg = map(setup.file, setup.graph);
    if (!fg) return;
    const blit::Region& area = region(setup.region);
    const blit::Region r = clip ? blit::intersect(area, *clip) : area;
    const auto plane = [&](const Map& m, int x0, int y0, int flags) {
        const Point c = m.center();
        for (int y = area.y - wrap(y0, m.height()); y < area.y2; y += m.height())
            for (int x = area.x - wrap(x0, m.width()); x < area.x2; x += m.width())
                blit_map(dst, r, m, x + c.x, y + c.y, flags, 0, 100, 100);
    };
    if (const Map* back = map(setup.file, setup.back)) plane(*back, s.x1, s.y1, s.flags2);
    plane(*fg, s.x0, s.y0, s.flags1);

    std::vector<Process*> procs;
    for (const auto& up : scheduler().instances()) {
        Process* p = up.get();
        const bool visible = p->alive() && (p->status() == Status::Running || p->status() == Status::Frozen);
        if (visible && p->graph > 0 && p->ctype == c_scroll) procs.push_back(p);
    }
    msvcrt_qsort(procs, [](const Process* a, const Process* b) { return b->z - a->z; });
    for (Process* p : procs) draw_process(dst, *p, r, area.x - s.x0, area.y - s.y0);
}

// --- Fénix's object list ---------------------------------------------------------
// gr_draw_screen() keeps the list of what to draw from one frame to the next.
// It is built again (processes in first_instance order, then the texts newest
// first, the mouse and the scrolls) only when something appeared, went or
// changed visibility, and sorted again when a process changed its z, always
// with msvcrt's qsort. Ties in z go by the objects' ids: a text has its own,
// but a process, the mouse or a scroll never gets one and keeps whatever id its
// slot held (an earlier text's, after a sort moved it there; 0 in fresh
// memory). So which of two equal z goes on top depends on that history, as in
// the original (where the menus' logo ends up under the picture behind it).

enum class ObjectKind { Process, Text, Mouse, Scroll };
struct Object {
    int z = 0, id = 0;
    ObjectKind kind = ObjectKind::Process;
    int what = 0;                         // process id, text id or scroll number
    blit::Region bbox{-2, -2, -2, -2};  // where it was last looked at (not for processes)
};
std::vector<Object> g_objects;  // object_list: every allocated slot
int g_object_count = 0;
bool g_list_dirty = true, g_list_unsorted = false;
int g_last_object_id = 0;  // last_dll_object_id

// compare_actions(), with 32-bit wrapping subtractions.
int compare_objects(const Object& a, const Object& b) {
    const long long d = a.z == b.z ? static_cast<long long>(a.id) - b.id : static_cast<long long>(b.z) - a.z;
    return static_cast<int>(static_cast<uint32_t>(d));
}

void sort_objects() {
    std::vector<Object> used(g_objects.begin(), g_objects.begin() + g_object_count);
    msvcrt_qsort(used, compare_objects);
    std::copy(used.begin(), used.end(), g_objects.begin());
}

void build_object_list() {
    int n = 0;
    for (const auto& up : scheduler().instances()) {
        const Process& p = *up;
        const bool shown = p.alive() && (p.status() == Status::Running || p.status() == Status::Frozen);
        if (!shown || p.graph == 0 || p.ctype != c_screen || p.extra) continue;
        if (static_cast<int>(g_objects.size()) == n) g_objects.resize(n + 16);
        Object& o = g_objects[n++];
        o.z = p.z, o.kind = ObjectKind::Process, o.what = p.id(), o.bbox = {-2, -2, -2, -2};
    }
    std::vector<text::Entry> texts = text::list();
    std::sort(texts.begin(), texts.end(),
              [](const text::Entry& a, const text::Entry& b) { return a.object > b.object; });
    const int needed = n + static_cast<int>(texts.size()) + 32;
    if (static_cast<int>(g_objects.size()) <= needed) g_objects.resize((needed & ~31) + 32);
    for (const text::Entry& t : texts) g_objects[n++] = {t.z, t.object, ObjectKind::Text, t.id};
    if (mouse.graph) {
        Object& o = g_objects[n++];
        o.z = mouse.z, o.kind = ObjectKind::Mouse, o.what = 0, o.bbox = g_mouse_box;
    }
    for (int s = 0; s < static_cast<int>(g_scrolls.size()); ++s) {
        if (!g_scrolls[s].active) continue;
        Object& o = g_objects[n++];
        o.z = scroll[s].z, o.kind = ObjectKind::Scroll, o.what = s, o.bbox = {-2, -2, -2, -2};
    }
    g_object_count = n;
    sort_objects();
}

void update_object_list() {
    if (g_list_dirty) {
        build_object_list();
    } else if (g_list_unsorted) {
        for (int i = 0; i < g_object_count; ++i)
            if (g_objects[i].kind == ObjectKind::Process)
                if (const Process* p = scheduler().find_instance(g_objects[i].what)) g_objects[i].z = p->z;
        sort_objects();
    } else {
        for (int i = 1; i < g_object_count; ++i)
            if (g_objects[i].z > g_objects[i - 1].z) {
                sort_objects();
                break;
            }
    }
    g_list_dirty = g_list_unsorted = false;
}

// The port's own processes (Process::extra): not in object_list, so they
// change neither its order nor when it is built.
std::vector<Object> g_extras;

// The object list with the port's own processes slotted in by z, after the
// original's objects with the same z.
std::vector<Object*> draw_order() {
    g_extras.clear();
    for (const auto& up : scheduler().instances()) {
        const Process& p = *up;
        const bool shown = p.alive() && (p.status() == Status::Running || p.status() == Status::Frozen);
        if (p.extra && shown && p.graph != 0 && p.ctype == c_screen)
            g_extras.push_back({p.z, 0, ObjectKind::Process, p.id()});
    }
    std::stable_sort(g_extras.begin(), g_extras.end(), [](const Object& a, const Object& b) { return a.z > b.z; });
    std::vector<Object*> order;
    order.reserve(g_object_count + g_extras.size());
    size_t e = 0;
    for (int i = 0; i < g_object_count; ++i) {
        for (; e < g_extras.size() && g_extras[e].z > g_objects[i].z; ++e) order.push_back(&g_extras[e]);
        order.push_back(&g_objects[i]);
    }
    for (; e < g_extras.size(); ++e) order.push_back(&g_extras[e]);
    return order;
}

// A text's, the mouse's or a scroll's info function: where it is now (into
// o.bbox) and whether it changed. The mouse and the scrolls always have.
bool info(Object& o) {
    switch (o.kind) {
        case ObjectKind::Text: return text::info(o.what, o.bbox.x, o.bbox.y, o.bbox.x2, o.bbox.y2);
        case ObjectKind::Mouse:
            if (const Map* m = map(mouse.file, mouse.graph)) {
                g_mouse_box = blit::bbox(*m, mouse.x, mouse.y, mouse.flags, mouse.angle, mouse.size, mouse.size);
                o.bbox = g_mouse_box;
                return true;
            }
            o.bbox = {-1, -1, -1, -1};
            return false;
        case ObjectKind::Scroll: o.bbox = region(g_scrolls[o.what].region); return true;
        case ObjectKind::Process: break;
    }
    return false;
}

// gr_mark_instances(): marks the zones under every object (or, with
// `only_changed`, under the ones that changed), where it was and where it is.
void mark_objects(const std::vector<Object*>& order, bool only_changed) {
    for (Object* o : order) {
        if (o->kind == ObjectKind::Process) {
            Process* p = scheduler().find_instance(o->what);
            if (!p) continue;
            if (only_changed) {
                if (!moved(*p)) continue;
                mark_box(*p);
                remember(*p);
                update_box(*p);
                mark_box(*p);
            } else {
                mark_box(*p);  // (and the new place gets marked next frame)
                update_box(*p);
            }
        } else {
            const blit::Region before = o->bbox;
            const bool changed = info(*o);
            if (!only_changed || changed) mark_box(before.x, before.y, before.x2, before.y2);
            if (changed) mark_box(o->bbox.x, o->bbox.y, o->bbox.x2, o->bbox.y2);
        }
    }
}

// gr_mark_rects(): the zones marked in `zones` as rectangles, clearing them.
// Each one is a run of zones across, grown downwards while the whole run is marked.
std::vector<blit::Region> take_rects(Zones& zones) {
    const int w = g_screen_w / 16, h = g_screen_h / 8;
    const auto marked = [&zones](int x, int y) { return (zones[x] >> y) & 1; };
    const auto unmark = [&zones](int x, int y) { zones[x] = static_cast<uint8_t>(zones[x] & ~(1u << y)); };
    std::vector<blit::Region> rects;
    for (int x = 0; x < 16; ++x)
        for (int y = 0; y < 8; ++y) {
            if (!marked(x, y)) continue;
            unmark(x, y);
            int cw = 1, ch = 1;
            for (; x + cw < 16 && marked(x + cw, y); ++cw) unmark(x + cw, y);
            for (; y + ch < 8; ++ch) {
                int x2 = x;
                while (x2 < x + cw && marked(x2, y + ch)) ++x2;
                if (x2 < x + cw) break;
                for (x2 = x; x2 < x + cw; ++x2) unmark(x2, y + ch);
            }
            rects.push_back({w * x, h * y, w * (x + cw) - 1, h * (y + ch) - 1});
        }
    return rects;
}

// The background back on `r` of the screen (black when there is none).
void restore_background(std::vector<uint32_t>& frame, const blit::Region& r) {
    const bool black = g_background_black || !g_background;
    for (int y = r.y; y <= r.y2; ++y) {
        uint32_t* d = &frame[static_cast<size_t>(y) * g_screen_w + r.x];
        if (black) std::fill_n(d, r.x2 - r.x + 1, 0u);
        else std::copy_n(g_background->pixels() + static_cast<size_t>(y) * g_screen_w + r.x, r.x2 - r.x + 1, d);
    }
    if (!black) g_background->analyzed();
}

// One object of the list drawn as the list's draw function does, clipped to
// `clip` too when there is one.
void draw_object(Canvas dst, const Object& o, const blit::Region* clip) {
    const auto within = [clip](const blit::Region& r) { return clip ? blit::intersect(r, *clip) : r; };
    switch (o.kind) {
        case ObjectKind::Process:
            if (const Process* p = scheduler().find_instance(o.what))
                draw_process(dst, *p, within(region(p->region)), 0, 0, true);
            break;
        case ObjectKind::Text: {
            const blit::Region r = within(g_regions[0]);
            text::draw(o.what, dst.px, dst.w, r.x, r.y, r.x2, r.y2);
            break;
        }
        case ObjectKind::Scroll:
            if (g_scrolls[o.what].active) draw_scroll(dst, o.what, clip);
            break;
        case ObjectKind::Mouse:
            if (const Map* m = map(mouse.file, mouse.graph))
                blit_map(dst, within(region(mouse.region)), *m, mouse.x, mouse.y, mouse.flags, mouse.angle, mouse.size,
                         mouse.size);
            break;
    }
}

// Fénix's gr_draw_screen() into `frame` (the screen's size), with
// restore_type `restore` (1 all the background, 0 the dirty zones) and
// dump_type `dump` (1 every object, 0 what touches the dirty zones, clipped
// to them). The object list goes higher z first (further away).
void compose(std::vector<uint32_t>& frame, int restore, int dump) {
    const size_t size = static_cast<size_t>(g_screen_w) * g_screen_h;
    if (frame.size() != size) frame.assign(size, 0);
    const Canvas dst{frame.data(), g_screen_w, g_screen_h};
    update_object_list();
    const std::vector<Object*> order = draw_order();

    std::vector<blit::Region> rects{g_regions[0]};
    if (!g_background_black && g_background && g_background->modified()) g_background_dirty = true;
    if (restore == 1 || g_background_dirty) {
        restore_background(frame, g_regions[0]);
        if (restore != 1)
            for (Object* o : order) {
                if (o->kind != ObjectKind::Process) info(*o);
                else if (Process* p = scheduler().find_instance(o->what)) update_box(*p);
            }
        g_zones.fill(0), g_extra_zones.fill(0);
    } else if (restore == 0) {
        mark_objects(order, dump == 0);
        // The port's own zones go after the original's, without the ones
        // those already cover.
        for (size_t x = 0; x < g_zones.size(); ++x) g_extra_zones[x] &= static_cast<uint8_t>(~g_zones[x]);
        rects = take_rects(g_zones);
        for (const blit::Region& r : take_rects(g_extra_zones)) rects.push_back(r);
        for (const blit::Region& r : rects) restore_background(frame, r);
    }

    if (dump == 0 && !g_background_dirty) {
        for (const blit::Region& r : rects)
            for (const Object* o : order) {
                if (o->kind == ObjectKind::Process) {
                    const Process* p = scheduler().find_instance(o->what);
                    if (!p || p->box.x1 < r.x || p->box.x0 > r.x2 || p->box.y1 < r.y || p->box.y0 > r.y2) continue;
                } else if (o->bbox.x2 < r.x || o->bbox.x > r.x2 || o->bbox.y2 < r.y || o->bbox.y > r.y2) {
                    continue;
                }
                draw_object(dst, *o, &r);
            }
    } else {
        for (const Object* o : order) draw_object(dst, *o, nullptr);
    }
    g_background_dirty = false;

    // The screen was 16-bit: what was copied as it is (sprites, texts) shows
    // its colours rounded down to RGB565 too.
    if (colors16())
        for (uint32_t& c : frame) c = rgb565_to_argb(argb_to_565(c | 0xff000000u));
}

// Draws g_frame over the whole current render target.
void show_frame() {
    if (!g_frame_tex) {
        g_frame_tex = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, g_screen_w,
                                        g_screen_h);
        if (!g_frame_tex) return;
        SDL_SetTextureBlendMode(g_frame_tex, SDL_BLENDMODE_NONE);
        SDL_SetTextureScaleMode(g_frame_tex, SDL_SCALEMODE_NEAREST);
    }
    SDL_UpdateTexture(g_frame_tex, nullptr, g_frame.data(), g_screen_w * 4);
    SDL_SetRenderClipRect(g_renderer, nullptr);
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
    SDL_RenderTexture(g_renderer, g_frame_tex, nullptr, nullptr);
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

// The frame as shown, with what the engine draws on top (get_screen() leaves
// that out): g_frame and the overlay rendered off-screen and read back.
void save_screenshot(const std::string& path) {
    SDL_Texture* target =
        SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, g_screen_w, g_screen_h);
    if (!target) return;
    SDL_Texture* previous = SDL_GetRenderTarget(g_renderer);
    SDL_SetRenderTarget(g_renderer, target);
    show_frame();
    if (g_overlay) g_overlay();
    SDL_Surface* shot = SDL_RenderReadPixels(g_renderer, nullptr);
    SDL_SetRenderTarget(g_renderer, previous);
    SDL_DestroyTexture(target);
    SDL_Surface* argb = shot ? SDL_ConvertSurface(shot, SDL_PIXELFORMAT_ARGB8888) : nullptr;
    SDL_DestroySurface(shot);
    if (!argb) return;
    std::vector<uint32_t> px(size_t(argb->w) * argb->h);
    for (int y = 0; y < argb->h; ++y)
        for (int x = 0; x < argb->w; ++x)
            px[size_t(y) * argb->w + x] =
                static_cast<const uint32_t*>(argb->pixels)[size_t(y) * (argb->pitch / 4) + x] | 0xff000000u;
    if (!write_png(path, argb->w, argb->h, px.data(), argb->w)) SDL_Log("No se pudo guardar %s", path.c_str());
    SDL_DestroySurface(argb);
}

}  // namespace

// --- Fénix API -------------------------------------------------------------------

void define_region(int n, int x, int y, int width, int height) {
    if (n < 1 || n > 31) return;
    g_regions[n] = {std::max(x, 0), std::max(y, 0), std::min(g_screen_w, x + width) - 1,
                    std::min(g_screen_h, y + height) - 1};
    render::mark_rect(x, y, width, height);
}

// Clears the background and draws the map centred on it: the screen's centre
// minus half the map, wherever its control point is.
void put_screen(int file, int graph) {
    Map& bg = background();
    bg.clear();  // put_screen(0, 0) draws the (now empty) background onto itself
    g_background_black = false;
    const Map* m = map(file, graph);
    if (!m) return;
    int x = bg.width() / 2, y = bg.height() / 2;
    if (m->has_control_point(0)) x += m->center().x - m->width() / 2, y += m->center().y - m->height() / 2;
    blit_map(canvas(bg), g_regions[0], *m, x, y, 0, 0, 100, 100);
    bg.mark_dirty();
}

void clear_screen() {
    if (g_background) g_background->clear();
    g_background_black = g_background_dirty = true;
}

void xput(int file, int graph, int x, int y, int angle, int size, int flags, int region_id) {
    const Map* m = map(file, graph);
    if (!m) return;
    Map& bg = background();
    g_background_black = false;
    blit_map(canvas(bg), g_regions[region_id < 0 || region_id > 31 ? 0 : region_id], *m, x, y, flags, angle, size,
             size);
    bg.mark_dirty();
}

// gr_draw_screen() into a new map, all of it (which also forgets the dirty
// zones marked for the next frame, as the original did).
int get_screen() {
    std::vector<uint32_t> shot;
    compose(shot, 1, 1);
    auto m = std::make_unique<Map>(g_screen_w, g_screen_h);
    for (size_t i = 0; i < shot.size(); ++i) {
        const uint32_t c = shot[i];
        // Black is colour 0 in 16-bit Fénix, so it turns transparent.
        m->pixels()[i] = to_fenix_pixel((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff, 255);
    }
    m->mark_dirty();
    m->analyzed();
    return graphics().add_map(std::move(m));
}

bool save_png(int file, int graph, std::string_view path) {
    const Map* m = target_map(file, graph);
    if (!m) return false;
    const auto u8 = resolve(path).u8string();
    return write_png(std::string(u8.begin(), u8.end()), m->width(), m->height(), m->pixels(), m->width());
}

void drawing_map(int file, int graph) {
    g_drawing_file = file, g_drawing_graph = graph;
    if (file == 0 && graph == 0) g_background_black = false;
}

void drawing_color(int color565) {
    g_drawing_color = true_color() ? static_cast<uint32_t>(color565) : rgb565_to_argb(color565);
}

void draw_fcircle(int x, int y, int radius) {
    Map* m = target_map(g_drawing_file, g_drawing_graph);
    if (!m) return;
    for (int dy = -radius; dy <= radius; ++dy) {
        const int dx = static_cast<int>(std::sqrt(double(radius) * radius - double(dy) * dy));
        for (int px = x - dx; px <= x + dx; ++px) m->set_pixel(px, y + dy, g_drawing_color);
    }
}

void draw_box(int x0, int y0, int x1, int y1) {
    Map* m = target_map(g_drawing_file, g_drawing_graph);
    if (!m) return;
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) m->set_pixel(x, y, g_drawing_color);
}

void map_block_copy(int file, int dst_graph, int dst_x, int dst_y, int src_graph, int x, int y, int w, int h,
                    int flags) {
    Map* dst = target_map(file, dst_graph);
    const Map* src = target_map(file, src_graph);
    if (!dst || !src || w <= 0 || h <= 0) return;
    // BennuGD's blitter has no way from a 32-bit graphic to another depth: it
    // copies nothing.
    if (true_color() && src->depth() == 32 && dst->depth() != 32) return;
    const bool copy_zero = flags & 128;
    const bool bennu32 = true_color() && src->depth() == 32;
    const blit::Ink32 ink = blit::ink32(flags);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const int sx = (flags & 1) ? x + w - 1 - i : x + i, sy = (flags & 2) ? y + h - 1 - j : y + j;
            const int dx = dst_x + i, dy = dst_y + j;
            if (sx < 0 || sy < 0 || sx >= src->width() || sy >= src->height()) continue;
            if (dx < 0 || dy < 0 || dx >= dst->width() || dy >= dst->height()) continue;
            const uint32_t c = src->pixel(sx, sy);
            if (bennu32) dst->set_pixel(dx, dy, blit::mix32(ink, c, dst->pixel(dx, dy)));  // as gr_blit() does
            else if ((c >> 24) || copy_zero) dst->set_pixel(dx, dy, c);
        }
}

void start_scroll(int n, int file, int graph, int back_graph, int region_id, int flags) {
    render::object_list_dirty();
    if (n < 0 || n >= static_cast<int>(g_scrolls.size())) return;
    g_scrolls[n] = {true, file, graph, back_graph, region_id, flags};
    scroll[n].x0 = scroll[n].y0 = 0;
}

void stop_scroll(int n) {
    render::object_list_dirty();
    if (n >= 0 && n < static_cast<int>(g_scrolls.size())) g_scrolls[n].active = false;
}

// --- Renderer --------------------------------------------------------------------

namespace render {

bool init(const char* title, int width, int height, bool fullscreen) {
    g_screen_w = width, g_screen_h = height;
    reset_regions();
    reset_screen();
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
    if (g_frame_tex) SDL_DestroyTexture(g_frame_tex);
    if (g_renderer) SDL_DestroyRenderer(g_renderer);
    if (g_window) SDL_DestroyWindow(g_window);
    g_frame_tex = nullptr, g_renderer = nullptr, g_window = nullptr;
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

// --- FADE() --------------------------------------------------------------------------------
// Fénix's gr_fade_init()/gr_fade_step(): over 64 steps the colours go to a
// percentage (0 black, 100 as they are, 200 white), applied to the screen
// already drawn, and only while the fade goes on (gr_fade16()). PiX Pang 2.0
// does not use it; the 2003 demos do.

struct Fade {
    bool on = false;
    int inc = 0, step = 64;
    int from[3] = {100, 100, 100}, to[3] = {100, 100, 100}, pos[3] = {100, 100, 100};
} g_fade;

uint32_t faded(uint32_t p, const uint16_t* rt, const uint16_t* gt, const uint16_t* bt) {
    if (colors16()) {
        const int v = argb_to_565(p | 0xff000000u);
        const int c = rt[(v & 0xf800) >> 11] | gt[(v & 0x07e0) >> 6] | bt[v & 0x1f];
        return c ? rgb565_to_argb(c) : 0xff000000u;
    }
    const auto ch = [](uint32_t c, int pct) {
        return static_cast<uint32_t>(pct <= 100 ? int(c) * pct / 100 : int(c) + (255 - int(c)) * (pct - 100) / 100);
    };
    return 0xff000000u | ch((p >> 16) & 0xff, g_fade.pos[0]) << 16 | ch((p >> 8) & 0xff, g_fade.pos[1]) << 8 |
           ch(p & 0xff, g_fade.pos[2]);
}

void fade_step() {
    Fade& f = g_fade;
    f.step += f.inc;
    if (f.step < 0) f.step = 0, f.on = false;
    if (f.step >= 64) f.step = 64, f.on = false;
    for (int k = 0; k < 3; ++k) f.pos[k] = (f.to[k] * f.step + f.from[k] * (64 - f.step)) / 64;
    if ((f.step + f.inc < 0 || f.step + f.inc > 64) && f.pos[0] == 100 && f.pos[1] == 100 && f.pos[2] == 100)
        f.on = false;
    // The 16-bit tables: 32 levels per component (green loses its lowest bit).
    uint16_t rt[32], gt[32], bt[32];
    for (int x = 0; x < 32; ++x) {
        const int c = 8 * x + 7;
        const auto level = [c](int pct) { return pct <= 100 ? c * pct / 100 : c + (255 - c) * (pct - 100) / 100; };
        rt[x] = static_cast<uint16_t>((level(f.pos[0]) >> 3) << 11);
        gt[x] = static_cast<uint16_t>((level(f.pos[1]) >> 2) << 5);
        bt[x] = static_cast<uint16_t>(level(f.pos[2]) >> 3);
    }
    for (uint32_t& p : g_frame) p = faded(p, rt, gt, bt);
}

void draw_frame() {
    // A view of the game mirrored for the online guest is drawn whole, and so
    // is the first frame in a new look or after leaving that view.
    static bool was_mirrored = false;
    const bool mirrored = g_mirror.active && g_mirror.active();
    if (mirrored != was_mirrored) was_mirrored = mirrored, g_background_dirty = true;
    if (g_look != colors16_generation()) g_look = colors16_generation(), g_background_dirty = true;
    compose(g_frame, mirrored ? 1 : restore_type, mirrored ? 1 : dump_type);
    if (g_fade.on) fade_step();
    if (!g_screenshot_path.empty()) {
        save_screenshot(g_screenshot_path);
        g_screenshot_path.clear();
    }
    show_frame();
    if (g_overlay) g_overlay();
    SDL_RenderPresent(g_renderer);
}

void set_overlay(void (*draw)()) { g_overlay = draw; }

void set_mirror(Mirror m) { g_mirror = m; }
const Mirror& mirror() { return g_mirror; }

void reset() {
    g_fade = {};
    reset_regions();
    reset_screen();
    g_scrolls = {};
    for (ScrollInfo& s : scroll) s = ScrollInfo{};
    g_background.reset();
    g_drawing_file = g_drawing_graph = 0;
    g_drawing_color = 0xffffffffu;
    g_objects.clear();
    g_object_count = 0;
    g_list_dirty = true, g_list_unsorted = false;
    g_last_object_id = 0;
}

void request_screenshot(std::string path) { g_screenshot_path = std::move(path); }

void object_list_dirty() { g_list_dirty = true; }
void object_list_unsorted() { g_list_unsorted = true; }

int new_object() {
    g_list_dirty = true;
    return ++g_last_object_id;
}

void mark_rect(int x, int y, int width, int height) {
    mark_box(x, y, static_cast<long long>(x) + width - 1, static_cast<long long>(y) + height - 1);
}
void mark_process(const Process& p) { mark_box(p); }
void update_process_box(Process& p) { update_box(p); }

}  // namespace render

void fade(int r, int g, int b, int speed) {
    render::Fade& f = render::g_fade;
    f.inc = speed;
    f.step = 0;
    f.on = true;
    std::copy(f.pos, f.pos + 3, f.from);
    f.to[0] = r, f.to[1] = g, f.to[2] = b;
}

bool fading() { return render::g_fade.on; }

}  // namespace fx
