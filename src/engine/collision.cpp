// collision() and get_id(), following Fénix 0.84's i_func.c: pixel-perfect
// overlap of the two graphics as drawn (size, size_x/size_y, angle, mirroring).
#include "engine/graphics.hpp"
#include "engine/process.hpp"
#include "engine/transform.hpp"

namespace fx {

namespace {

bool placement(const Process& p, const Map*& m, SpriteTransform& t) {
    if (p.graph <= 0) return false;
    m = map(p.file, p.graph);
    if (!m) return false;
    const bool uniform = p.size_x == 100 && p.size_y == 100;
    const int px = p.resolution ? p.x / p.resolution : p.x;
    const int py = p.resolution ? p.y / p.resolution : p.y;
    t = SpriteTransform::make(*m, px, py, p.angle, uniform ? p.size : p.size_x, uniform ? p.size : p.size_y,
                              p.flags);
    return true;
}

bool graphics_touch(const Process& a, const Process& b) {
    const Map *ma = nullptr, *mb = nullptr;
    SpriteTransform ta, tb;
    if (!placement(a, ma, ta) || !placement(b, mb, tb)) return false;
    const BoundingBox box = ta.bounds().intersect(tb.bounds());
    for (int y = box.y0; y < box.y1; ++y)
        for (int x = box.x0; x < box.x1; ++x) {
            int ax, ay, bx, by;
            if (ta.source_pixel(x, y, ax, ay) && ma->opaque(ax, ay) && tb.source_pixel(x, y, bx, by) &&
                mb->opaque(bx, by))
                return true;
        }
    return false;
}

}  // namespace

int Process::collision(int other) {
    const Process* p = scheduler().find_instance(other);
    return p && graphics_touch(*this, *p) ? 1 : 0;
}

int Process::scan_type(TypeId t, bool collide) {
    // TYPE_SCAN remembers the last instance returned. Same type: continue after
    // it; different type: start over; vanished: report "no more".
    Scheduler& s = scheduler();
    const auto& all = s.instances();
    size_t start = 0;
    if (type_scan_) {
        const Process* last = s.find_instance(type_scan_);
        if (!last) {
            type_scan_ = 0;
            return 0;
        }
        if (last->type_ == t) start = last->index_ + 1;
    }
    for (size_t i = start; i < all.size(); ++i) {
        const Process* p = all[i].get();
        if (p->ended_ || p->type_ != t) continue;
        if (collide) {
            if (p == this || (p->status_ != Status::Running && p->status_ != Status::Frozen)) continue;
            if (!graphics_touch(*this, *p)) continue;
        } else if (p->status_ == Status::Killed) {
            continue;
        }
        type_scan_ = p->id_;
        return p->id_;
    }
    type_scan_ = 0;
    return 0;
}

}  // namespace fx
