#include "engine/text.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>

#include "engine/font.hpp"
#include "engine/graphics.hpp"
#include "engine/process.hpp"
#include "engine/render.hpp"

namespace fx {

namespace {

struct TextObject {
    int font = 0;
    int x = 0, y = 0;
    int align = 0;
    int z = 0;
    int object = 0;  // its id in Fénix's object list (render::new_object())
    uint32_t color = 0xffffffff;
    std::string fixed;
    std::function<std::string()> value;  // set for write_int()/write_string()
    int owner = 0;                       // process holding the variable, if any
    std::string last;                    // last value read through `value`
    std::string seen = "0";              // info_text()'s last_value (0 at first)

    std::string content() {
        if (!value) return fixed;
        if (!owner || scheduler().find_instance(owner)) last = value();
        return last;
    }
};

std::map<int, TextObject> g_texts;  // ordered by id = creation order
int g_next_id = 1;
uint32_t g_color = 0xffffffff;

int add(TextObject t) {
    t.color = g_color;
    t.z = text_z;
    t.object = render::new_object();
    const int id = g_next_id++;
    g_texts.emplace(id, std::move(t));
    return id;
}

// info_text()'s box (both corners included): the text placed like
// draw_text() does, but only as tall as its own glyphs. False without a font.
bool text_box(const TextObject& t, const std::string& s, int& x0, int& y0, int& x1, int& y1) {
    const Font* f = fonts().get(t.font);
    if (!f) return false;
    const int w = f->text_width(s);
    int x = t.x, y = t.y;
    align_text(t.align, w, f->max_height(), x, y);
    x0 = x, y0 = y, x1 = x + w - 1, y1 = y + f->text_height(s) - 1;
    return true;
}

// gr_destroy_object(): what was under the text is drawn again.
void forget(TextObject& t) {
    int x0, y0, x1, y1;
    if (text_box(t, t.content(), x0, y0, x1, y1)) render::mark_rect(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}

}  // namespace

// Fénix's draw_text(): centring uses width/2, right alignment width-1, and the
// vertical offset comes from the font's tallest glyph, not from this text.
void align_text(int align, int width, int max_height, int& x, int& y) {
    if (align < 0 || align > 8) return;
    switch (align % 3) {
        case 1: x -= width / 2; break;
        case 2: x -= width - 1; break;
        default: break;
    }
    switch (align / 3) {
        case 1: y -= max_height / 2; break;
        case 2: y -= max_height - 1; break;
        default: break;
    }
}

int write(int font, int x, int y, int align, std::string_view text) {
    TextObject t;
    t.font = font, t.x = x, t.y = y, t.align = align, t.fixed = std::string(text);
    return add(std::move(t));
}

int write_value(int font, int x, int y, int align, std::function<std::string()> value, int owner) {
    TextObject t;
    t.font = font, t.x = x, t.y = y, t.align = align, t.value = std::move(value), t.owner = owner;
    return add(std::move(t));
}

int write_string(int font, int x, int y, int align, const std::string* var) {
    return write_value(font, x, y, align, [var] { return *var; });
}

int write_float(int font, int x, int y, int align, const float* var) {
    return write_value(font, x, y, align, [var] {
        char buf[64];
        std::snprintf(buf, sizeof buf, "%f", *var);
        return std::string(buf);
    });
}

void delete_text(int id) {
    if (id == all_text) {
        if (!g_texts.empty()) render::object_list_dirty();
        for (auto& [n, t] : g_texts) forget(t);
        g_texts.clear();
        g_next_id = 1;
        return;
    }
    if (auto it = g_texts.find(id); it != g_texts.end()) {
        render::object_list_dirty();
        forget(it->second);
        g_texts.erase(it);
    }
    if (id == g_next_id - 1) g_next_id = g_texts.empty() ? 1 : g_texts.rbegin()->first + 1;
}

void move_text(int id, int x, int y) {
    auto it = g_texts.find(id);
    if (it != g_texts.end()) it->second.x = x, it->second.y = y;
}

void set_text_color(int color565) { g_color = rgb565_to_argb(color565) | 0xff000000u; }

int text_width(int font, std::string_view text) {
    const Font* f = fonts().get(font);
    return f ? f->text_width(text) : 0;
}

int text_height(int font, std::string_view text) {
    const Font* f = fonts().get(font);
    return f ? f->text_height(text) : 0;
}

int write_in_map(int font, std::string_view text, int align) {
    const Font* f = fonts().get(font);
    if (!f) return 0;
    const int w = std::max(1, f->text_width(text)), h = std::max(1, f->text_height(text));
    // The text's highest glyph top goes to row 0.
    int top = 0;
    bool first = true;
    for (size_t i = 0; i < text.size();) {
        const int idx = f->glyph_index(next_code_point(text, i));
        const int yoff = idx >= 0 ? f->glyph(idx).yoffset : 0;
        top = first ? yoff : std::min(top, yoff);
        first = false;
    }
    auto m = std::make_unique<Map>(w, h);
    f->draw_to(m->pixels(), w, w, h, text, 0, -top, g_color);
    m->mark_dirty();
    const int cx = align % 3 == 1 ? w / 2 : align % 3 == 2 ? w - 1 : 0;
    const int cy = align / 3 == 1 ? h / 2 : align / 3 == 2 ? h - 1 : 0;
    m->set_control_point(0, {cx, cy});
    return graphics().add_map(std::move(m));
}

namespace text {

std::vector<Entry> list() {
    std::vector<Entry> out;
    out.reserve(g_texts.size());
    for (const auto& [id, t] : g_texts) out.push_back({id, t.z, t.object});
    return out;
}

void draw(int id, uint32_t* pixels, int pitch, int x0, int y0, int x1, int y1) {
    auto it = g_texts.find(id);
    if (it == g_texts.end()) return;
    TextObject& t = it->second;
    Font* f = fonts().get(t.font);
    if (!f) return;
    const std::string s = t.content();
    int x = t.x, y = t.y, align = t.align;
    if (const render::Mirror& m = render::mirror(); m.text && m.text(t.x, t.y, t.align)) {
        x = 2 * m.axis - x;
        if (align >= 0 && align <= 8 && align % 3 != 1) align += align % 3 == 0 ? 2 : -2;  // left <-> right
    }
    align_text(align, f->text_width(s), f->max_height(), x, y);
    f->draw_to(pixels + static_cast<size_t>(y0) * pitch + x0, pitch, x1 - x0 + 1, y1 - y0 + 1, s, x - x0, y - y0,
               t.color);
}

bool info(int id, int& x0, int& y0, int& x1, int& y1) {
    auto it = g_texts.find(id);
    if (it == g_texts.end()) return false;
    TextObject& t = it->second;
    const std::string s = t.content();
    int nx0, ny0, nx1, ny1;
    if (!text_box(t, s, nx0, ny0, nx1, ny1)) return false;
    const bool moved = nx0 != x0 || ny0 != y0 || nx1 != x1 || ny1 != y1;
    x0 = nx0, y0 = ny0, x1 = nx1, y1 = ny1;
    if (moved) return true;
    if (!t.value || s == t.seen) return false;
    t.seen = s;
    return true;
}

}  // namespace text
namespace text {
void reset() {
    g_texts.clear();
    g_next_id = 1;
    g_color = 0xffffffff;
    text_z = -256;
}
}  // namespace text

}  // namespace fx
