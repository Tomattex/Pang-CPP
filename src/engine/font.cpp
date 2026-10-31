#include "engine/font.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>

#include "engine/files.hpp"
#include "engine/graphics.hpp"

namespace fx {

namespace {

// Unicode values of CP850 bytes 0x80..0xFF.
constexpr char16_t kCp850High[128] = {
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC,
    0x00C4, 0x00C5, 0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00F8,
    0x00A3, 0x00D8, 0x00D7, 0x0192, 0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x00AE,
    0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB, 0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x00C1, 0x00C2, 0x00C0,
    0x00A9, 0x2563, 0x2551, 0x2557, 0x255D, 0x00A2, 0x00A5, 0x2510, 0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C,
    0x00E3, 0x00C3, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x00A4, 0x00F0, 0x00D0, 0x00CA, 0x00CB,
    0x00C8, 0x0131, 0x00CD, 0x00CE, 0x00CF, 0x2518, 0x250C, 0x2588, 0x2584, 0x00A6, 0x00CC, 0x2580, 0x00D3, 0x00DF,
    0x00D4, 0x00D2, 0x00F5, 0x00D5, 0x00B5, 0x00FE, 0x00DE, 0x00DA, 0x00DB, 0x00D9, 0x00FD, 0x00DD, 0x00AF, 0x00B4,
    0x00AD, 0x00B1, 0x2017, 0x00BE, 0x00B6, 0x00A7, 0x00F7, 0x00B8, 0x00B0, 0x00A8, 0x00B7, 0x00B9, 0x00B3, 0x00B2,
    0x25A0, 0x00A0,
};

int to_cp850(char32_t cp) {
    if (cp < 0x80) return static_cast<int>(cp);
    for (int i = 0; i < 128; ++i)
        if (kCp850High[i] == cp) return 0x80 + i;
    return -1;
}

int32_t rd32(const uint8_t* p) {
    int32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

}  // namespace

char32_t next_code_point(std::string_view s, size_t& i) {
    const auto byte = [&](size_t k) { return static_cast<unsigned char>(s[k]); };
    const unsigned char c = byte(i++);
    if (c < 0x80) return c;
    int extra = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : -1;
    if (extra < 0 || i + extra > s.size()) return 0xfffd;
    char32_t cp = c & (0x3f >> extra);
    for (int k = 0; k < extra; ++k) {
        const unsigned char cc = byte(i);
        if ((cc & 0xc0) != 0x80) return 0xfffd;
        cp = (cp << 6) | (cc & 0x3f);
        ++i;
    }
    return cp;
}

// --- Font ------------------------------------------------------------------------

Font::~Font() {
    if (atlas_tex_) SDL_DestroyTexture(atlas_tex_);
}

namespace {
constexpr uint8_t kSystemFont[256 * 8] = {
#include "engine/sysfont.inc"
};
}  // namespace

// Fénix builds font 0 with gr_font_newfrombitmap(): every glyph is moved left
// to drop its empty columns and advances one pixel past its rightmost one.
std::unique_ptr<Font> Font::system() {
    std::unique_ptr<Font> f(new Font());
    f->system_ = true;
    f->charset_ = Charset::Cp850;
    f->atlas_w_ = 16 * kSystemCharSize;
    f->atlas_h_ = 16 * kSystemCharSize;
    f->atlas_px_.assign(size_t(f->atlas_w_) * f->atlas_h_, kTransparent);
    for (int i = 0; i < 256; ++i) {
        const uint8_t* rows = kSystemFont + i * 8;
        int first = 8, last = -1;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                if (rows[y] & (0x80 >> x)) first = std::min(first, x), last = std::max(last, x);
        Glyph& g = f->glyphs_[i];
        g.atlas_x = (i % 16) * kSystemCharSize;
        g.atlas_y = (i / 16) * kSystemCharSize;
        if (last < 0) {
            g.xadvance = i == ' ' ? 5 : 1;
            continue;
        }
        g.width = last - first + 1;
        g.height = 8;
        g.xadvance = g.width + 1;
        for (int y = 0; y < 8; ++y)
            for (int x = first; x <= last; ++x)
                if (rows[y] & (0x80 >> x))
                    f->atlas_px_[size_t(g.atlas_y + y) * f->atlas_w_ + g.atlas_x + (x - first)] = 0xffffffffu;
    }
    return f;
}

bool Font::read_palette(const std::vector<uint8_t>& data, uint32_t out[256]) {
    static constexpr size_t kHeader = 8;
    if (data.size() < kHeader + 768 || std::memcmp(data.data(), "fnt\x1a\x0d\x0a", 6) != 0) return false;
    for (int i = 0; i < 256; ++i) {
        const uint8_t* p = data.data() + kHeader + i * 3;
        out[i] = i == 0 ? kTransparent
                        : to_fenix_pixel(uint8_t(p[0] << 2), uint8_t(p[1] << 2), uint8_t(p[2] << 2), 255);
    }
    return true;
}

std::unique_ptr<Font> Font::load_fnt(const std::vector<uint8_t>& data, const uint32_t* forced_palette) {
    static constexpr size_t kHeader = 8, kPalette = 768, kGamma = 576;
    static constexpr size_t kTable = kHeader + kPalette + kGamma + 4;
    if (data.size() < kTable + 256 * 16 || std::memcmp(data.data(), "fnt\x1a\x0d\x0a", 6) != 0) return nullptr;

    uint32_t palette[256];
    read_palette(data, palette);
    if (forced_palette) std::copy(forced_palette, forced_palette + 256, palette);

    std::unique_ptr<Font> f(new Font());
    // PiX Pang's fonts have their accented glyphs at ISO-8859-1 positions
    // (checked visually with fxview), not at the DOS CP850 ones.
    f->charset_ = Charset::Iso8859_1;

    // Pack glyphs on a 16x16 grid.
    int cell_w = 1, cell_h = 1;
    struct Raw {
        int w, h, yoff, offset;
    } raw[256];
    for (int i = 0; i < 256; ++i) {
        const uint8_t* e = data.data() + kTable + i * 16;
        raw[i] = {rd32(e), rd32(e + 4), rd32(e + 8), rd32(e + 12)};
        const bool ok = raw[i].w > 0 && raw[i].h > 0 && raw[i].offset > 0 &&
                        size_t(raw[i].offset) + size_t(raw[i].w) * raw[i].h <= data.size();
        if (!ok) raw[i].w = raw[i].h = 0;
        cell_w = std::max(cell_w, raw[i].w);
        cell_h = std::max(cell_h, raw[i].h);
    }
    f->atlas_w_ = cell_w * 16;
    f->atlas_h_ = cell_h * 16;
    f->atlas_px_.assign(size_t(f->atlas_w_) * f->atlas_h_, kTransparent);

    for (int i = 0; i < 256; ++i) {
        Glyph& g = f->glyphs_[i];
        g.width = raw[i].w;
        g.height = raw[i].h;
        g.yoffset = raw[i].yoff;
        g.xadvance = raw[i].w;
        g.atlas_x = (i % 16) * cell_w;
        g.atlas_y = (i / 16) * cell_h;
        if (!g.present()) continue;
        const uint8_t* src = data.data() + raw[i].offset;
        for (int y = 0; y < g.height; ++y)
            for (int x = 0; x < g.width; ++x)
                f->atlas_px_[size_t(g.atlas_y + y) * f->atlas_w_ + g.atlas_x + x] = palette[src[y * g.width + x]];
    }
    // The space has no bitmap in DIV fonts (Fénix 0.84 gives it 4 pixels).
    if (f->glyphs_[' '].xadvance == 0) f->glyphs_[' '].xadvance = 4;
    return f;
}

int Font::glyph_index(char32_t cp) const {
    const int idx = charset_ == Charset::Cp850 ? to_cp850(cp) : (cp < 256 ? static_cast<int>(cp) : -1);
    return idx >= 0 && idx < 256 ? idx : -1;
}

int Font::text_width(std::string_view utf8) const {
    int w = 0;
    for (size_t i = 0; i < utf8.size();) {
        const int idx = glyph_index(next_code_point(utf8, i));
        if (idx >= 0) w += glyphs_[idx].xadvance;
    }
    return w;
}

// Lowest glyph bottom minus highest glyph top; a missing glyph counts as top 0.
int Font::text_height(std::string_view utf8) const {
    int bottom = 0, top = 0;
    bool any = false;
    for (size_t i = 0; i < utf8.size();) {
        const int idx = glyph_index(next_code_point(utf8, i));
        const Glyph* g = idx >= 0 ? &glyphs_[idx] : nullptr;
        const int yoff = g ? g->yoffset : 0;
        top = any ? std::min(top, yoff) : yoff;
        any = true;
        if (g && g->present()) bottom = std::max(bottom, g->yoffset + g->height);
    }
    return any ? bottom - top : 0;
}

int Font::max_height() const {
    int h = 0;
    for (const Glyph& g : glyphs_)
        if (g.present()) h = std::max(h, g.yoffset + g.height);
    return h;
}

SDL_Texture* Font::atlas(SDL_Renderer* renderer) {
    if (!atlas_tex_ && !atlas_px_.empty()) {
        atlas_tex_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, atlas_w_, atlas_h_);
        if (atlas_tex_) {
            SDL_SetTextureBlendMode(atlas_tex_, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(atlas_tex_, SDL_SCALEMODE_NEAREST);
        }
    }
    if (atlas_tex_ && atlas_look_ != colors16_generation()) {
        upload_pixels(atlas_tex_, atlas_px_.data(), atlas_w_, atlas_h_);
        atlas_look_ = colors16_generation();
    }
    return atlas_tex_;
}

void Font::draw(SDL_Renderer* renderer, std::string_view utf8, float x, float y, uint32_t color) {
    SDL_Texture* tex = atlas(renderer);
    if (!tex) return;
    // set_text_color() only tints the 1-bit system font.
    if (system_) SDL_SetTextureColorMod(tex, (color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff);
    float pen = x;
    for (size_t i = 0; i < utf8.size();) {
        const int idx = glyph_index(next_code_point(utf8, i));
        if (idx < 0) continue;
        const Glyph& g = glyphs_[idx];
        if (g.present()) {
            const SDL_FRect src{float(g.atlas_x), float(g.atlas_y), float(g.width), float(g.height)};
            const SDL_FRect dst{pen, y + g.yoffset, float(g.width), float(g.height)};
            SDL_RenderTexture(renderer, tex, &src, &dst);
        }
        pen += g.xadvance;
    }
}

void Font::draw_to(uint32_t* pixels, int pitch_px, int width, int height, std::string_view utf8, int x, int y,
                   uint32_t color) const {
    int pen = x;
    for (size_t i = 0; i < utf8.size();) {
        const int idx = glyph_index(next_code_point(utf8, i));
        if (idx < 0) continue;
        const Glyph& g = glyphs_[idx];
        for (int gy = 0; gy < g.height; ++gy) {
            const int dy = y + g.yoffset + gy;
            if (dy < 0 || dy >= height) continue;
            for (int gx = 0; gx < g.width; ++gx) {
                const int dx = pen + gx;
                uint32_t c = atlas_px_[size_t(g.atlas_y + gy) * atlas_w_ + g.atlas_x + gx];
                if (system_ && (c >> 24)) c = color;
                if (dx >= 0 && dx < width && (c >> 24)) pixels[size_t(dy) * pitch_px + dx] = c;
            }
        }
        pen += g.xadvance;
    }
}

// --- Fonts -----------------------------------------------------------------------

Fonts& fonts() {
    static Fonts f;
    return f;
}

Fonts::Fonts() { fonts_.push_back(Font::system()); }

Font* Fonts::get(int id) const {
    if (id < 0 || id >= static_cast<int>(fonts_.size())) return nullptr;
    return fonts_[id].get();
}

int Fonts::load(std::string_view fenix_path) {
    const auto path = resolve(fenix_path);
    auto data = read_maybe_gzip(path);
    // Only the first palette loaded counts. PiX Pang's FPGs are 16-bit and carry
    // none, so the first font's palette colours every other font.
    if (data && !has_palette_) has_palette_ = Font::read_palette(*data, palette_);
    auto font = data ? Font::load_fnt(*data, has_palette_ ? palette_ : nullptr) : nullptr;
    if (!font) {
        SDL_Log("load_fnt: no se pudo cargar %s", path.string().c_str());
        return -1;
    }
    auto slot = std::find(fonts_.begin() + 1, fonts_.end(), nullptr);
    if (slot != fonts_.end()) {
        *slot = std::move(font);
        return static_cast<int>(slot - fonts_.begin());
    }
    fonts_.push_back(std::move(font));
    return static_cast<int>(fonts_.size()) - 1;
}

void Fonts::unload(int id) {
    if (id > 0 && id < static_cast<int>(fonts_.size())) fonts_[id].reset();
}

void Fonts::release_textures() {
    fonts_.clear();
    fonts_.push_back(Font::system());
}

void Fonts::reset() {
    release_textures();
    has_palette_ = false;
}

int load_fnt(std::string_view path) { return fonts().load(path); }
void unload_fnt(int id) { fonts().unload(id); }

}  // namespace fx
