#pragma once
// Fénix 0.84 for Windows orders processes (and the draw list) with the C
// runtime's qsort(), which is not stable: with equal keys it permutes elements
// in a specific way (e.g. up to 8 equal priorities run 2nd, 3rd, ..., 1st).
// This reproduces msvcrt.dll's algorithm so the port runs processes in exactly
// the same order. Ported from Wine's dlls/msvcrt/misc.c (LGPL 2.1 or later),
// which matches the native DLL; cross-checked against it on 3000 random inputs.
#include <utility>
#include <vector>

namespace fx {

// `a` is a vector or array; `cmp(a, b)` behaves like a qsort() comparator: < 0, 0 or > 0.
template <class Seq, class Cmp>
void msvcrt_qsort(Seq& a, Cmp cmp) {
    const auto small_sort = [&](size_t beg, size_t n) {
        for (size_t e = n; e > 1; --e) {
            size_t max = beg;
            for (size_t i = 1; i < e; ++i)
                if (cmp(a[beg + i], a[max]) > 0) max = beg + i;
            if (beg + e - 1 != max) std::swap(a[beg + e - 1], a[max]);
        }
    };

    if (a.size() < 2) return;
    std::vector<std::pair<ptrdiff_t, ptrdiff_t>> stack{{0, static_cast<ptrdiff_t>(a.size()) - 1}};
    while (!stack.empty()) {
        const auto [beg, end] = stack.back();
        stack.pop_back();
        if (end - beg < 8) {
            small_sort(static_cast<size_t>(beg), static_cast<size_t>(end - beg + 1));
            continue;
        }
        ptrdiff_t lo = beg, hi = end, med = lo + (hi - lo + 1) / 2;
        if (cmp(a[lo], a[med]) > 0) std::swap(a[lo], a[med]);
        if (cmp(a[lo], a[hi]) > 0) std::swap(a[lo], a[hi]);
        if (cmp(a[med], a[hi]) > 0) std::swap(a[med], a[hi]);
        ++lo, --hi;
        for (;;) {
            while (lo <= hi) {
                if (lo != med && cmp(a[lo], a[med]) > 0) break;
                ++lo;
            }
            while (med != hi) {
                if (cmp(a[hi], a[med]) <= 0) break;
                --hi;
            }
            if (hi < lo) break;
            std::swap(a[lo], a[hi]);
            if (hi == med) med = lo;
            ++lo, --hi;
        }
        while (hi > beg) {
            if (hi != med && cmp(a[hi], a[med]) != 0) break;
            --hi;
        }
        if (hi - beg >= end - lo) {
            stack.push_back({beg, hi});
            stack.push_back({lo, end});
        } else {
            stack.push_back({lo, end});
            stack.push_back({beg, hi});
        }
    }
}

}  // namespace fx
