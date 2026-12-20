#include "engine/flags.hpp"

#include <iterator>
#include <map>
#include <memory>

#include "engine/graphics.hpp"

namespace fx::flags {

namespace {

#include "engine/banderas.inc"

// The names' order in banderas.inc.
constexpr const char* kLanguages[] = {"espanol", "english", "catala", "galego", "portuguese", "italiano", "france"};

const Country* find(const std::string& code) {
    for (const Country& c : kCountries)
        if (code == c.code) return &c;
    return nullptr;
}

}  // namespace

Map* get(const std::string& code) {
    static std::unique_ptr<Map> atlas = image_from_memory(kFlagAtlas, sizeof kFlagAtlas);
    static std::map<std::string, std::unique_ptr<Map>> flags;
    if (const auto it = flags.find(code); it != flags.end()) return it->second.get();
    std::unique_ptr<Map>& out = flags[code];
    const Country* c = find(code);
    if (!c || c->flag < 0 || !atlas) return nullptr;
    out = std::make_unique<Map>(c->flag_width, kFlagHeight);
    const int x0 = c->flag % kFlagColumns * kFlagWidth, y0 = c->flag / kFlagColumns * kFlagHeight;
    for (int y = 0; y < kFlagHeight; ++y)
        for (int x = 0; x < c->flag_width; ++x) out->set_pixel(x, y, atlas->pixel(x0 + x, y0 + y));
    out->mark_dirty();
    return out.get();
}

std::string name(const std::string& code, const std::string& lng) {
    const Country* c = find(code);
    if (!c) return {};
    for (size_t i = 0; i < std::size(kLanguages); ++i)
        if (lng == kLanguages[i]) return c->names[i];
    return c->names[1];  // english
}

}  // namespace fx::flags
