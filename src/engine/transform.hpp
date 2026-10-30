#pragma once
#include <algorithm>
#include <cmath>

#include "engine/graphics.hpp"

namespace fx {

// Screen-space pixel rectangle [x0, x1) x [y0, y1).
struct BoundingBox {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;

    bool empty() const { return x0 >= x1 || y0 >= y1; }
    BoundingBox intersect(const BoundingBox& o) const {
        return {std::max(x0, o.x0), std::max(y0, o.y0), std::min(x1, o.x1), std::min(y1, o.y1)};
    }
    BoundingBox clipped(int x, int y, int w, int h) const { return intersect({x, y, x + w, y + h}); }
};

// How a map is placed on screen when drawn as a process graphic. The control
// point's pixel lands on (x, y); rotation is counter-clockwise around it.
struct SpriteTransform {
    float x = 0, y = 0;    // anchor on screen
    float cx = 0, cy = 0;  // anchor inside the map, after mirroring
    float sx = 1, sy = 1;  // scale
    float cos_a = 1, sin_a = 0;
    int w = 0, h = 0;
    bool hmirror = false, vmirror = false;

    static SpriteTransform make(const Map& m, int x, int y, int angle, int size_x, int size_y, int flags) {
        SpriteTransform t;
        const Point c = m.center();
        t.w = m.width(), t.h = m.height();
        t.hmirror = flags & 1, t.vmirror = flags & 2;
        t.x = float(x), t.y = float(y);
        // Mirroring moves the anchor only when the map defines control point 0;
        // the default centre (w/2, h/2) stays put.
        const bool defined = m.has_control_point(0);
        t.cx = float(t.hmirror && defined ? t.w - 1 - c.x : c.x);
        t.cy = float(t.vmirror && defined ? t.h - 1 - c.y : c.y);
        t.sx = size_x / 100.0f, t.sy = size_y / 100.0f;
        // Fénix angles grow counter-clockwise with y pointing down, i.e. a
        // negative rotation in screen space.
        const double rad = -angle / 1000.0 * 3.14159265358979323846 / 180.0;
        t.cos_a = float(std::cos(rad)), t.sin_a = float(std::sin(rad));
        return t;
    }

    BoundingBox bounds() const {
        float min_x = 1e30f, min_y = 1e30f, max_x = -1e30f, max_y = -1e30f;
        const float us[2] = {-cx * sx, (w - cx) * sx}, vs[2] = {-cy * sy, (h - cy) * sy};
        for (float u : us)
            for (float v : vs) {
                const float px = x + u * cos_a - v * sin_a, py = y + u * sin_a + v * cos_a;
                min_x = std::min(min_x, px), max_x = std::max(max_x, px);
                min_y = std::min(min_y, py), max_y = std::max(max_y, py);
            }
        return {int(std::floor(min_x)), int(std::floor(min_y)), int(std::ceil(max_x)), int(std::ceil(max_y))};
    }

    // Map pixel shown at screen pixel (px, py); false if it falls outside the map.
    bool source_pixel(int px, int py, int& mx, int& my) const {
        const float dx = px + 0.5f - x, dy = py + 0.5f - y;
        const float u = (dx * cos_a + dy * sin_a) / sx + cx;
        const float v = (-dx * sin_a + dy * cos_a) / sy + cy;
        if (u < 0 || v < 0 || u >= w || v >= h) return false;
        mx = int(u), my = int(v);
        if (hmirror) mx = w - 1 - mx;
        if (vmirror) my = h - 1 - my;
        return true;
    }
};

}  // namespace fx
