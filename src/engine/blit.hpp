#pragma once
// Fénix 0.84's software blitter (fxi/src/g_blit.c of 0.84b, which matches the
// 0.84 binary): gr_blit() draws a graphic as it is and gr_rotated_blit()
// rotated and/or scaled. Fénix drew the screen with them, and collision() too
// (it blits both graphics and looks for shared pixels), so the exact pixels they
// cover decide both what is seen and what touches what.
//
// gr_rotated_blit() is translated step by step, truncations and slips included.
// The original ran on the x87 FPU with 53-bit precision: each expression is
// worked out in double and rounded to float when stored in a float variable.
//
// Both report every destination pixel inside the clip with put(x, y, argb),
// transparent texels included (colour key and blending are the caller's).
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <limits>

#include "engine/graphics.hpp"
#include "engine/msvcrt_sort.hpp"
#include "engine/render.hpp"

namespace fx::blit {

static_assert(std::numeric_limits<double>::is_iec559, "the blitter relies on IEEE division by zero");

// Fénix's REGION: both corners included.
struct Region {
    int x = 0, y = 0, x2 = -1, y2 = -1;
    bool empty() const { return x2 < x || y2 < y; }
};

// region_union(), which despite its name intersects.
inline Region intersect(Region a, const Region& b) {
    a.x = std::max(a.x, b.x), a.y = std::max(a.y, b.y);
    a.x2 = std::min(a.x2, b.x2), a.y2 = std::min(a.y2, b.y2);
    return a;
}

namespace detail {

// C's (int) on an x87 value: truncation, and 0x80000000 (the "integer
// indefinite") when it does not fit.
inline int to_int(double v) {
    if (!(v > -2147483649.0 && v < 2147483648.0)) return INT_MIN;
    return static_cast<int>(v);
}

// 32-bit int arithmetic that wraps like the x86 registers did.
inline int wrap(long long v) { return static_cast<int>(static_cast<uint32_t>(v)); }

// The colour Fénix read at texel (col, row) when the rotated blitter stepped
// off the graphic. Its 16-bit bitmaps pad rows to 4 bytes (odd widths have one
// more column), so the offset lands on a neighbouring row or on padding, which
// is taken as transparent like anything outside the bitmap.
inline uint32_t stray_texel(const Map& m, int col, int row) {
    const int w = m.width(), pitch = w + (w & 1);
    const long long off = static_cast<long long>(row) * pitch + col;
    if (off < 0 || off >= static_cast<long long>(pitch) * m.height()) return kTransparent;
    const int c = static_cast<int>(off % pitch), r = static_cast<int>(off / pitch);
    return c < w ? m.pixels()[static_cast<size_t>(r) * w + c] : kTransparent;
}

}  // namespace detail

// Where control point 0 of `m` sits once mirrored: Fénix mirrors a defined
// point, while the default centre (w/2, h/2) stays put.
inline Point anchor(const Map& m, int flags) {
    if (!m.has_control_point(0)) return {m.width() / 2, m.height() / 2};
    Point c = m.center();
    if (flags & B_HMIRROR) c.x = m.width() - 1 - c.x;
    if (flags & B_VMIRROR) c.y = m.height() - 1 - c.y;
    return c;
}

struct Corner {
    float x, y;
};

// gr_calculate_corners(): where the corners of `m` land (top-left, top-right,
// bottom-left, bottom-right). Sizes from 101 to 249 are moved to 4n+2 "to
// prevent integer conversion errors", so zooms grow in steps of 4%.
inline std::array<Corner, 4> corners(const Map& m, int x, int y, int flags, int angle, int scalex, int scaley) {
    const double rad = angle * 3.14159265358979323846 / -180000.0;
    const float cos_a = static_cast<float>(std::cos(rad)), sin_a = static_cast<float>(std::sin(rad));
    const auto adjust = [](int s) { return s < 0 ? 0 : s > 100 && s < 250 ? ((s - 4) & ~3) + 6 : s; };
    const float sx = static_cast<float>(adjust(scalex) / 100.0), sy = static_cast<float>(adjust(scaley) / 100.0);
    const Point c = anchor(m, flags);
    const float cx = static_cast<float>(c.x), cy = static_cast<float>(c.y);
    const float lef = static_cast<float>(-double(cx) * sx), top = static_cast<float>(-double(cy) * sy);
    const float rig = static_cast<float>((double(m.width()) - cx) * sx - 1);
    const float bot = static_cast<float>((double(m.height()) - cy) * sy - 1);
    const auto at = [&](float u, float v) {
        return Corner{static_cast<float>(x + (double(cos_a) * u - double(sin_a) * v)),
                      static_cast<float>(y + (double(sin_a) * u + double(cos_a) * v))};
    };
    return {at(lef, top), at(rig, top), at(lef, bot), at(rig, bot)};
}

// gr_get_bbox(): the box around the corners, each one truncated towards zero.
inline Region bbox(const Map& m, int x, int y, int flags, int angle, int scalex, int scaley) {
    int x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN;
    for (const Corner& c : corners(m, x, y, flags, angle, scalex, scaley)) {
        if (double(x0) > c.x) x0 = detail::to_int(c.x);
        if (double(x1) < c.x) x1 = detail::to_int(c.x);
        if (double(y0) > c.y) y0 = detail::to_int(c.y);
        if (double(y1) < c.y) y1 = detail::to_int(c.y);
    }
    return {x0, y0, x1, y1};
}

// gr_blit(): `m` as it is, its (mirrored) control point 0 on (x, y), into a
// dst_w x dst_h destination.
template <class Put>
void plain(const Map& m, const Region& clip, int dst_w, int dst_h, int x, int y, int flags, Put&& put) {
    const Region lim = intersect(clip, {0, 0, dst_w - 1, dst_h - 1});
    const int w = m.width(), h = m.height();
    const Point c = anchor(m, flags);
    int px = x - c.x, py = y - c.y, cols = w, rows = h, s = 0, t = 0;
    if (py < lim.y) rows -= lim.y - py, t += lim.y - py, py = lim.y;
    if (py + rows - 1 > lim.y2) rows -= py + rows - 1 - lim.y2;
    if (px < lim.x) cols -= lim.x - px, s += lim.x - px, px = lim.x;
    if (px + cols > lim.x2) cols -= px + cols - 1 - lim.x2;
    if (flags & B_HMIRROR) s = w - 1 - s;
    if (flags & B_VMIRROR) t = h - 1 - t;
    const int ds = flags & B_HMIRROR ? -1 : 1, dt = flags & B_VMIRROR ? -1 : 1;
    if (cols <= 0) return;
    for (int i = 0; i < rows; ++i) {
        const uint32_t* row = m.pixels() + static_cast<size_t>(t + dt * i) * w;
        for (int j = 0; j < cols; ++j) put(px + j, py + i, row[s + ds * j]);
    }
}

// gr_rotated_blit(): `m` rotated (angle in thousandths of a degree,
// counter-clockwise) and scaled (percent) around its control point 0 on (x, y).
// The quad is walked one row at a time between its left and right edges, and
// each span steps through the texture in 16.16 fixed point.
template <class Put>
void rotated(const Map& m, const Region& clip, int dst_w, int dst_h, int x, int y, int flags, int angle, int scalex,
             int scaley, Put&& put) {
    using detail::to_int;
    using detail::wrap;
    if (scalex <= 0 || scaley <= 0) return;
    const std::array<Corner, 4> c = corners(m, x, y, flags, angle, scalex, scaley);
    const Region lim = intersect(clip, {0, 0, dst_w - 1, dst_h - 1});
    const int w = m.width(), h = m.height();

    // Texture coordinates sit half a texel inside the edges "to sidestep
    // precision errors" (the same half for both axes, from size_x).
    const float half = static_cast<float>(50.0 / scalex);
    const float far_s = static_cast<float>(double(w) - half), far_t = static_cast<float>(double(h) - half);
    struct Vertex {
        int x, y;
        float s, t;
    };
    std::array<Vertex, 4> v{};
    for (int i = 0; i < 4; ++i) v[i].x = to_int(c[i].x), v[i].y = to_int(c[i].y);
    const bool hm = flags & B_HMIRROR, vm = flags & B_VMIRROR;
    v[0].s = v[2].s = hm ? far_s : half;
    v[1].s = v[3].s = hm ? half : far_s;
    v[0].t = v[1].t = vm ? far_t : half;
    v[2].t = v[3].t = vm ? half : far_t;
    msvcrt_qsort(v, [](const Vertex& a, const Vertex& b) {
        return a.y == b.y ? wrap(static_cast<long long>(a.x) - b.x) : wrap(static_cast<long long>(a.y) - b.y);
    });
    // A graphic this tall would have kept the original busy for ever.
    if (static_cast<long long>(v[3].y) - v[0].y > (1 << 24)) return;

    const auto step = [](float to, float from, int steps) { return static_cast<float>((double(to) - from) / steps); };
    const Vertex* ls = &v[0];
    const Vertex* le = v[1].x < v[2].x ? &v[1] : &v[2];
    int lsteps = le->y - ls->y;
    float lis = step(le->s, ls->s, lsteps), lit = step(le->t, ls->t, lsteps);
    const Vertex* rs = &v[0];
    const Vertex* re = v[1].x < v[2].x ? &v[2] : &v[1];
    if (re->y == v[0].y) rs = re, re = &v[3];
    int rsteps = re->y - rs->y;
    float ris = step(re->s, rs->s, rsteps), rit = step(re->t, rs->t, rsteps);
    int lpos = -1, rpos = -1;

    for (int i = v[0].y, last = v[3].y;; ++i) {
        ++lpos, ++rpos;
        int x1 = ls->x;
        float s = ls->s, t = ls->t;
        if (lpos > 0 && lsteps > 0) {
            x1 = wrap(x1 + static_cast<long long>(wrap(static_cast<long long>(le->x - ls->x) * lpos)) / lsteps);
            s = static_cast<float>(s + double(lis) * lpos);
            t = static_cast<float>(t + double(lit) * lpos);
        }
        int x2 = rs->x;
        float s2 = rs->s, t2 = rs->t;
        if (rpos > 0 && rsteps > 0) {
            x2 = wrap(x2 + static_cast<long long>(wrap(static_cast<long long>(re->x - rs->x) * rpos)) / rsteps);
            s2 = static_cast<float>(s2 + double(ris) * rpos);
            t2 = static_cast<float>(t2 + double(rit) * rpos);
        }

        if (i >= lim.y && i <= lim.y2) {
            if (x1 < lim.x && x2 >= x1) {
                const double n = double(x2) - x1 + 1;
                s = static_cast<float>(s + (double(lim.x) - x1) * ((double(s2) - s) / n));
                t = static_cast<float>(t + (double(lim.x) - x1) * ((double(t2) - t) / n));
                x1 = lim.x;
            }
            if (x2 > lim.x2 && x2 >= x1) {
                const double n = double(x2) - x1 + 1;
                s2 = static_cast<float>(s2 - (double(x2) - lim.x2) * ((double(s2) - s) / n));
                t2 = static_cast<float>(t2 - (double(x2) - lim.x2) * ((double(t2) - t) / n));
                x2 = lim.x2;
            }
            if (x2 >= x1) {
                // draw_span_16to16(): a one-pixel span divides by zero, and
                // its step (never used) becomes the integer indefinite.
                int cs = to_int(double(s) * 65536), ct = to_int(double(t) * 65536);
                const int incs = to_int((double(s2) - s) / (double(x2) - x1) * 65536);
                const int inct = to_int((double(t2) - t) / (double(x2) - x1) * 65536);
                for (int px = x1; px <= x2; ++px) {
                    const int col = cs >> 16, row = ct >> 16;
                    put(px, i,
                        static_cast<unsigned>(col) < static_cast<unsigned>(w) &&
                                static_cast<unsigned>(row) < static_cast<unsigned>(h)
                            ? m.pixels()[static_cast<size_t>(row) * w + col]
                            : detail::stray_texel(m, col, row));
                    cs = wrap(static_cast<long long>(cs) + incs), ct = wrap(static_cast<long long>(ct) + inct);
                }
            }
        }

        // At the end of an edge go on to the bottom vertex. The texture steps
        // are only worked out again for edges longer than one row: a one-row
        // edge keeps the previous one's.
        if (lpos == lsteps) {
            ls = le, le = &v[3], lpos = 0, lsteps = le->y - ls->y;
            if (lsteps > 1) lis = step(le->s, ls->s, lsteps), lit = step(le->t, ls->t, lsteps);
        }
        if (rpos == rsteps) {
            rs = re, re = &v[3], rpos = 0, rsteps = re->y - rs->y;
            if (rsteps > 1) ris = step(re->s, rs->s, rsteps), rit = step(re->t, rs->t, rsteps);
        }
        if (i == last) break;  // (not i <= last in the loop: last may be INT_MAX)
    }
}

// --- Blending ------------------------------------------------------------------
// How a graphic's pixels land on what is below, from its flags. Fénix in 16
// bits: B_ALPHA mixes with the alpha tables (both colours scaled, each RGB565
// channel truncated), B_TRANSLUCENT halves both colours and adds them, and
// B_ABLEND / B_SBLEND then add the result to the pixel below or subtract the
// pixel below from it, per channel and saturated.

// B_NOCOLORKEY: colour 0 is drawn too (black) instead of being skipped.
enum BlendFlags { B_ABLEND = 16, B_SBLEND = 32, B_NOCOLORKEY = 128 };

struct Ink {
    enum Mix { kOpaque, kHalf, kAlpha } mix = kOpaque;
    enum Op { kSet, kAdd, kSubtract } op = kSet;
    int src = 256, dst = 0;  // alpha factors, out of 256

    bool plain() const { return mix == kOpaque && op == kSet; }
};

// init_alpha16_tables(): the 256 alphas are grouped in `steps` bands, and each
// band uses its middle value (so alpha 0 still lets a sliver through).
inline int alpha_factor(int alpha, int steps) {
    const int inc = 256 / std::clamp(steps, 1, 128);
    const int f = alpha / inc * inc + inc / 2;
    return f > 255 ? 256 : f;
}

inline Ink ink(int flags, int alpha_steps) {
    Ink k;
    if (flags & B_ALPHA) {
        const int a = (flags >> 8) & 0xff;
        k.mix = Ink::kAlpha, k.src = alpha_factor(a, alpha_steps), k.dst = alpha_factor(255 - a, alpha_steps);
    } else if (flags & B_TRANSLUCENT) {
        k.mix = Ink::kHalf;
    }
    if (flags & B_ABLEND) k.op = Ink::kAdd;
    else if (flags & B_SBLEND) k.op = Ink::kSubtract;
    return k;
}

namespace detail {

// colorghost[]: every channel halved.
inline int ghost565(int c) { return (c >> 1) & 0x7bef; }

// An alpha table: every channel times f/256, as 8-bit values without the
// low bits (r << 3, not replicated), truncated back to RGB565.
inline int scale565(int c, int f) {
    const int r = ((c >> 11) & 31) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
    return (((r * f) >> 8) >> 3) << 11 | (((g * f) >> 8) >> 2) << 5 | (((b * f) >> 8) >> 3);
}

// additive_blend(): channels as gr_get_rgb() gives them, saturated, then gr_rgb().
inline int blend565(Ink::Op op, int a, int b) {
    const auto ch = [&](int shift, int bits) {
        const int loss = 8 - bits, mask = (1 << bits) - 1;
        const int x = ((a >> shift) & mask) << loss, y = ((b >> shift) & mask) << loss;
        return (std::clamp(op == Ink::kAdd ? x + y : x - y, 0, 255) >> loss) << shift;
    };
    return ch(11, 5) | ch(5, 6) | ch(0, 5);
}

}  // namespace detail

// The pixel Fénix's 16-bit screen ends up with: `src` drawn with `k` on `dst`.
inline int mix565(const Ink& k, int src, int dst) {
    int c = src;
    if (k.mix == Ink::kHalf) c = detail::ghost565(src) + detail::ghost565(dst);
    else if (k.mix == Ink::kAlpha) c = (detail::scale565(src, k.src) + detail::scale565(dst, k.dst)) & 0xffff;
    return k.op == Ink::kSet ? c : detail::blend565(k.op, c, dst);
}

// The same with 8 bits per channel, for the port's true-colour screen.
inline uint32_t mix888(const Ink& k, uint32_t src, uint32_t dst) {
    uint32_t out = 0xff000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const int s = (src >> shift) & 0xff, d = (dst >> shift) & 0xff;
        int c = s;
        if (k.mix == Ink::kHalf) c = (s >> 1) + (d >> 1);
        else if (k.mix == Ink::kAlpha) c = std::min(255, ((s * k.src) >> 8) + ((d * k.dst) >> 8));
        if (k.op == Ink::kAdd) c = std::min(255, c + d);
        else if (k.op == Ink::kSubtract) c = std::max(0, c - d);
        out |= static_cast<uint32_t>(c) << shift;
    }
    return out;
}

// --- BennuGD's 32-bit spans (libblit's draw_span_32to32*) --------------------
// 0 is the only transparent pixel; the others are mixed by their alpha, and by
// the process's alpha too when it is translucent; ABLEND/SBLEND first add or
// subtract (oddly: below + above - 256) and then mix. The result keeps the
// higher of both alphas.
namespace detail {

inline uint32_t mix32(uint32_t c, uint32_t d, uint32_t f, uint32_t f2) {
    const uint32_t r = ((((c & 0xff0000) * f) + ((d & 0xff0000) * f2)) >> 8) & 0xff0000;
    const uint32_t g = ((((c & 0xff00) * f) + ((d & 0xff00) * f2)) >> 8) & 0xff00;
    const uint32_t b = ((((c & 0xff) * f) + ((d & 0xff) * f2)) >> 8) & 0xff;
    return r | g | b;
}

inline uint32_t additive32(uint32_t a, uint32_t b) {
    uint32_t r = (b & 0xff0000) + (a & 0xff0000), g = (b & 0xff00) + (a & 0xff00), bl = (b & 0xff) + (a & 0xff);
    if (r & 0xff00ffff) r = 0xff0000;
    if (g & 0xffff00ff) g = 0xff00;
    if (bl & 0xffffff00) bl = 0xff;
    return r | g | bl;
}

inline uint32_t subtractive32(uint32_t a, uint32_t b) {
    uint32_t r = (b & 0xff0000) + (a & 0xff0000) - 0x1000000, g = (b & 0xff00) + (a & 0xff00) - 0x10000,
             bl = (b & 0xff) + (a & 0xff) - 0x100;
    if (r & 0xff00ffff) r = 0;
    if (g & 0xffff00ff) g = 0;
    if (bl & 0xffffff00) bl = 0;
    return r | g | bl;
}

}  // namespace detail

// How a 32-bit graphic lands: gr_blit()'s choice of span from the flags (B_ALPHA
// with the alpha in bits 8-15, B_TRANSLUCENT, B_ABLEND, B_SBLEND, B_NOCOLORKEY).
struct Ink32 {
    enum Kind { kPlain, kTranslucent, kBlend, kTransBlend, kCopy } kind = kPlain;
    bool subtract = false;
    uint32_t factor = 255, factor2 = 0;
};

inline Ink32 ink32(int flags) {
    Ink32 k;
    bool translucent = false;
    if (flags & B_ALPHA) {
        k.factor = ((flags >> 8) & 0xff) >> ((flags & B_TRANSLUCENT) ? 1 : 0);
        k.factor2 = 255 - k.factor;
        translucent = true;
    } else if (flags & B_TRANSLUCENT) {
        k.factor = k.factor2 = 128;
        translucent = true;
    }
    const bool blend = flags & (B_ABLEND | B_SBLEND);
    k.subtract = !(flags & B_ABLEND) && (flags & B_SBLEND);
    if (translucent) k.kind = blend ? Ink32::kTransBlend : Ink32::kTranslucent;
    else if (blend) k.kind = Ink32::kBlend;
    else if (flags & B_NOCOLORKEY) k.kind = Ink32::kCopy;
    return k;
}

// The pixel `d` ends up as with `c` drawn on it.
inline uint32_t mix32(const Ink32& k, uint32_t c, uint32_t d) {
    if (k.kind == Ink32::kCopy) return c;
    if (!c) return d;
    const uint32_t a = c >> 24, alpha = std::max(c & 0xff000000u, d & 0xff000000u);
    const auto blended = [&] { return k.subtract ? detail::subtractive32(c, d) : detail::additive32(c, d); };
    // The libblit 2.1 shipped with mixes opaque pixels too (later versions copy
    // them): c * 255 / 256, one level darker, as captures of it show.
    switch (k.kind) {
        case Ink32::kPlain:
            return alpha | detail::mix32(c, d, a, 255 - a);
        case Ink32::kBlend:
            return alpha | detail::mix32(blended(), d, a, 255 - a);
        default: {
            const uint32_t src = k.kind == Ink32::kTransBlend ? blended() : c;
            if (a != 0xff) {
                const uint32_t f = a * k.factor / 255;
                return alpha | detail::mix32(src, d, f, 255 - f);
            }
            return alpha | detail::mix32(src, d, k.factor, k.factor2);
        }
    }
}

}  // namespace fx::blit
