// collision() and get_id(), following Fénix 0.84's i_func.c: both graphics are
// drawn, as they are shown (size, size_x/size_y, angle, mirroring and the
// blending flags), into two 16-bit bitmaps covering where their boxes meet, and
// they touch if some pixel is set in both.
#include <vector>

#include "engine/blit.hpp"
#include "engine/process.hpp"
#include "engine/runtime.hpp"

namespace fx {

namespace {

// What draw_at() and get_bbox() take from a process.
struct Placement {
    const Map* m = nullptr;
    int x = 0, y = 0, flags = 0, angle = 0, scalex = 100, scaley = 100;

    blit::Region bbox() const { return blit::bbox(*m, x, y, flags, angle, scalex, scaley); }
};

bool placement(const Process& p, Placement& out) {
    if (p.graph <= 0) return false;
    out.m = map(p.file, p.graph);
    if (!out.m) return false;
    out.x = p.resolution ? p.x / p.resolution : p.x;
    out.y = p.resolution ? p.y / p.resolution : p.y;
    out.flags = p.flags, out.angle = p.angle;
    const bool uniform = p.size_x == 100 && p.size_y == 100;
    out.scalex = uniform ? p.size : p.size_x;
    out.scaley = uniform ? p.size : p.size_y;
    return true;
}

// draw_at(): the graphic into a scratch bitmap of w x h pixels, `pitch` per row.
// Only the flags count (not the alpha local), so a translucent or alpha one
// leaves its darkest pixels at 0, and those never touch anything.
void draw_at(std::vector<uint16_t>& bmp, int pitch, int w, int h, const Placement& p, int x, int y) {
    p.m->analyzed();  // the blitter "analyses" what it draws
    const blit::Ink k = blit::ink(p.flags, alpha_steps);
    const auto put = [&](int px, int py, uint32_t c) {
        if (!(c >> 24)) return;
        uint16_t& d = bmp[static_cast<size_t>(py) * pitch + px];
        d = static_cast<uint16_t>(blit::mix565(k, argb_to_565(c), d));
    };
    const blit::Region clip{0, 0, w - 1, h - 1};
    if (p.angle || p.scalex != 100 || p.scaley != 100)
        blit::rotated(*p.m, clip, w, h, x, y, p.flags, p.angle, p.scalex, p.scaley, put);
    else
        blit::plain(*p.m, clip, w, h, x, y, p.flags, put);
}

// BennuGD's 32-bit check_collision(): drawn on black, a pixel counts when
// something with any alpha landed there.
bool touch32(const Placement& pa, const Placement& pb, const blit::Region& box) {
    const int w = box.x2 - box.x + 1, h = box.y2 - box.y + 1;
    static std::vector<uint8_t> m1, m2;
    const auto draw = [&](std::vector<uint8_t>& mask, const Placement& p) {
        mask.assign(static_cast<size_t>(w) * h, 0);
        p.m->analyzed();
        const auto put = [&](int px, int py, uint32_t c) {
            if (c >> 24) mask[static_cast<size_t>(py) * w + px] = 1;
        };
        const blit::Region clip{0, 0, w - 1, h - 1};
        if (p.angle || p.scalex != 100 || p.scaley != 100)
            blit::rotated(*p.m, clip, w, h, p.x - box.x, p.y - box.y, p.flags, p.angle, p.scalex, p.scaley, put);
        else
            blit::plain(*p.m, clip, w, h, p.x - box.x, p.y - box.y, p.flags, put);
    };
    draw(m1, pa);
    draw(m2, pb);
    for (size_t i = 0; i < m1.size(); ++i)
        if (m1[i] && m2[i]) return true;
    return false;
}

// check_collision(); with `box`, check_collision_box() (BennuGD): the boxes
// meeting is enough.
bool graphics_touch(const Process& a, const Process& b, bool box_only = false) {
    Placement pa, pb;
    if (!placement(a, pa) || !placement(b, pb)) return false;
    const blit::Region box = blit::intersect(pa.bbox(), pb.bbox());
    if (box.empty()) return false;
    if (box_only) return true;
    const long long w = static_cast<long long>(box.x2) - box.x + 1, h = static_cast<long long>(box.y2) - box.y + 1;
    if (w * h > (1 << 26)) return false;  // where the original ran out of memory
    if (true_color()) return touch32(pa, pb, box);

    // bitmap_new() pads 16-bit rows to 4 bytes, but the check below walks the
    // pixels w per row, as the original did: with an odd w it compares a skewed
    // view and misses part of the bottom rows.
    const int pitch = static_cast<int>(w + (w & 1));
    static std::vector<uint16_t> bmp1, bmp2;
    bmp1.assign(static_cast<size_t>(pitch * h), 0);
    bmp2.assign(static_cast<size_t>(pitch * h), 0);
    draw_at(bmp1, pitch, static_cast<int>(w), static_cast<int>(h), pa, pa.x - box.x, pa.y - box.y);
    draw_at(bmp2, pitch, static_cast<int>(w), static_cast<int>(h), pb, pb.x - box.x, pb.y - box.y);
    for (size_t i = 0; i < static_cast<size_t>(w * h); ++i)
        if (bmp1[i] && bmp2[i]) return true;
    return false;
}

}  // namespace

int Process::collision(int other) {
    const Process* p = scheduler().find_instance(other);
    return p && graphics_touch(*this, *p) ? 1 : 0;
}

int Process::collision_box(int other) {
    const Process* p = scheduler().find_instance(other);
    return p && graphics_touch(*this, *p, true) ? 1 : 0;
}

int Process::scan_type(TypeId t, bool collide, bool box_only) {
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
            if (!graphics_touch(*this, *p, box_only)) continue;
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
