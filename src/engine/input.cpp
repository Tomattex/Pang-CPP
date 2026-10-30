#include "engine/input.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <utility>

#include "engine/render.hpp"

namespace fx {

namespace {

// SDL scan code -> Fénix key code. Several SDL keys may share one Fénix code
// (both Ctrl keys are _control, keypad Enter is _enter...).
// Fénix 0.84's table (SDL 1.2 key -> code). Several SDL keys may share one
// code and one key may set several codes (left Ctrl is both _control and
// _l_control). The keypad digits give the main number keys, not the arrows.
constexpr std::pair<SDL_Scancode, int> kKeyMap[] = {
    {SDL_SCANCODE_ESCAPE, _esc}, {SDL_SCANCODE_1, _1}, {SDL_SCANCODE_2, _2}, {SDL_SCANCODE_3, _3},
    {SDL_SCANCODE_4, _4}, {SDL_SCANCODE_5, _5}, {SDL_SCANCODE_6, _6}, {SDL_SCANCODE_7, _7},
    {SDL_SCANCODE_8, _8}, {SDL_SCANCODE_9, _9}, {SDL_SCANCODE_0, _0}, {SDL_SCANCODE_MINUS, _minus},
    {SDL_SCANCODE_EQUALS, _plus}, {SDL_SCANCODE_BACKSPACE, _backspace}, {SDL_SCANCODE_TAB, _tab},
    {SDL_SCANCODE_Q, _q}, {SDL_SCANCODE_W, _w}, {SDL_SCANCODE_E, _e}, {SDL_SCANCODE_R, _r},
    {SDL_SCANCODE_T, _t}, {SDL_SCANCODE_Y, _y}, {SDL_SCANCODE_U, _u}, {SDL_SCANCODE_I, _i},
    {SDL_SCANCODE_O, _o}, {SDL_SCANCODE_P, _p}, {SDL_SCANCODE_LEFTBRACKET, _l_brachet},
    {SDL_SCANCODE_RIGHTBRACKET, _r_brachet}, {SDL_SCANCODE_RETURN, _enter}, {SDL_SCANCODE_KP_ENTER, _enter},
    {SDL_SCANCODE_LCTRL, _control}, {SDL_SCANCODE_RCTRL, _control},
    {SDL_SCANCODE_LCTRL, _l_control}, {SDL_SCANCODE_RCTRL, _r_control},
    {SDL_SCANCODE_A, _a}, {SDL_SCANCODE_S, _s}, {SDL_SCANCODE_D, _d}, {SDL_SCANCODE_F, _f},
    {SDL_SCANCODE_G, _g}, {SDL_SCANCODE_H, _h}, {SDL_SCANCODE_J, _j}, {SDL_SCANCODE_K, _k},
    {SDL_SCANCODE_L, _l}, {SDL_SCANCODE_SEMICOLON, _semicolon}, {SDL_SCANCODE_APOSTROPHE, _apostrophe},
    {SDL_SCANCODE_GRAVE, _wave}, {SDL_SCANCODE_LSHIFT, _l_shift}, {SDL_SCANCODE_BACKSLASH, _backslash},
    {SDL_SCANCODE_Z, _z}, {SDL_SCANCODE_X, _x}, {SDL_SCANCODE_C, _c}, {SDL_SCANCODE_V, _v},
    {SDL_SCANCODE_B, _b}, {SDL_SCANCODE_N, _n}, {SDL_SCANCODE_M, _m}, {SDL_SCANCODE_COMMA, _comma},
    {SDL_SCANCODE_PERIOD, _point}, {SDL_SCANCODE_SLASH, _slash}, {SDL_SCANCODE_RSHIFT, _r_shift},
    {SDL_SCANCODE_KP_MULTIPLY, _c_asterisk}, {SDL_SCANCODE_PRINTSCREEN, _c_asterisk},
    {SDL_SCANCODE_LALT, _alt}, {SDL_SCANCODE_RALT, _alt}, {SDL_SCANCODE_LGUI, _alt}, {SDL_SCANCODE_RGUI, _alt},
    {SDL_SCANCODE_LALT, _l_alt}, {SDL_SCANCODE_RALT, _r_alt}, {SDL_SCANCODE_PAUSE, _l_alt},
    {SDL_SCANCODE_SPACE, _space}, {SDL_SCANCODE_CAPSLOCK, _caps_lock},
    {SDL_SCANCODE_F1, _f1}, {SDL_SCANCODE_F2, _f2}, {SDL_SCANCODE_F3, _f3}, {SDL_SCANCODE_F4, _f4},
    {SDL_SCANCODE_F5, _f5}, {SDL_SCANCODE_F6, _f6}, {SDL_SCANCODE_F7, _f7}, {SDL_SCANCODE_F8, _f8},
    {SDL_SCANCODE_F9, _f9}, {SDL_SCANCODE_F10, _f10}, {SDL_SCANCODE_F11, _f11}, {SDL_SCANCODE_F12, _f12},
    {SDL_SCANCODE_NUMLOCKCLEAR, _num_lock}, {SDL_SCANCODE_SCROLLLOCK, _scroll_lock},
    {SDL_SCANCODE_HOME, _home}, {SDL_SCANCODE_UP, _up}, {SDL_SCANCODE_PAGEUP, _pgup},
    {SDL_SCANCODE_LEFT, _left}, {SDL_SCANCODE_RIGHT, _right}, {SDL_SCANCODE_END, _end},
    {SDL_SCANCODE_DOWN, _down}, {SDL_SCANCODE_PAGEDOWN, _pgdn}, {SDL_SCANCODE_INSERT, _ins},
    {SDL_SCANCODE_DELETE, _del},
    {SDL_SCANCODE_KP_1, _1}, {SDL_SCANCODE_KP_2, _2}, {SDL_SCANCODE_KP_3, _3}, {SDL_SCANCODE_KP_4, _4},
    {SDL_SCANCODE_KP_5, _5}, {SDL_SCANCODE_KP_6, _6}, {SDL_SCANCODE_KP_7, _7}, {SDL_SCANCODE_KP_8, _8},
    {SDL_SCANCODE_KP_9, _9}, {SDL_SCANCODE_KP_0, _0}, {SDL_SCANCODE_KP_PERIOD, _point},
    {SDL_SCANCODE_KP_DIVIDE, _slash}, {SDL_SCANCODE_KP_MINUS, _c_minus}, {SDL_SCANCODE_KP_PLUS, _c_plus},
    {SDL_SCANCODE_NONUSBACKSLASH, _less}, {SDL_SCANCODE_APPLICATION, _menu},
};

int fenix_code(SDL_Scancode sc) {
    for (const auto& [sdl, code] : kKeyMap)
        if (sdl == sc) return code;
    return 0;
}

std::array<bool, kKeyCount> g_keys{};
int g_last_mouse_x = -1, g_last_mouse_y = -1;
SDL_Joystick* g_joystick = nullptr;

}  // namespace

bool key(int code) { return code > 0 && code < kKeyCount && g_keys[code]; }

int get_joy_position(int axis) { return g_joystick ? SDL_GetJoystickAxis(g_joystick, axis) : 0; }

bool get_joy_button(int button) { return g_joystick && SDL_GetJoystickButton(g_joystick, button); }

namespace input {

void init() {
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetJoysticks(&count)) {
        if (count > 0) g_joystick = SDL_OpenJoystick(ids[0]);
        SDL_free(ids);
    }
}

void shutdown() {
    if (g_joystick) SDL_CloseJoystick(g_joystick);
    g_joystick = nullptr;
}

void handle_event(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_KEY_DOWN:
            if (const int code = fenix_code(e.key.scancode)) scan_code = code;
            if (e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_KP_ENTER) ascii = 13;
            if (e.key.scancode == SDL_SCANCODE_BACKSPACE) ascii = 8;
            if (e.key.scancode == SDL_SCANCODE_ESCAPE) ascii = 27;
            break;
        case SDL_EVENT_TEXT_INPUT: {
            // Typed characters (respects the keyboard layout). Latin-1 range only,
            // which is all the original fonts can draw.
            const unsigned char* t = reinterpret_cast<const unsigned char*>(e.text.text);
            if (t[0] < 0x80) ascii = t[0];
            else if ((t[0] & 0xe0) == 0xc0) {
                const int cp = ((t[0] & 0x1f) << 6) | (t[1] & 0x3f);
                if (cp < 256) ascii = cp;
            }
            break;
        }
        // The mouse globals only change when something happens, so the game
        // can move the pointer by writing mouse.x/y.
        case SDL_EVENT_MOUSE_MOTION: {
            float lx = 0, ly = 0;
            render::window_to_logical(e.motion.x, e.motion.y, lx, ly);
            mouse.x = static_cast<int>(lx);
            mouse.y = static_cast<int>(ly);
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            const bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            if (e.button.button == SDL_BUTTON_LEFT) mouse.left = down;
            if (e.button.button == SDL_BUTTON_MIDDLE) mouse.middle = down;
            if (e.button.button == SDL_BUTTON_RIGHT) mouse.right = down;
            break;
        }
        case SDL_EVENT_JOYSTICK_ADDED:
            if (!g_joystick) g_joystick = SDL_OpenJoystick(e.jdevice.which);
            break;
        case SDL_EVENT_JOYSTICK_REMOVED:
            if (g_joystick && SDL_GetJoystickID(g_joystick) == e.jdevice.which) {
                SDL_CloseJoystick(g_joystick);
                g_joystick = nullptr;
            }
            break;
        default: break;
    }
}

void press(int code) {
    if (code > 0 && code < kKeyCount) g_keys[code] = true;
}

void move_mouse(int x, int y, int buttons) {
    mouse.x = x, mouse.y = y;
    mouse.left = buttons & 1, mouse.right = buttons & 2, mouse.middle = buttons & 4;
}

// Fénix's do_events(), first half: warp the pointer if the game moved it, copy
// the keyboard state (so key() lags the events about to be read by a frame)
// and forget scan_code/ascii once that key is up.
void update() {
    if (g_last_mouse_x != -1 && (mouse.x != g_last_mouse_x || mouse.y != g_last_mouse_y)) {
        float wx = 0, wy = 0;
        if (SDL_RenderCoordinatesToWindow(render::renderer(), float(mouse.x), float(mouse.y), &wx, &wy) &&
            (SDL_GetWindowFlags(render::window()) & SDL_WINDOW_MOUSE_FOCUS))
            SDL_WarpMouseInWindow(render::window(), wx, wy);
    }

    int count = 0;
    const bool* state = SDL_GetKeyboardState(&count);
    g_keys.fill(false);
    for (const auto& [sdl, code] : kKeyMap)
        if (sdl < count && state[sdl]) g_keys[code] = true;
    if (scan_code != 0 && !key(scan_code)) scan_code = ascii = 0;
}

void finish() {
    g_last_mouse_x = mouse.x;
    g_last_mouse_y = mouse.y;
}

}  // namespace input
}  // namespace fx
