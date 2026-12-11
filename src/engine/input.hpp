#pragma once
#include <array>
#include <cstdint>

union SDL_Event;

namespace fx {

// Fénix key codes (DOS set-1 scan codes), named as in the original language.
inline constexpr int _esc = 1, _1 = 2, _2 = 3, _3 = 4, _4 = 5, _5 = 6, _6 = 7, _7 = 8, _8 = 9, _9 = 10, _0 = 11;
inline constexpr int _minus = 12, _plus = 13, _backspace = 14, _tab = 15;
inline constexpr int _q = 16, _w = 17, _e = 18, _r = 19, _t = 20, _y = 21, _u = 22, _i = 23, _o = 24, _p = 25;
inline constexpr int _l_brachet = 26, _r_brachet = 27, _enter = 28, _control = 29;
inline constexpr int _a = 30, _s = 31, _d = 32, _f = 33, _g = 34, _h = 35, _j = 36, _k = 37, _l = 38;
inline constexpr int _semicolon = 39, _apostrophe = 40, _wave = 41, _l_shift = 42, _backslash = 43;
inline constexpr int _z = 44, _x = 45, _c = 46, _v = 47, _b = 48, _n = 49, _m = 50;
inline constexpr int _comma = 51, _point = 52, _slash = 53, _r_shift = 54, _c_asterisk = 55, _alt = 56;
inline constexpr int _space = 57, _caps_lock = 58;
inline constexpr int _f1 = 59, _f2 = 60, _f3 = 61, _f4 = 62, _f5 = 63, _f6 = 64, _f7 = 65, _f8 = 66, _f9 = 67,
                     _f10 = 68;
inline constexpr int _num_lock = 69, _scroll_lock = 70, _home = 71, _up = 72, _pgup = 73, _c_minus = 74;
inline constexpr int _left = 75, _c_center = 76, _right = 77, _c_plus = 78, _end = 79, _down = 80, _pgdn = 81;
inline constexpr int _ins = 82, _del = 83, _f11 = 87, _f12 = 88;
inline constexpr int _less = 89, _equals = 90, _greater = 91, _asterisk = 92, _r_alt = 93, _r_control = 94,
                     _l_alt = 95, _l_control = 96, _menu = 97;
inline constexpr int _c_enter = _enter, _prn_scr = _c_asterisk, _c_home = _home, _c_up = _up, _c_pgup = _pgup,
                     _c_left = _left, _c_right = _right, _c_end = _end, _c_down = _down, _c_pgdn = _pgdn,
                     _c_ins = _ins, _c_del = _del;
inline constexpr int kKeyCount = 128;

// Last key pressed (Fénix globals). The game clears them itself after reading.
inline int scan_code = 0;
inline int ascii = 0;

struct MouseState {
    int x = 0, y = 0;
    int z = -512;
    int graph = 0, file = 0;
    int angle = 0, size = 100, flags = 0, region = 0;
    bool left = false, right = false, middle = false;
};
inline MouseState mouse;

bool key(int code);

// Joystick 0: axis 0 = X, 1 = Y, raw SDL range [-32768, 32767].
int get_joy_position(int axis);
bool get_joy_button(int button);
int number_joy();  // joysticks connected
int joy_numbuttons();  // buttons of the first one, 0 without it

// Everything one machine's devices did during one frame. The game only ever
// sees input through these, so online play can send them to the other side.
struct InputFrame {
    static constexpr uint8_t kLeft = 1, kRight = 2, kMiddle = 4, kMoved = 0x80;

    std::array<uint8_t, kKeyCount / 8> keys{};  // held keys, a bit per Fénix code
    int16_t mouse_x = 0, mouse_y = 0;            // pointer position, when kMoved is set
    uint8_t mouse_buttons = 0;                   // kLeft | kRight | kMiddle | kMoved
    uint8_t scan_code = 0;                       // key pressed this frame, 0 if none
    uint8_t ascii = 0;                           // character typed this frame, 0 if none
    uint8_t joy_buttons = 0;                     // buttons 0-7
    int16_t joy_x = 0, joy_y = 0;

    bool operator==(const InputFrame&) const = default;
    bool has_key(int code) const { return code > 0 && code < kKeyCount && (keys[code >> 3] >> (code & 7)) & 1; }
    void set_key(int code) {
        if (code > 0 && code < kKeyCount) keys[code >> 3] |= static_cast<uint8_t>(1 << (code & 7));
    }
};

namespace input {
void init();
void shutdown();

// Per frame: begin_frame() (keyboard state before this frame's events, so
// key() lags the events by a frame like in Fénix), handle_event() for every
// pending event, end_frame() to add what the events did, then apply().
// With `ignore_devices` (automated runs) the real keyboard and mouse are not
// read, so scripted runs give the same result every time.
InputFrame begin_frame(bool ignore_devices);
void handle_event(const SDL_Event& e);
void end_frame(InputFrame& frame);

// Makes `frame` what key(), mouse and the joystick show this frame. It is the
// first player's input (and the only one offline).
void apply(const InputFrame& frame);
// Online: the second player's devices. key() and get_joy_*() read them inside
// a SecondPlayer scope.
void set_second(const InputFrame& frame);
class SecondPlayer {
public:
    SecondPlayer();
    ~SecondPlayer();
    SecondPlayer(const SecondPlayer&) = delete;
    SecondPlayer& operator=(const SecondPlayer&) = delete;
};

// Moves the system pointer where the game put mouse.x/y (Fénix warps it).
void warp_pointer();

// What the game sees of the devices, as at start-up.
void reset();
}  // namespace input

}  // namespace fx
