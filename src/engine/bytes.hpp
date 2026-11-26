#pragma once
// Little-endian byte streams: what online play, replay files and the game
// server exchange (journals, input, lists).
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/input.hpp"

namespace fx {

struct Writer {
    std::vector<uint8_t> v;
    template <class T>
    Writer& num(T x) {
        for (size_t i = 0; i < sizeof(T); ++i) v.push_back(static_cast<uint8_t>(static_cast<uint64_t>(x) >> (8 * i)));
        return *this;
    }
    Writer& str(const std::string& s) {
        num<uint32_t>(static_cast<uint32_t>(s.size()));
        v.insert(v.end(), s.begin(), s.end());
        return *this;
    }
    Writer& bytes(const std::vector<uint8_t>& b) {
        num<uint32_t>(static_cast<uint32_t>(b.size()));
        v.insert(v.end(), b.begin(), b.end());
        return *this;
    }
    Writer& frame(const InputFrame& f) {
        v.insert(v.end(), f.keys.begin(), f.keys.end());
        num(f.mouse_x).num(f.mouse_y).num(f.mouse_buttons).num(f.scan_code).num(f.ascii).num(f.joy_buttons);
        return num(f.joy_x).num(f.joy_y);
    }
};

struct Reader {
    const std::vector<uint8_t>& v;
    size_t pos = 0;
    bool ok = true;
    template <class T>
    T num() {
        if (pos + sizeof(T) > v.size()) {
            ok = false;
            return T{};
        }
        uint64_t x = 0;
        for (size_t i = 0; i < sizeof(T); ++i) x |= static_cast<uint64_t>(v[pos + i]) << (8 * i);
        pos += sizeof(T);
        return static_cast<T>(x);
    }
    std::vector<uint8_t> bytes() {
        const uint32_t n = num<uint32_t>();
        if (!ok || pos + n > v.size()) {
            ok = false;
            return {};
        }
        std::vector<uint8_t> out(v.begin() + pos, v.begin() + pos + n);
        pos += n;
        return out;
    }
    std::string str() {
        const std::vector<uint8_t> b = bytes();
        return std::string(b.begin(), b.end());
    }
    InputFrame frame() {
        InputFrame f;
        if (pos + f.keys.size() > v.size()) {
            ok = false;
            return f;
        }
        std::copy_n(v.begin() + pos, f.keys.size(), f.keys.begin());
        pos += f.keys.size();
        f.mouse_x = num<int16_t>(), f.mouse_y = num<int16_t>();
        f.mouse_buttons = num<uint8_t>(), f.scan_code = num<uint8_t>(), f.ascii = num<uint8_t>();
        f.joy_buttons = num<uint8_t>();
        f.joy_x = num<int16_t>(), f.joy_y = num<int16_t>();
        return f;
    }
};

}  // namespace fx
