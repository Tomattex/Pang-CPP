#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace fx {

inline int text_z = -256;  // z given to texts written from now on (Fénix global)
inline constexpr int all_text = 0;

// write(): static text. Returns the text id.
int write(int font, int x, int y, int align, std::string_view text);

// write_int()/write_string(): the text follows the variable while it lives.
// `owner` is the process holding the variable when it is one of its privates:
// once that process is gone the text keeps showing the last value instead of
// reading freed memory.
int write_value(int font, int x, int y, int align, std::function<std::string()> value, int owner = 0);

template <class T>
int write_int(int font, int x, int y, int align, const T* var, int owner = 0) {
    return write_value(font, x, y, align, [var] { return std::to_string(static_cast<long long>(*var)); }, owner);
}
int write_string(int font, int x, int y, int align, const std::string* var);
int write_float(int font, int x, int y, int align, const float* var);

void delete_text(int id);  // all_text (0) deletes every text
void move_text(int id, int x, int y);
void set_text_color(int color565);

int text_width(int font, std::string_view text);
int text_height(int font, std::string_view text);

// Renders a text into a new map in the system library; returns its code.
int write_in_map(int font, std::string_view text, int align);

// Top-left corner of a text anchored at (x, y) with Fénix alignment 0..8, for a
// text `width` pixels wide in a font whose tallest glyph ends at `max_height`.
void align_text(int align, int width, int max_height, int& x, int& y);

namespace text {
void reset();  // no texts, ids and colour as at start-up
struct Entry {
    int id, z;
    int object;  // id in the draw list
};
// Every text, oldest first.
std::vector<Entry> list();
// Into an ARGB screen `pitch` pixels wide, clipped to (x0, y0)-(x1, y1) (both
// corners included, inside the screen).
void draw(int id, uint32_t* pixels, int pitch, int x0, int y0, int x1, int y1);
// info_text(): the box Fénix thinks the text covers (both corners included)
// in place of the one given, and whether it or the text's value changed since.
bool info(int id, int& x0, int& y0, int& x1, int& y1);
}  // namespace text

}  // namespace fx
