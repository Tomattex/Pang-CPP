#include "engine/graphics.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "engine/files.hpp"
#include "stb_image.h"

// engine/jpeg_decode.c
extern "C" unsigned char* fx_jpeg_decode(const unsigned char* data, size_t size, int* width, int* height);

namespace fx {
namespace {

// PNG/JPG bytes as 8-bit RGBA (std::free() it), null if unreadable. JPEGs go
// through the IJG's libjpeg 6b, as the original's did (jpeg_decode.c); the
// rest, and a JPEG that one does not take, through stb_image.
unsigned char* decode_rgba(const uint8_t* data, size_t size, int& w, int& h) {
    if (size > 2 && data[0] == 0xFF && data[1] == 0xD8)
        if (unsigned char* px = fx_jpeg_decode(data, size, &w, &h)) return px;
    int comp = 0;
    return stbi_load_from_memory(data, static_cast<int>(size), &w, &h, &comp, 4);
}

}  // namespace
}  // namespace fx

namespace fx {

namespace {
bool g_true_color = false;
}  // namespace

void set_true_color(bool on) { g_true_color = on; }
bool true_color() { return g_true_color; }

int rgb(int r, int g, int b) {
    return argb_to_565(0xff000000u | (uint32_t(r & 0xff) << 16) | (uint32_t(g & 0xff) << 8) | uint32_t(b & 0xff));
}

// --- Map -----------------------------------------------------------------------

Map::Map(int width, int height)
    : w_(std::max(width, 1)), h_(std::max(height, 1)), px_(static_cast<size_t>(w_) * h_, kTransparent) {}

Map::~Map() {
    if (tex_) SDL_DestroyTexture(tex_);
}

uint32_t Map::pixel(int x, int y) const {
    if (x < 0 || y < 0 || x >= w_ || y >= h_) return kTransparent;
    return px_[static_cast<size_t>(y) * w_ + x];
}

void Map::set_pixel(int x, int y, uint32_t argb) {
    if (x < 0 || y < 0 || x >= w_ || y >= h_) return;
    px_[static_cast<size_t>(y) * w_ + x] = argb;
    dirty_ = modified_ = true;
}

void Map::clear(uint32_t argb) {
    std::fill(px_.begin(), px_.end(), argb);
    dirty_ = modified_ = true;
}

void Map::blit(const Map& src, int x, int y) {
    const Point c = src.center();
    const int ox = x - c.x, oy = y - c.y;
    const int x0 = std::max(0, ox), y0 = std::max(0, oy);
    const int x1 = std::min(w_, ox + src.w_), y1 = std::min(h_, oy + src.h_);
    for (int dy = y0; dy < y1; ++dy) {
        const uint32_t* s = &src.px_[static_cast<size_t>(dy - oy) * src.w_ + (x0 - ox)];
        uint32_t* d = &px_[static_cast<size_t>(dy) * w_ + x0];
        for (int dx = x0; dx < x1; ++dx, ++s, ++d)
            if (*s >> 24) *d = *s;
    }
    dirty_ = modified_ = true;
    src.analyzed();
}

Point Map::control_point(int n) const {
    if (n >= 0 && n < static_cast<int>(cpoints_.size()) && cpoints_[n].x != -1 && cpoints_[n].y != -1)
        return cpoints_[n];
    if (n == 0) return {w_ / 2, h_ / 2};
    return {-1, -1};
}

bool Map::has_control_point(int n) const {
    return n >= 0 && n < static_cast<int>(cpoints_.size()) && cpoints_[n].x != -1 && cpoints_[n].y != -1;
}

void Map::set_control_point(int n, Point p) {
    if (n < 0) return;
    if (n >= static_cast<int>(cpoints_.size())) cpoints_.resize(n + 1, {-1, -1});
    cpoints_[n] = p;
}

SDL_Texture* Map::texture(SDL_Renderer* renderer) {
    if (!tex_) {
        tex_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w_, h_);
        if (!tex_) return nullptr;
        SDL_SetTextureBlendMode(tex_, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(tex_, SDL_SCALEMODE_NEAREST);
        dirty_ = true;
    }
    if (dirty_ || look_ != colors16_generation()) {
        upload_pixels(tex_, px_.data(), w_, h_);
        dirty_ = false;
        look_ = colors16_generation();
    }
    return tex_;
}

// --- The 16-bit look -----------------------------------------------------------

namespace {
bool g_colors16 = false;
uint32_t g_colors16_generation = 1;
}  // namespace

void set_colors16(bool on) {
    if (on == g_colors16) return;
    g_colors16 = on;
    ++g_colors16_generation;
}
bool colors16() { return g_colors16; }
uint32_t colors16_generation() { return g_colors16_generation; }

void upload_pixels(SDL_Texture* tex, const uint32_t* px, int w, int h) {
    if (!g_colors16) {
        SDL_UpdateTexture(tex, nullptr, px, w * 4);
        return;
    }
    std::vector<uint32_t> q(px, px + static_cast<size_t>(w) * h);
    for (uint32_t& p : q)
        if (p >> 24) p = (p & 0xff000000u) | (rgb565_to_argb(argb_to_565(p | 0xff000000u)) & 0xffffffu);
    SDL_UpdateTexture(tex, nullptr, q.data(), w * 4);
}

// --- Library -------------------------------------------------------------------

Map* Library::get(int code) const {
    auto it = maps_.find(code);
    return it == maps_.end() ? nullptr : it->second.get();
}

void Library::put(int code, std::unique_ptr<Map> map) { maps_[code] = std::move(map); }
void Library::remove(int code) { maps_.erase(code); }

std::vector<int> Library::codes() const {
    std::vector<int> out;
    out.reserve(maps_.size());
    for (const auto& [code, _] : maps_) out.push_back(code);
    return out;
}

// --- FPG loading -----------------------------------------------------------------

namespace {

class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& d) : d_(d) {}
    bool has(size_t n) const { return pos_ + n <= d_.size(); }
    size_t remaining() const { return d_.size() - pos_; }
    const uint8_t* take(size_t n) {
        const uint8_t* p = d_.data() + pos_;
        pos_ += n;
        return p;
    }
    int32_t i32() {
        int32_t v;
        std::memcpy(&v, take(4), 4);
        return v;
    }
    int16_t i16() {
        int16_t v;
        std::memcpy(&v, take(2), 2);
        return v;
    }

private:
    const std::vector<uint8_t>& d_;
    size_t pos_ = 0;
};

// DIV palettes are 6 bits per component.
std::vector<uint32_t> read_palette(Reader& r) {
    std::vector<uint32_t> pal(256);
    const uint8_t* p = r.take(768);
    for (int i = 0; i < 256; ++i) {
        const uint8_t c[3] = {static_cast<uint8_t>(p[i * 3] << 2), static_cast<uint8_t>(p[i * 3 + 1] << 2),
                              static_cast<uint8_t>(p[i * 3 + 2] << 2)};
        pal[i] = i == 0 ? kTransparent : 0xff000000u | (uint32_t(c[0]) << 16) | (uint32_t(c[1]) << 8) | c[2];
    }
    r.take(576);  // gamma table, unused
    return pal;
}

std::unique_ptr<Library> parse_fpg(const std::vector<uint8_t>& data) {
    static constexpr uint8_t kMagicTail[] = {0x1a, 0x0d, 0x0a, 0x00};
    if (data.size() < 8 || std::memcmp(data.data() + 3, kMagicTail, 4) != 0) return nullptr;

    const bool is32 = std::memcmp(data.data(), "f32", 3) == 0;  // BennuGD's
    const bool is16 = std::memcmp(data.data(), "f16", 3) == 0;
    const bool is8 = std::memcmp(data.data(), "fpg", 3) == 0;
    if (!is32 && !is16 && !is8) return nullptr;

    Reader r(data);
    r.take(8);
    std::vector<uint32_t> palette;
    if (is8) {
        if (!r.has(768 + 576)) return nullptr;
        palette = read_palette(r);
    }

    auto lib = std::make_unique<Library>();
    const int bpp = is32 ? 4 : is16 ? 2 : 1;
    while (r.has(64)) {
        const int code = r.i32();
        r.take(4 + 32 + 12);  // record size, description, file name
        const int w = r.i32(), h = r.i32(), ncp_raw = r.i32();
        const int ncp = ncp_raw & 0xfff;
        if (w <= 0 || h <= 0 || (ncp_raw & 0x1000) || !r.has(size_t(ncp) * 4 + size_t(w) * h * bpp)) return nullptr;

        auto m = std::make_unique<Map>(w, h);
        for (int i = 0; i < ncp; ++i) {
            const int px = r.i16(), py = r.i16();
            m->set_control_point(i, {px, py});
        }
        uint32_t* out = m->pixels();
        if (is32) {
            const uint8_t* src = r.take(size_t(w) * h * 4);
            for (size_t i = 0, n = size_t(w) * h; i < n; ++i)
                out[i] = src[i * 4] | src[i * 4 + 1] << 8 | src[i * 4 + 2] << 16 | uint32_t(src[i * 4 + 3]) << 24;
            m->set_depth(32);
        } else if (is16) {
            const uint8_t* src = r.take(size_t(w) * h * 2);
            for (size_t i = 0, n = size_t(w) * h; i < n; ++i) out[i] = rgb565_to_argb(src[i * 2] | (src[i * 2 + 1] << 8));
        } else {
            const uint8_t* src = r.take(size_t(w) * h);
            for (size_t i = 0, n = size_t(w) * h; i < n; ++i) out[i] = palette[src[i]];
        }
        m->mark_dirty();
        lib->put(code, std::move(m));
    }
    return lib;
}

}  // namespace

// --- Graphics --------------------------------------------------------------------

Graphics& graphics() {
    static Graphics g;
    return g;
}

namespace {
std::string path_key(const fs::path& p) {
    const auto u8 = p.lexically_normal().u8string();
    std::string k(u8.begin(), u8.end());
    for (char& c : k) c = static_cast<char>(c == '\\' ? '/' : SDL_tolower(c));
    return k;
}
}  // namespace

Library* Graphics::library(int file) const {
    if (file < 0 || file >= static_cast<int>(libs_.size())) return nullptr;
    return libs_[file].lib.get();
}

// Like Fénix's bitmap_get(): codes from 1000 up live in the system library
// whatever the file says (new_map(), load_png()... put them there); file 0 also
// looks there first. Otherwise the code is looked up in the FPG.
Map* Graphics::get(int file, int graph) const {
    if (graph <= 0) return nullptr;
    if (file == 0 || graph > 999)
        if (Map* m = system_.get(graph)) return m;
    const Library* lib = library(file);
    return lib ? lib->get(graph) : nullptr;
}

int Graphics::load_fpg(std::string_view fenix_path) {
    const auto path = resolve(fenix_path);
    const std::string key = path_key(path);
    for (size_t i = 0; i < libs_.size(); ++i)
        if (libs_[i].lib && libs_[i].path == key) {
            ++libs_[i].refs;
            return static_cast<int>(i);
        }
    auto data = read_maybe_gzip(path);
    if (!data) {
        SDL_Log("load_fpg: no se pudo leer %s", path.string().c_str());
        return -1;
    }
    auto lib = parse_fpg(*data);
    if (!lib) {
        SDL_Log("load_fpg: formato no valido en %s", path.string().c_str());
        return -1;
    }
    FpgSlot entry{std::move(lib), key, 1};
    auto slot = std::find_if(libs_.begin(), libs_.end(), [](const FpgSlot& f) { return !f.lib; });
    if (slot != libs_.end()) {
        *slot = std::move(entry);
        return static_cast<int>(slot - libs_.begin());
    }
    libs_.push_back(std::move(entry));
    return static_cast<int>(libs_.size()) - 1;
}

void Graphics::unload_fpg(int file) {
    if (!library(file)) return;
    if (--libs_[file].refs <= 0) libs_[file] = FpgSlot{};
}

int Graphics::add_map(std::unique_ptr<Map> map) {
    const int code = next_code_++;
    system_.put(code, std::move(map));
    return code;
}

int Graphics::load_image(std::string_view fenix_path) {
    const auto path = resolve(fenix_path);
    const std::string key = path_key(path);
    if (auto it = image_codes_.find(key); it != image_codes_.end() && system_.get(it->second)) return it->second;
    auto data = read_file(path);
    if (!data) {
        SDL_Log("load_image: no se pudo leer %s", path.string().c_str());
        return 0;
    }
    int w = 0, h = 0;
    unsigned char* px = decode_rgba(data->data(), data->size(), w, h);
    if (!px) {
        SDL_Log("load_image: %s: %s", path.string().c_str(), stbi_failure_reason());
        return 0;
    }
    auto m = std::make_unique<Map>(w, h);
    uint32_t* out = m->pixels();
    if (g_true_color) {
        // BennuGD keeps the pixels as they are (an opaque black is not 0).
        for (size_t i = 0, n = size_t(w) * h; i < n; ++i)
            out[i] = uint32_t(px[i * 4 + 3]) << 24 | px[i * 4] << 16 | px[i * 4 + 1] << 8 | px[i * 4 + 2];
        m->set_depth(32);
    } else {
        for (size_t i = 0, n = size_t(w) * h; i < n; ++i)
            out[i] = image_to_fenix_pixel(px[i * 4], px[i * 4 + 1], px[i * 4 + 2], px[i * 4 + 3]);
    }
    std::free(px);
    m->mark_dirty();
    const int code = add_map(std::move(m));
    image_codes_[key] = code;
    return code;
}

int Graphics::new_map(int width, int height) { return add_map(std::make_unique<Map>(width, height)); }

std::unique_ptr<Map> image_from_memory(const uint8_t* data, size_t size) {
    int w = 0, h = 0;
    unsigned char* px = decode_rgba(data, size, w, h);
    if (!px) return nullptr;
    auto m = std::make_unique<Map>(w, h);
    for (size_t i = 0, n = size_t(w) * h; i < n; ++i)
        m->pixels()[i] = image_to_fenix_pixel(px[i * 4], px[i * 4 + 1], px[i * 4 + 2], px[i * 4 + 3]);
    std::free(px);
    m->mark_dirty();
    return m;
}

// A loose MAP file (gr_read_map()): magic, size, code and name, the palette at
// 8 bits, then the control points and the pixels.
int Graphics::load_map(std::string_view fenix_path) {
    const auto path = resolve(fenix_path);
    auto data = read_maybe_gzip(path);
    if (!data || data->size() < 48) {
        SDL_Log("load_map: no se pudo leer %s", path.string().c_str());
        return 0;
    }
    const bool is16 = std::memcmp(data->data(), "m16\x1a\x0d\x0a", 7) == 0;
    const bool is8 = std::memcmp(data->data(), "map\x1a\x0d\x0a", 7) == 0;
    if (!is16 && !is8) {
        SDL_Log("load_map: formato no soportado en %s", path.string().c_str());
        return 0;
    }
    Reader r(*data);
    r.take(8);
    const int w = r.i16() & 0xffff, h = r.i16() & 0xffff;
    r.take(4 + 32);  // code, name
    std::vector<uint32_t> palette;
    if (is8) {
        if (!r.has(768 + 576)) return 0;
        palette = read_palette(r);
    }
    if (!r.has(2)) return 0;
    const int flags = r.i16() & 0xffff, ncp = flags & 0xfff;
    const int bpp = is16 ? 2 : 1;
    if (w <= 0 || h <= 0 || (flags & 0x1000) || !r.has(size_t(ncp) * 4 + size_t(w) * h * bpp)) return 0;
    auto m = std::make_unique<Map>(w, h);
    for (int i = 0; i < ncp; ++i) {
        const int px = r.i16(), py = r.i16();
        m->set_control_point(i, {px, py});
    }
    uint32_t* out = m->pixels();
    const uint8_t* src = r.take(size_t(w) * h * bpp);
    for (size_t i = 0, n = size_t(w) * h; i < n; ++i)
        out[i] = is16 ? rgb565_to_argb(src[i * 2] | (src[i * 2 + 1] << 8)) : palette[src[i]];
    m->mark_dirty();
    return add_map(std::move(m));
}

void Graphics::unload_map(int file, int graph) {
    if (graph > 999 && system_.get(graph)) {
        system_.remove(graph);
        std::erase_if(image_codes_, [graph](const auto& e) { return e.second == graph; });
    } else if (Library* lib = library(file)) {
        lib->remove(graph);
    }
}

void Graphics::release_textures() {
    libs_.clear();
    system_ = Library{};
    image_codes_.clear();
}

void Graphics::reset() {
    release_textures();
    next_code_ = 1000;
}

// --- Fénix API -------------------------------------------------------------------

Map* map(int file, int graph) { return graphics().get(file, graph); }
int load_fpg(std::string_view path) { return graphics().load_fpg(path); }
void unload_fpg(int file) { graphics().unload_fpg(file); }
int load_png(std::string_view path) { return graphics().load_image(path); }
int load_image(std::string_view path) { return graphics().load_image(path); }
int load_map(std::string_view path) { return graphics().load_map(path); }
int new_map(int width, int height, int depth) {
    const int code = graphics().new_map(width, height);
    if (Map* m = map(0, code)) m->set_depth(depth);
    return code;
}
void unload_map(int file, int graph) { graphics().unload_map(file, graph); }

int graphic_info(int file, int graph, int info) {
    const Map* m = map(file, graph);
    if (!m) return 0;
    switch (info) {
        case G_WIDE: return m->width();
        case G_HEIGHT: return m->height();
        case G_X_CENTER: return m->center().x;
        case G_Y_CENTER: return m->center().y;
        default: return 0;
    }
}

int map_get_pixel(int file, int graph, int x, int y) {
    const Map* m = map(file, graph);
    if (!m) return 0;
    if (g_true_color && m->depth() == 32) return static_cast<int>(m->pixel(x, y));
    return argb_to_565(m->pixel(x, y));
}

void map_put_pixel(int file, int graph, int x, int y, int color) {
    Map* m = map(file, graph);
    if (!m) return;
    m->set_pixel(x, y, g_true_color && m->depth() == 32 ? static_cast<uint32_t>(color) : rgb565_to_argb(color));
}

void map_put(int file, int dest_graph, int src_graph, int x, int y) {
    Map* dst = map(file, dest_graph);
    const Map* src = map(file, src_graph);
    if (dst && src) dst->blit(*src, x, y);
}

}  // namespace fx
