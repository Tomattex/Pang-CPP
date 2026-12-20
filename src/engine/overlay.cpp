#include "engine/overlay.hpp"

#include <SDL3/SDL.h>

#include <memory>

#include "stb_image.h"

#include "engine/files.hpp"
#include "engine/font.hpp"
#include "engine/graphics.hpp"
#include "engine/render.hpp"

namespace fx::overlay {

namespace {

constexpr uint64_t kNoticeMs = 6000;  // how long a notice stays

Look g_look;
std::vector<void (*)()> g_layers;
std::unique_ptr<Font> g_font, g_small;
std::unique_ptr<Map> g_background;
std::string g_notice;
uint64_t g_notice_until = 0;

void load() {
    if (g_font) return;
    if (!g_look.font.empty()) {
        uint32_t palette[256];
        const bool has_palette = [&] {
            if (g_look.palette_font.empty()) return false;
            auto pal = read_maybe_gzip(resolve(g_look.palette_font));
            return pal && Font::read_palette(*pal, palette);
        }();
        if (auto data = read_maybe_gzip(resolve(g_look.font))) g_font = Font::load_fnt(*data, has_palette ? palette : nullptr);
    }
    if (!g_font) g_font = Font::system();
    if (!g_look.background.empty()) {
        if (auto data = read_file(resolve(g_look.background))) {
            int w = 0, h = 0, comp = 0;
            if (stbi_uc* px = stbi_load_from_memory(data->data(), static_cast<int>(data->size()), &w, &h, &comp, 4)) {
                g_background = std::make_unique<Map>(w, h);
                for (size_t i = 0, n = size_t(w) * h; i < n; ++i)
                    g_background->pixels()[i] = image_to_fenix_pixel(px[i * 4], px[i * 4 + 1], px[i * 4 + 2], px[i * 4 + 3]);
                g_background->mark_dirty();
                stbi_image_free(px);
            }
        }
    }
}

Font& small() {
    if (!g_small) g_small = Font::system();
    return *g_small;
}

// Small text with a dark outline, so it reads over anything.
void outlined(const std::string& text, float x, float y, uint32_t color) {
    SDL_Renderer* r = render::renderer();
    SDL_SetRenderClipRect(r, nullptr);
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (dx || dy) small().draw(r, text, x + dx, y + dy, 0xff000000u);
    small().draw(r, text, x, y, color);
}

void draw() {
    for (void (*layer)() : g_layers) layer();
    const uint64_t now = SDL_GetTicks();
    if (!g_notice.empty() && now < g_notice_until) {
        const uint64_t left = g_notice_until - now;
        band(g_notice, left < 1000 ? left / 1000.0f : 1.0f);
    }
}

}  // namespace

void set_look(Look look) {
    g_look = std::move(look);
    g_font.reset();
    g_background.reset();
    render::set_overlay(draw);
}

void add_layer(void (*layer)()) {
    g_layers.push_back(layer);
    render::set_overlay(draw);
}

void lines(const std::vector<std::string>& text, int y) {
    load();
    SDL_Renderer* r = render::renderer();
    SDL_SetRenderClipRect(r, nullptr);
    for (const std::string& line : text) {
        if (!line.empty()) {
            const int w = g_font->text_width(line);
            g_font->draw(r, line, float(render::width() / 2 - w / 2), float(y), 0xffffffffu);
        }
        y += 36;
    }
}

void panel(const std::vector<std::string>& text, int y) {
    SDL_Renderer* r = render::renderer();
    SDL_SetRenderClipRect(r, nullptr);
    const SDL_FRect area{0, float(y - 8), float(render::width()), float(36 * text.size() + 16)};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 190);
    SDL_RenderFillRect(r, &area);
    lines(text, y);
}

void band(const std::string& text, float opacity) {
    load();
    SDL_Renderer* r = render::renderer();
    SDL_SetRenderClipRect(r, nullptr);
    const int w = g_font->text_width(text);
    const SDL_FRect area{0, 8, float(render::width()), 48};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, static_cast<Uint8>(170 * opacity));
    SDL_RenderFillRect(r, &area);
    g_font->draw(r, text, float(render::width() / 2 - w / 2), 14, (static_cast<uint32_t>(255 * opacity) << 24) | 0xffffff);
}

void corner(const std::string& text, uint32_t color) {
    outlined(text, float(render::width() - 6 - small().text_width(text)), 5, color);
}

void corner_left(const std::string& text, uint32_t color) { outlined(text, 6, 5, color); }

void image(Map& map, int x, int y, int scale) {
    SDL_Renderer* r = render::renderer();
    SDL_Texture* tex = map.texture(r);
    if (!tex) return;
    SDL_SetRenderClipRect(r, nullptr);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    const SDL_FRect dst{float(x), float(y), float(map.width() * scale), float(map.height() * scale)};
    SDL_RenderTexture(r, tex, nullptr, &dst);
}

void page(const std::vector<std::string>& text) {
    load();
    SDL_Renderer* r = render::renderer();
    SDL_SetRenderClipRect(r, nullptr);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    if (SDL_Texture* tex = g_background ? g_background->texture(r) : nullptr) {
        const float w = float(g_background->width()), h = float(g_background->height());
        const SDL_FRect dst{(render::width() - w) / 2, (render::height() - h) / 2, w, h};
        SDL_SetTextureAlphaMod(tex, 60);
        SDL_RenderTexture(r, tex, nullptr, &dst);
        SDL_SetTextureAlphaMod(tex, 255);
    }
    lines(text, 260 - static_cast<int>(text.size()) * 18);
    SDL_RenderPresent(r);
}

void notice(const std::string& text) {
    g_notice = text;
    g_notice_until = SDL_GetTicks() + kNoticeMs;
}

}  // namespace fx::overlay
