// The bytecode interpreter (see vm.hpp).
#include "fxi/vm.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <stdexcept>
#include <unordered_map>

#include "engine/fileio.hpp"
#include "engine/font.hpp"
#include "engine/graphics.hpp"
#include "engine/input.hpp"
#include "engine/journal.hpp"
#include "engine/render.hpp"
#include "engine/runtime.hpp"
#include "engine/text.hpp"
#include "fxi/sysprocs.hpp"

namespace fxi {

// --- Opcodes (pslang.h) ------------------------------------------------------------------

namespace {

enum : int32_t {
    MN_WORD = 0x100, MN_BYTE = 0x200, MN_STRING = 0x300, MN_FLOAT = 0x400, MN_UNSIGNED = 0x800,
    MN_END = 0x00, MN_RETURN = 0x01, MN_FRAME = 0x02, MN_DUP = 0x03, MN_PUSH = 0x84, MN_POP = 0x05,
    MN_SWITCH = 0x06, MN_CASE = 0x07, MN_CASE_R = 0x08, MN_CALL = 0x89, MN_SYSCALL = 0x8A, MN_PROC = 0x8B,
    MN_SYSPROC = 0x8C, MN_CLONE = 0x8D, MN_TYPE = 0x8E, MN_DEBUG = 0x0F, MN_INDEX = 0x90, MN_ARRAY = 0x91,
    MN_PRIVATE = 0x92, MN_LOCAL = 0x93, MN_GLOBAL = 0x94, MN_REMOTE = 0x95, MN_PTR = 0x16, MN_GET_PRIV = 0x97,
    MN_GET_LOCAL = 0x98, MN_GET_GLOBAL = 0x99, MN_GET_REMOTE = 0x9A, MN_JUMP = 0x9B, MN_JFALSE = 0x9C,
    MN_JTRUE = 0x9D, MN_JNOCASE = 0x9E, MN_NEG = 0x1F, MN_NOT = 0x20, MN_MUL = 0x21, MN_DIV = 0x22, MN_ADD = 0x23,
    MN_SUB = 0x24, MN_MOD = 0x25, MN_ROR = 0x26, MN_ROL = 0x27, MN_AND = 0x28, MN_OR = 0x29, MN_XOR = 0x2A,
    MN_EQ = 0x2B, MN_NE = 0x2C, MN_GT = 0x2D, MN_LT = 0x2E, MN_GTE = 0x2F, MN_LTE = 0x30, MN_POSTINC = 0xB1,
    MN_POSTDEC = 0xB2, MN_INC = 0xB3, MN_DEC = 0xB4, MN_LET = 0x35, MN_VARADD = 0x36, MN_VARSUB = 0x37,
    MN_VARMUL = 0x38, MN_VARDIV = 0x39, MN_VARMOD = 0x3A, MN_VARXOR = 0x3B, MN_VARAND = 0x3C, MN_VAROR = 0x3D,
    MN_VARROR = 0x3E, MN_VARROL = 0x3F, MN_CHRSTR = 0x41, MN_INT2STR = 0xC2, MN_FLOAT2STR = 0xC3,
    MN_CHR2STR = 0xC4, MN_LETNP = 0x45, MN_INT2FLOAT = 0xD0, MN_FLOAT2INT = 0xD1, MN_POINTER2STR = 0xF5,
    MN_POINTER2BOL = 0xF6, MN_STR2INT = 0xF7, MN_STR2FLOAT = 0xF8, MN_SENTENCE = 0xFF,
    // Only in 0.92/0.93 (numbers of this file's own): logical NOT, AND, OR and
    // XOR (0.84's work on bits, as 0.92's BNOT...), jumps that test the whole
    // value (0.84's look at bit 0) and the two that keep it on the stack.
    MN_LNOT = 0x46, MN_LAND = 0x47, MN_LOR = 0x48, MN_LXOR = 0x49,
    MN_JZ = 0xCA, MN_JNZ = 0xCB, MN_JTFALSE = 0xCC, MN_JTTRUE = 0xCD,
    // BennuGD's STRI2CHR: the character at a position of a string, as a number
    // (0.92's CHRSTR in the same place gives a one-character string).
    MN_STRI2CHR = 0x4A,
};

// A Fénix 0.92/0.93 instruction (DCB 0x0600) as one of the above: the same up
// to JTRUE, two places further on from NEG to LETNP, with the differences
// above. Sizes and signs follow 0.92's i_main.c, which reads words and bytes
// signed unless MN_UNSIGNED says otherwise; what this loop would read
// differently (or does not have) gets a number no case takes. BennuGD's
// (`bennu`) are the same but for STRI2CHR.
int32_t from_0600(int32_t op, bool bennu) {
    constexpr int32_t kNone = 0x10000;
    const int32_t base = op & 0x7f, type = op & 0x700;
    const bool uns = (op & MN_UNSIGNED) != 0;
    switch (base) {
        case 0x1c: return MN_JZ;
        case 0x1d: return MN_JNZ;
        case 0x1e: return MN_JTFALSE;
        case 0x1f: return MN_JTTRUE;
        case 0x20: return MN_JNOCASE;
        case 0x43: return bennu ? MN_STRI2CHR : MN_CHRSTR;
        case 0x22: return type == MN_FLOAT ? MN_NOT | MN_FLOAT : MN_LNOT;
        case 0x2a: return MN_LAND;
        case 0x2b: return MN_LOR;
        case 0x2c: return MN_LXOR;
        case 0x48: return MN_NOT;
        case 0x49: return MN_AND;
        case 0x4a: return MN_OR;
        case 0x4b: return MN_XOR;
    }
    int32_t b84;
    if (base <= 0x1b) b84 = base;
    else if ((base >= 0x21 && base <= 0x41) || (base >= 0x43 && base <= 0x47)) b84 = base - 2;
    else if (base == 0x50 || base == 0x51 || (base >= 0x75 && base <= 0x78) || base == 0x7f) b84 = base;
    else return kNone | op;
    const int32_t out = b84 | (op & 0x780), k = out & 0xff, plain = out & ~MN_UNSIGNED;
    if (!uns && type != MN_WORD && type != MN_BYTE) return out;
    const auto is = [k](std::initializer_list<int32_t> l) { return std::find(l.begin(), l.end(), k) != l.end(); };
    if (is({MN_PUSH, MN_POP, MN_INDEX, MN_ARRAY, MN_PRIVATE, MN_LOCAL, MN_GLOBAL, MN_REMOTE, MN_LET, MN_LETNP, MN_INC,
            MN_DEC}))
        return plain;  // addresses and stores: no sign
    if (type == MN_WORD) {
        if (k == MN_PTR || k == MN_GET_REMOTE) return plain;  // signed and unsigned there as here
        if (is({MN_GET_PRIV, MN_GET_LOCAL, MN_GET_GLOBAL})) return uns ? plain : kNone | op;
        if (!uns && is({MN_POSTINC, MN_POSTDEC, MN_VARADD, MN_VARSUB, MN_VARMUL, MN_VARDIV, MN_VARMOD, MN_VAROR,
                        MN_VARXOR, MN_VARAND, MN_VARROR, MN_VARROL}))
            return out;
        return kNone | op;
    }
    if (type == MN_BYTE) return uns ? plain : kNone | op;  // unsigned here
    if (is({MN_GT, MN_LT, MN_GTE, MN_LTE})) return out;
    if (is({MN_GET_PRIV, MN_GET_LOCAL, MN_GET_GLOBAL, MN_GET_REMOTE, MN_PTR, MN_ADD, MN_SUB, MN_MUL, MN_NEG, MN_EQ,
            MN_NE, MN_POSTINC, MN_POSTDEC, MN_VARADD, MN_VARSUB, MN_VARMUL, MN_VAROR, MN_VARXOR, MN_VARAND,
            MN_VARROL}))
        return plain;
    return kNone | op;
}

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error(what); }

float as_float(int32_t v) { return std::bit_cast<float>(v); }
int32_t from_float(float f) { return std::bit_cast<int32_t>(f); }

// sprintf("%f") without the zeros at the end (string_ftoa()).
std::string float_text(float f) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%f", static_cast<double>(f));
    std::string s = buf;
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s.empty() ? "0" : s;
}

Vm* g_vm = nullptr;
std::unique_ptr<Vm> g_owned;

}  // namespace

Vm& vm() { return *g_vm; }
void set_vm(std::unique_ptr<Vm> v) {
    g_owned = std::move(v);
    g_vm = g_owned.get();
}

// --- Text ---------------------------------------------------------------------------------

std::string to_utf8(const std::string& latin1) {
    std::string out;
    out.reserve(latin1.size());
    for (unsigned char c : latin1) {
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else {
            out += static_cast<char>(0xc0 | c >> 6);
            out += static_cast<char>(0x80 | (c & 0x3f));
        }
    }
    return out;
}

std::string to_latin1(const std::string& utf8) {
    std::string out;
    for (size_t i = 0; i < utf8.size();) {
        const char32_t cp = fx::next_code_point(utf8, i);
        out += cp < 256 ? static_cast<char>(cp) : '?';
    }
    return out;
}

// --- Strings ------------------------------------------------------------------------------

void Strings::load(const std::vector<std::string>& literals) {
    text_ = literals;
    literals_ = literals.size();
    uses_.assign(literals.size(), 2);  // never discarded (string_load())
    live_.assign(literals.size(), true);
    free_.clear();
}

const std::string& Strings::get(int id) const {
    static const std::string none;
    return id >= 0 && static_cast<size_t>(id) < text_.size() && live_[id] ? text_[id] : none;
}

void Strings::use(int id) {
    if (id >= 0 && static_cast<size_t>(id) < uses_.size() && live_[id]) ++uses_[id];
}

void Strings::discard(int id) {
    if (id <= 0 || static_cast<size_t>(id) >= uses_.size() || !live_[id] || uses_[id] == 0) return;
    if (--uses_[id] > 0 || static_cast<size_t>(id) < literals_) return;
    live_[id] = false;
    std::string().swap(text_[id]);
    free_.push_back(id);
}

int Strings::make(std::string text) {
    int id;
    if (!free_.empty()) {
        id = free_.back();
        free_.pop_back();
        text_[id] = std::move(text);
        uses_[id] = 0;
        live_[id] = true;
    } else {
        id = static_cast<int>(text_.size());
        text_.push_back(std::move(text));
        uses_.push_back(0);
        live_.push_back(true);
    }
    return id;
}

int Strings::make_used(std::string text) {
    const int id = make(std::move(text));
    use(id);
    return id;
}

// --- Predefined variables -----------------------------------------------------------------

enum class Vm::Field : uint8_t {
    Raw,
    // locals
    Id, Type, Status, BoxX0, BoxY0, BoxX1, BoxY1, Father, Son, Smallbro, Bigbro, Priority, Ctype, X, Y, Z, Graph,
    Flags, Size, Angle, Region, File, Resolution, Alpha, SizeX, SizeY,
    // globals
    MouseX, MouseY, MouseGraph, MouseFile, MouseZ, MouseAngle, MouseSize, MouseFlags, MouseRegion, MouseLeft,
    MouseMiddle, MouseRight, ScrollX0, ScrollY0, ScrollX1, ScrollY1, ScrollZ, ScrollCamera, ScrollRatio,
    ScrollSpeed, ScrollRegion1, ScrollRegion2, ScrollFlags1, ScrollFlags2, Timer, TextZ, Ascii, ScanCode,
    RestoreType, DumpType, Fps, GraphMode, AlphaSteps, SoundFreq, SoundMode, FullScreen, FileinfoPath,
    FileinfoName, FileinfoDirectory, FileinfoHidden, FileinfoReadonly, FileinfoSize, FileinfoCreated,
    FileinfoModified, Fading,
};

// A string global the runtime keeps as std::string (fileinfo.name...): the id
// the program sees, made again whenever the runtime's text changes.
struct Vm::GlobalString {
    std::string text;
    int id = -1;
};

namespace {

size_t type_size(const Dcb& dcb, const TypeDef& t, int chunk = 0);

size_t struct_size(const Dcb& dcb, uint32_t varspace) {
    size_t size = 0;
    if (varspace >= dcb.varspaces.size()) return 0;
    for (const Var& v : dcb.varspaces[varspace]) size = std::max(size, v.offset + type_size(dcb, v.type));
    return size;
}

size_t type_size(const Dcb& dcb, const TypeDef& t, int chunk) {
    if (chunk >= 6) return 0;
    switch (t.base[chunk]) {
        case T_DWORD: case T_FLOAT: case T_STRING: case T_POINTER: return 4;
        case T_WORD: return 2;
        case T_BYTE: return 1;
        case T_ARRAY: return t.count[chunk] * type_size(dcb, t, chunk + 1);
        case T_STRUCT: return struct_size(dcb, t.members);
        default: return 0;
    }
}

// Calls f(name, offset, index) for every dword of the variables named in
// `wanted` ("MOUSE.X", "SCROLL.X0" with index 0..9, "TIMER" with 0..9...).
template <class F>
void flatten(const Dcb& dcb, const std::vector<Var>& vars, uint32_t base, const std::string& prefix,
             const std::vector<std::string>& wanted, F&& f, int index = -1) {
    for (const Var& v : vars) {
        const std::string name = prefix + dcb.name_of(v.id);
        bool interesting = false;
        for (const std::string& w : wanted)
            if (w == name || w.starts_with(name + ".")) interesting = true;
        if (!interesting) continue;
        const TypeDef& t = v.type;
        int chunk = 0;
        uint32_t elements = 1;
        while (chunk < 6 && t.base[chunk] == T_ARRAY) elements *= t.count[chunk++];
        if (chunk >= 6) continue;
        const bool array = elements > 1 || t.base[0] == T_ARRAY;
        if (t.base[chunk] == T_STRUCT) {
            const size_t size = struct_size(dcb, t.members);
            for (uint32_t e = 0; e < elements; ++e)
                flatten(dcb, dcb.varspaces[t.members], base + v.offset + static_cast<uint32_t>(e * size), name + ".",
                        wanted, f, array ? static_cast<int>(e) : index);
        } else if (t.base[chunk] == T_DWORD || t.base[chunk] == T_STRING || t.base[chunk] == T_POINTER) {
            for (uint32_t e = 0; e < elements; ++e) f(name, base + v.offset + 4 * e, array ? static_cast<int>(e) : index);
        }
    }
}

}  // namespace

void Vm::map_fields() {
    using F = Vm::Field;
    static const std::unordered_map<std::string, F> kLocals = {
        {"RESERVED.PROCESS_ID", F::Id}, {"ID", F::Id}, {"RESERVED.PROCESS_TYPE", F::Type}, {"RESERVED.STATUS", F::Status},
        {"RESERVED.BOX_X0", F::BoxX0}, {"RESERVED.BOX_Y0", F::BoxY0}, {"RESERVED.BOX_X1", F::BoxX1},
        {"RESERVED.BOX_Y1", F::BoxY1}, {"FATHER", F::Father}, {"SON", F::Son}, {"SMALLBRO", F::Smallbro},
        {"BIGBRO", F::Bigbro}, {"PRIORITY", F::Priority}, {"CTYPE", F::Ctype}, {"X", F::X}, {"Y", F::Y},
        {"Z", F::Z}, {"GRAPH", F::Graph}, {"FLAGS", F::Flags}, {"SIZE", F::Size}, {"ANGLE", F::Angle},
        {"REGION", F::Region}, {"FILE", F::File}, {"RESOLUTION", F::Resolution}, {"ALPHA", F::Alpha},
        {"SIZE_X", F::SizeX}, {"SIZE_Y", F::SizeY},
    };
    static const std::unordered_map<std::string, F> kGlobals = {
        {"MOUSE.X", F::MouseX}, {"MOUSE.Y", F::MouseY}, {"MOUSE.GRAPH", F::MouseGraph}, {"MOUSE.FILE", F::MouseFile},
        {"MOUSE.Z", F::MouseZ}, {"MOUSE.ANGLE", F::MouseAngle}, {"MOUSE.SIZE", F::MouseSize},
        {"MOUSE.FLAGS", F::MouseFlags}, {"MOUSE.REGION", F::MouseRegion}, {"MOUSE.LEFT", F::MouseLeft},
        {"MOUSE.MIDDLE", F::MouseMiddle}, {"MOUSE.RIGHT", F::MouseRight}, {"SCROLL.X0", F::ScrollX0},
        {"SCROLL.Y0", F::ScrollY0}, {"SCROLL.X1", F::ScrollX1}, {"SCROLL.Y1", F::ScrollY1}, {"SCROLL.Z", F::ScrollZ},
        {"SCROLL.CAMERA", F::ScrollCamera}, {"SCROLL.RATIO", F::ScrollRatio}, {"SCROLL.SPEED", F::ScrollSpeed},
        {"SCROLL.REGION1", F::ScrollRegion1}, {"SCROLL.REGION2", F::ScrollRegion2},
        {"SCROLL.FLAGS1", F::ScrollFlags1}, {"SCROLL.FLAGS2", F::ScrollFlags2}, {"TIMER", F::Timer},
        {"TEXT_Z", F::TextZ}, {"FADING", F::Fading}, {"ASCII", F::Ascii}, {"SCAN_CODE", F::ScanCode}, {"RESTORE_TYPE", F::RestoreType},
        {"DUMP_TYPE", F::DumpType}, {"FPS", F::Fps}, {"GRAPH_MODE", F::GraphMode}, {"ALPHA_STEPS", F::AlphaSteps},
        {"SOUND_FREQ", F::SoundFreq}, {"SOUND_MODE", F::SoundMode}, {"FULL_SCREEN", F::FullScreen},
        {"FILEINFO.PATH", F::FileinfoPath}, {"FILEINFO.NAME", F::FileinfoName},
        {"FILEINFO.DIRECTORY", F::FileinfoDirectory}, {"FILEINFO.HIDDEN", F::FileinfoHidden},
        {"FILEINFO.READONLY", F::FileinfoReadonly}, {"FILEINFO.SIZE", F::FileinfoSize},
        {"FILEINFO.CREATED", F::FileinfoCreated}, {"FILEINFO.MODIFIED", F::FileinfoModified},
    };
    std::vector<std::string> wanted;
    for (const auto& [name, f] : kLocals) wanted.push_back(name);
    local_fields_.assign((dcb_.locals.size() + 3) / 4, F::Raw);
    flatten(dcb_, dcb_.locvars, 0, "", wanted, [&](const std::string& name, uint32_t offset, int) {
        if (auto it = kLocals.find(name); it != kLocals.end() && offset / 4 < local_fields_.size() && offset % 4 == 0)
            local_fields_[offset / 4] = it->second;
    });
    wanted.clear();
    for (const auto& [name, f] : kGlobals) wanted.push_back(name);
    global_fields_.assign((globals_.size() + 3) / 4, F::Raw);
    global_index_.assign(global_fields_.size(), 0);
    flatten(dcb_, dcb_.glovars, 0, "", wanted, [&](const std::string& name, uint32_t offset, int index) {
        if (auto it = kGlobals.find(name); it != kGlobals.end() && offset / 4 < global_fields_.size() && offset % 4 == 0) {
            global_fields_[offset / 4] = it->second;
            global_index_[offset / 4] = std::max(index, 0);
        }
    });
    global_strings_.resize(4);
    if (dcb_.locvars.empty() || dcb_.glovars.empty()) map_fixed_fields();
}

// Programs compiled without names (the 2003 demos) get Fénix 0.83's fixed
// layout (offsets.h of 0.83b).
void Vm::map_fixed_fields() {
    using F = Vm::Field;
    const auto local = [&](uint32_t off, F f) {
        if (off / 4 < local_fields_.size()) local_fields_[off / 4] = f;
    };
    const auto global = [&](uint32_t off, F f, int index = 0) {
        if (off / 4 < global_fields_.size()) global_fields_[off / 4] = f, global_index_[off / 4] = index;
    };
    if (dcb_.locvars.empty()) {
        const F locals[] = {F::Father, F::Son, F::Smallbro, F::Bigbro, F::Priority, F::Ctype};
        local(0, F::Id), local(8, F::Type), local(16, F::Status);
        local(48, F::BoxX0), local(52, F::BoxY0), local(56, F::BoxX1), local(60, F::BoxY1);
        for (uint32_t k = 0; k < std::size(locals); ++k) local(64 + 4 * k, locals[k]);
        const F coords[] = {F::X, F::Y, F::Z, F::Graph, F::Flags, F::Size, F::Angle, F::Region, F::File};
        for (uint32_t k = 0; k < std::size(coords); ++k) local(92 + 4 * k, coords[k]);
        local(140, F::Resolution), local(144, F::Alpha), local(148, F::SizeX), local(152, F::SizeY);
    }
    if (dcb_.glovars.empty()) {
        const F mouse[] = {F::MouseX, F::MouseY, F::MouseGraph, F::MouseFile, F::MouseZ, F::MouseAngle,
                           F::MouseSize, F::MouseFlags, F::MouseRegion, F::MouseLeft, F::MouseMiddle, F::MouseRight};
        for (uint32_t k = 0; k < std::size(mouse); ++k) global(4 * k, mouse[k]);
        const F scroll[] = {F::ScrollX0, F::ScrollY0, F::ScrollX1, F::ScrollY1, F::ScrollZ, F::ScrollCamera,
                            F::ScrollRatio, F::ScrollSpeed, F::ScrollRegion1, F::ScrollRegion2, F::ScrollFlags1,
                            F::ScrollFlags2};
        for (int n = 0; n < 10; ++n)
            for (uint32_t k = 0; k < std::size(scroll); ++k) global(48 + 80 * n + 4 * k, scroll[k], n);
        for (int n = 0; n < 10; ++n) global(912 + 4 * n, F::Timer, n);
        global(952, F::TextZ), global(956, F::Fading), global(964, F::Ascii), global(968, F::ScanCode);
        global(980, F::RestoreType), global(984, F::DumpType), global(1392, F::Fps), global(1412, F::SoundFreq);
        global(1416, F::SoundMode), global(1420, F::GraphMode), global(1424, F::FullScreen), global(1636, F::AlphaSteps);
    }
}

int32_t Vm::get_field(Instance& i, Field f) {
    switch (f) {
        case Field::Id: return i.id();
        case Field::Type: return i.proc();
        case Field::Status: return static_cast<int32_t>(i.status());
        case Field::BoxX0: return i.box.x0;
        case Field::BoxY0: return i.box.y0;
        case Field::BoxX1: return i.box.x1;
        case Field::BoxY1: return i.box.y1;
        case Field::Father: return i.father;
        case Field::Son: return i.son;
        case Field::Smallbro: return i.smallbro;
        case Field::Bigbro: return i.bigbro;
        case Field::Priority: return i.priority;
        case Field::Ctype: return i.ctype;
        case Field::X: return i.x;
        case Field::Y: return i.y;
        case Field::Z: return i.z;
        case Field::Graph: return i.graph;
        case Field::Flags: return i.flags;
        case Field::Size: return i.size;
        case Field::Angle: return i.angle;
        case Field::Region: return i.region;
        case Field::File: return i.file;
        case Field::Resolution: return i.resolution;
        case Field::Alpha: return i.alpha;
        case Field::SizeX: return i.size_x;
        case Field::SizeY: return i.size_y;
        default: return 0;
    }
}

void Vm::set_field(Instance& i, Field f, int32_t v) {
    switch (f) {
        case Field::BoxX0: i.box.x0 = v; break;
        case Field::BoxY0: i.box.y0 = v; break;
        case Field::BoxX1: i.box.x1 = v; break;
        case Field::BoxY1: i.box.y1 = v; break;
        case Field::Father: i.father = v; break;
        case Field::Son: i.son = v; break;
        case Field::Smallbro: i.smallbro = v; break;
        case Field::Bigbro: i.bigbro = v; break;
        case Field::Priority: i.priority = v; break;
        case Field::Ctype: i.ctype = v; break;
        case Field::X: i.x = v; break;
        case Field::Y: i.y = v; break;
        case Field::Z: i.z = v; break;
        case Field::Graph: i.graph = v; break;
        case Field::Flags: i.flags = v; break;
        case Field::Size: i.size = v; break;
        case Field::Angle: i.angle = v; break;
        case Field::Region: i.region = v; break;
        case Field::File: i.file = v; break;
        case Field::Resolution: i.resolution = v; break;
        case Field::Alpha: i.alpha = v; break;
        case Field::SizeX: i.size_x = v; break;
        case Field::SizeY: i.size_y = v; break;
        default: break;  // the id, type and status are the runtime's to change
    }
}

int32_t Vm::get_global_field(uint32_t offset, Field f) {
    const int n = global_index_[offset / 4];
    fx::ScrollInfo& s = fx::scroll[n < 10 ? n : 0];
    const auto text = [&](int k, const std::string& now) {
        GlobalString& g = global_strings_[k];
        if (g.id < 0 || g.text != now) {
            if (g.id >= 0) strings.discard(g.id);
            g.text = now;
            g.id = strings.make_used(to_latin1(now));
        }
        return g.id;
    };
    switch (f) {
        case Field::MouseX: return fx::mouse.x;
        case Field::MouseY: return fx::mouse.y;
        case Field::MouseGraph: return fx::mouse.graph;
        case Field::MouseFile: return fx::mouse.file;
        case Field::MouseZ: return fx::mouse.z;
        case Field::MouseAngle: return fx::mouse.angle;
        case Field::MouseSize: return fx::mouse.size;
        case Field::MouseFlags: return fx::mouse.flags;
        case Field::MouseRegion: return fx::mouse.region;
        case Field::MouseLeft: return fx::mouse.left;
        case Field::MouseMiddle: return fx::mouse.middle;
        case Field::MouseRight: return fx::mouse.right;
        case Field::ScrollX0: return s.x0;
        case Field::ScrollY0: return s.y0;
        case Field::ScrollX1: return s.x1;
        case Field::ScrollY1: return s.y1;
        case Field::ScrollZ: return s.z;
        case Field::ScrollCamera: return s.camera;
        case Field::ScrollRatio: return s.ratio;
        case Field::ScrollSpeed: return s.speed;
        case Field::ScrollRegion1: return s.region1;
        case Field::ScrollRegion2: return s.region2;
        case Field::ScrollFlags1: return s.flags1;
        case Field::ScrollFlags2: return s.flags2;
        case Field::Timer: return fx::timer[n < 10 ? n : 0];
        case Field::TextZ: return fx::text_z;
        case Field::Ascii: return fx::ascii;
        case Field::ScanCode: return fx::scan_code;
        case Field::RestoreType: return fx::restore_type;
        case Field::DumpType: return fx::dump_type;
        case Field::Fps: return fx::fps;
        case Field::GraphMode: return fx::graph_mode;
        case Field::AlphaSteps: return fx::alpha_steps;
        case Field::SoundFreq: return fx::sound_freq;
        case Field::SoundMode: return fx::sound_mode;
        case Field::FullScreen: return fx::full_screen;
        case Field::FileinfoPath: return text(0, fx::fileinfo.path);
        case Field::FileinfoName: return text(1, fx::fileinfo.name);
        case Field::FileinfoDirectory: return fx::fileinfo.directory;
        case Field::FileinfoHidden: return fx::fileinfo.hidden;
        case Field::FileinfoReadonly: return fx::fileinfo.readonly;
        case Field::FileinfoSize: return fx::fileinfo.size;
        case Field::FileinfoCreated: return text(2, "");
        case Field::FileinfoModified: return text(3, "");
        case Field::Fading: return fx::fading() ? 1 : 0;
        default: return 0;
    }
}

void Vm::set_global_field(uint32_t offset, Field f, int32_t v) {
    const int n = global_index_[offset / 4];
    fx::ScrollInfo& s = fx::scroll[n < 10 ? n : 0];
    switch (f) {
        case Field::MouseX: fx::mouse.x = v; break;
        case Field::MouseY: fx::mouse.y = v; break;
        case Field::MouseGraph: fx::mouse.graph = v; break;
        case Field::MouseFile: fx::mouse.file = v; break;
        case Field::MouseZ: fx::mouse.z = v; break;
        case Field::MouseAngle: fx::mouse.angle = v; break;
        case Field::MouseSize: fx::mouse.size = v; break;
        case Field::MouseFlags: fx::mouse.flags = v; break;
        case Field::MouseRegion: fx::mouse.region = v; break;
        case Field::MouseLeft: fx::mouse.left = v != 0; break;
        case Field::MouseMiddle: fx::mouse.middle = v != 0; break;
        case Field::MouseRight: fx::mouse.right = v != 0; break;
        case Field::ScrollX0: s.x0 = v; break;
        case Field::ScrollY0: s.y0 = v; break;
        case Field::ScrollX1: s.x1 = v; break;
        case Field::ScrollY1: s.y1 = v; break;
        case Field::ScrollZ: s.z = v; break;
        case Field::ScrollCamera: s.camera = v; break;
        case Field::ScrollRatio: s.ratio = v; break;
        case Field::ScrollSpeed: s.speed = v; break;
        case Field::ScrollRegion1: s.region1 = v; break;
        case Field::ScrollRegion2: s.region2 = v; break;
        case Field::ScrollFlags1: s.flags1 = v; break;
        case Field::ScrollFlags2: s.flags2 = v; break;
        case Field::Timer: fx::timer[n < 10 ? n : 0] = v; break;
        case Field::TextZ: fx::text_z = v; break;
        case Field::Ascii: fx::ascii = v; break;
        case Field::ScanCode: fx::scan_code = v; break;
        // Fénix 0.83 drew the whole screen every frame (no dirty zones), whatever these said.
        case Field::RestoreType: fx::restore_type = dcb_.version < 0x0100 ? 1 : v; break;
        case Field::DumpType: fx::dump_type = dcb_.version < 0x0100 ? 1 : v; break;
        case Field::Fps: fx::fps = v; break;
        case Field::GraphMode: fx::graph_mode = v; break;
        case Field::AlphaSteps: fx::alpha_steps = v; break;
        case Field::SoundFreq: fx::sound_freq = v; break;
        case Field::SoundMode: fx::sound_mode = v; break;
        case Field::FullScreen: fx::full_screen = v != 0; break;
        default: break;  // fileinfo is the runtime's
    }
}

// --- The machine --------------------------------------------------------------------------

Vm::Vm(Dcb dcb)
    : dcb_(std::move(dcb)),
      fenix093_((dcb_.version & 0xff00) == 0x0600),
      bennu_((dcb_.version & 0xff00) == 0x0700),
      stop_killed_(fenix093_ || bennu_) {
    if (fenix093_ || bennu_)
        for (ProcDef& p : dcb_.procs)
            for (size_t k = 0; k < p.code.size();) {
                const int32_t op = p.code[k];
                p.code[k] = from_0600(op, bennu_);
                k += op & 0x80 ? 2 : 1;
            }
    globals_ = dcb_.globals;
    globals_.resize(globals_.size() + 4);
    strings.load(dcb_.strings);
    slots_.assign(kSlots, Slot{});
    stack.assign(16384, 0);
    map_fields();
    // The runtime's globals start as the program's (scroll z, text_z...).
    for (size_t k = 0; k < global_fields_.size(); ++k)
        if (global_fields_[k] != Field::Raw && 4 * k + 4 <= dcb_.globals.size()) {
            int32_t v;
            std::memcpy(&v, dcb_.globals.data() + 4 * k, 4);
            set_global_field(static_cast<uint32_t>(4 * k), global_fields_[k], v);
        }
}

Vm::~Vm() = default;

std::string Vm::scan() const {
    std::string out;
    for (const ProcDef& p : dcb_.procs) {
        bool frame = false, clone = false;
        for (size_t k = 0; k < p.code.size(); k += p.code[k] & 0x80 ? 2 : 1) {
            frame |= p.code[k] == MN_FRAME;
            clone |= p.code[k] == MN_CLONE;
        }
        const bool function = (p.flags & kFunction) && (fenix093_ || bennu_);
        const bool in_place = fenix093_ && !(p.flags & (kUsesFrame | kUsesLocals | kUsesPublics));
        if ((function && frame) || clone)
            out += p.name + (function ? " (FUNCTION)" : "") + (in_place ? " (en el lugar)" : "") + (frame ? " FRAME" : "") +
                   (clone ? " CLONE" : "") + "\n";
    }
    // Arrays of strings: save() writes only their first one (save_type()).
    const std::function<void(const Var&, const std::string&, int)> string_arrays = [&](const Var& v, const std::string& where,
                                                                                int depth) {
        const std::string name = where + dcb_.name_of(v.id);
        uint32_t count = 1;
        int n = 0;
        while (n < TypeDef::kChunks && v.type.base[n] == T_ARRAY) count *= v.type.count[n++];
        if (n >= TypeDef::kChunks) return;
        if (v.type.base[n] == T_STRING && count > 1) out += name + "[" + std::to_string(count) + "] STRING\n";
        if (v.type.base[n] == T_STRUCT && depth < 8 && v.type.members < dcb_.varspaces.size())
            for (const Var& m : dcb_.varspaces[v.type.members]) string_arrays(m, name + ".", depth + 1);
    };
    for (const Var& v : dcb_.glovars) string_arrays(v, "GLOBAL ", 0);
    for (const Var& v : dcb_.locvars) string_arrays(v, "LOCAL ", 0);
    for (const ProcDef& p : dcb_.procs)
        for (const Var& v : p.vars) string_arrays(v, p.name + " ", 0);
    return out + std::to_string(dcb_.procs.size()) + " procesos\n";
}

int Vm::proc_of(fx::TypeId t) const {
    const auto* p = static_cast<const ProcDef*>(t);
    if (dcb_.procs.empty() || p < dcb_.procs.data() || p >= dcb_.procs.data() + dcb_.procs.size()) return -1;
    return static_cast<int>(p - dcb_.procs.data());
}

Instance* Vm::instance(int id) const {
    fx::Process* p = fx::scheduler().find_instance(id);
    return p && proc_of(p->type()) >= 0 ? static_cast<Instance*>(p) : nullptr;
}

void Vm::start(const std::vector<std::string>& args) {
    // ARGV[n] and ARGC, as fxi's main() fills them, and 0.92's FXI_OS or BennuGD's
// OS_ID (0: Windows).
    uint32_t argv_at = 0, argc_at = 0;
    for (const Var& v : dcb_.glovars) {
        if (dcb_.name_of(v.id) == "ARGV") argv_at = v.offset;
        if (dcb_.name_of(v.id) == "ARGC") argc_at = v.offset;
        if (dcb_.name_of(v.id) == "FXI_OS" || dcb_.name_of(v.id) == "OS_ID") set_global32(v.offset, 0);
    }
    if (dcb_.glovars.empty()) argc_at = 1428, argv_at = 1432;  // 0.83's fixed places
    if (dcb_.version < 0x0100) fx::restore_type = fx::dump_type = 1;  // whole frames, as 0.83 drew
    fx::fonts().set_own_palettes(fenix093_ || bennu_);
    const size_t n = std::min<size_t>(args.size(), 32);
    // In use, like any string a variable holds: otherwise the first expression
    // that reads one (and lets it go) frees it, and the next one finds it empty.
    for (size_t k = 0; k < n && argv_at; ++k)
        set_global32(argv_at + static_cast<uint32_t>(4 * k), strings.make_used(args[k]));
    if (argc_at) set_global32(argc_at, static_cast<int32_t>(n) - 1);
    fx::scheduler().create_as(std::make_unique<Instance>(*this, 0), type_of(0));
}

int Vm::take_slot(Instance* i, std::vector<uint8_t>* privates) {
    int s;
    if (!free_slots_.empty()) {
        s = free_slots_.back();
        free_slots_.pop_back();
    } else {
        static int next = 1;  // slot 0 left out: no address is ever the base itself
        if (next >= static_cast<int>(kSlots)) fail("Demasiados procesos a la vez");
        s = next++;
    }
    slots_[s] = {i, privates};
    return s;
}

void Vm::free_slot(int s) {
    slots_[s] = {};
    free_slots_.insert(free_slots_.begin(), s);  // the oldest free slot is taken first
}

// Bytes behind an address, nullptr when it points nowhere (then reads give 0
// and writes are lost, where Fénix would have touched whatever was there).
uint8_t* Vm::raw(uint32_t a, size_t width) {
    std::vector<uint8_t>* mem = nullptr;
    uint32_t off = 0;
    if (a >= kPrivateBase && a < kPrivateBase + (kSlots << kSlotBits)) {
        mem = slots_[(a - kPrivateBase) >> kSlotBits].privates;
        off = a & ((1u << kSlotBits) - 1);
    } else if (a >= kLocalBase && a < kLocalBase + (kSlots << kSlotBits)) {
        if (Instance* i = slots_[(a - kLocalBase) >> kSlotBits].instance) mem = &i->locals;
        off = a & ((1u << kSlotBits) - 1);
    } else if (a >= kGlobalBase && a < kLocalBase) {
        mem = &globals_;
        off = a - kGlobalBase;
    } else if (a >= kHeapBase && (a - kHeapBase) / kHeapBlock < heap_.size()) {
        mem = &heap_[(a - kHeapBase) / kHeapBlock];
        off = (a - kHeapBase) % kHeapBlock;
    }
    if (!mem || off + width > mem->size()) return nullptr;
    return mem->data() + off;
}

uint32_t Vm::heap_alloc(size_t size) {
    if (size == 0 || size > kHeapBlock) return 0;
    size_t block = 0;
    while (block < heap_.size() && !heap_[block].empty()) ++block;
    if (block >= (0x100000000ull - kHeapBase) / kHeapBlock) return 0;
    if (block == heap_.size()) heap_.emplace_back();
    heap_[block].assign(size, 0);
    return kHeapBase + static_cast<uint32_t>(block) * kHeapBlock;
}

void Vm::heap_free(uint32_t a) {
    if (a < kHeapBase || (a - kHeapBase) % kHeapBlock != 0) return;
    const size_t block = (a - kHeapBase) / kHeapBlock;
    if (block < heap_.size()) std::vector<uint8_t>().swap(heap_[block]);
}

int32_t Vm::local32(Instance& i, uint32_t off) {
    if (off % 4 == 0 && off / 4 < local_fields_.size() && local_fields_[off / 4] != Field::Raw)
        return get_field(i, local_fields_[off / 4]);
    int32_t v = 0;
    if (off + 4 <= i.locals.size()) std::memcpy(&v, i.locals.data() + off, 4);
    return v;
}

void Vm::set_local32(Instance& i, uint32_t off, int32_t v) {
    if (off % 4 == 0 && off / 4 < local_fields_.size() && local_fields_[off / 4] != Field::Raw)
        return set_field(i, local_fields_[off / 4], v);
    if (off + 4 <= i.locals.size()) std::memcpy(i.locals.data() + off, &v, 4);
}

int32_t Vm::global32(uint32_t off) {
    if (off % 4 == 0 && off / 4 < global_fields_.size() && global_fields_[off / 4] != Field::Raw)
        return get_global_field(off, global_fields_[off / 4]);
    int32_t v = 0;
    if (off + 4 <= globals_.size()) std::memcpy(&v, globals_.data() + off, 4);
    return v;
}

void Vm::set_global32(uint32_t off, int32_t v) {
    if (off % 4 == 0 && off / 4 < global_fields_.size() && global_fields_[off / 4] != Field::Raw)
        return set_global_field(off, global_fields_[off / 4], v);
    if (off + 4 <= globals_.size()) std::memcpy(globals_.data() + off, &v, 4);
}

int32_t Vm::read32(uint32_t a) {
    const uint32_t off = a & ((1u << kSlotBits) - 1);
    if (a >= kLocalBase && a < kLocalBase + (kSlots << kSlotBits)) {
        Instance* i = slots_[(a - kLocalBase) >> kSlotBits].instance;
        return i ? local32(*i, off) : 0;
    }
    if (a >= kGlobalBase && a < kLocalBase) return global32(a - kGlobalBase);
    int32_t v = 0;
    if (const uint8_t* p = raw(a, 4)) std::memcpy(&v, p, 4);
    return v;
}

void Vm::write32(uint32_t a, int32_t v) {
    const uint32_t off = a & ((1u << kSlotBits) - 1);
    if (a >= kLocalBase && a < kLocalBase + (kSlots << kSlotBits)) {
        if (Instance* i = slots_[(a - kLocalBase) >> kSlotBits].instance) set_local32(*i, off, v);
        return;
    }
    if (a >= kGlobalBase && a < kLocalBase) return set_global32(a - kGlobalBase, v);
    if (uint8_t* p = raw(a, 4)) std::memcpy(p, &v, 4);
}

uint16_t Vm::read16(uint32_t a) {
    uint16_t v = 0;
    if (const uint8_t* p = raw(a, 2)) std::memcpy(&v, p, 2);
    return v;
}

void Vm::write16(uint32_t a, uint16_t v) {
    if (uint8_t* p = raw(a, 2)) std::memcpy(p, &v, 2);
}

uint8_t Vm::read8(uint32_t a) {
    const uint8_t* p = raw(a, 1);
    return p ? *p : 0;
}

void Vm::write8(uint32_t a, uint8_t v) {
    if (uint8_t* p = raw(a, 1)) *p = v;
}

// --- save() / load() (i_saveload.c) --------------------------------------------------------

TypeDef Vm::type_at(uint32_t a) {
    TypeDef t;
    const int chunks = bennu_ ? 8 : 6;
    for (int k = 0; k < chunks; ++k) t.base[k] = base_type(dcb_.version, read8(a + k));
    for (int k = 0; k < chunks; ++k) t.count[k] = static_cast<uint32_t>(read32(a + chunks + 4 * k));
    t.members = static_cast<uint32_t>(read32(a + chunks * 5));
    return t;
}

// savetype(): returns how far `address` moves, which for a string is 4 bytes
// even inside an array (so an array of strings only writes its first one, and
// what follows it is read from the wrong place: Fénix's own behaviour).
// BennuGD writes every string of the array.
size_t Vm::save_type(std::vector<uint8_t>& out, uint32_t a, const TypeDef& t) {
    uint32_t count = 1;
    int n = 0;
    while (n < TypeDef::kChunks && t.base[n] == T_ARRAY) count *= t.count[n++];
    if (n >= TypeDef::kChunks) return 0;
    const auto put = [&](const void* p, size_t size) {
        const auto* b = static_cast<const uint8_t*>(p);
        out.insert(out.end(), b, b + size);
    };
    switch (t.base[n]) {
        case T_FLOAT:
        case T_DWORD:
            for (uint32_t k = 0; k < count; ++k) {
                const int32_t v = read32(a + 4 * k);
                put(&v, 4);
            }
            return 4 * count;
        case T_WORD:
            for (uint32_t k = 0; k < count; ++k) {
                const uint16_t v = read16(a + 2 * k);
                put(&v, 2);
            }
            return 2 * count;
        case T_BYTE:
            for (uint32_t k = 0; k < count; ++k) out.push_back(read8(a + k));
            return count;
        case T_STRING: {
            // Fénix writes the first string of an array only (measured: the original
            // 0.84 writes PiX Pang 1.5's records.dat, 11 points and 11 names, in 48 bytes).
            const uint32_t n_strings = bennu_ ? count : 1;
            for (uint32_t k = 0; k < n_strings; ++k) {
                const std::string& s = string_at(a + 4 * k);
                const int32_t len = static_cast<int32_t>(s.size());
                put(&len, 4);
                put(s.data(), s.size());
            }
            return 4 * n_strings;
        }
        case T_STRUCT: {
            size_t total = 0;
            for (uint32_t k = 0; k < count && t.members < dcb_.varspaces.size(); ++k)
                for (const Var& v : dcb_.varspaces[t.members]) total += save_type(out, a + static_cast<uint32_t>(total), v.type);
            return total;
        }
        default: fail("No es posible grabar esta estructura");
    }
}

size_t Vm::load_type(const std::vector<uint8_t>& in, size_t& pos, uint32_t a, const TypeDef& t) {
    uint32_t count = 1;
    int n = 0;
    while (n < TypeDef::kChunks && t.base[n] == T_ARRAY) count *= t.count[n++];
    if (n >= TypeDef::kChunks) return 0;
    const auto take = [&](void* p, size_t size) {
        const size_t got = std::min(size, in.size() - std::min(pos, in.size()));
        if (got) std::memcpy(p, in.data() + pos, got);
        pos += got;
        return got == size;
    };
    switch (t.base[n]) {
        case T_FLOAT:
        case T_DWORD:
            for (uint32_t k = 0; k < count; ++k) {
                int32_t v = read32(a + 4 * k);
                if (take(&v, 4)) write32(a + 4 * k, v);
            }
            return 4 * count;
        case T_WORD:
            for (uint32_t k = 0; k < count; ++k) {
                uint16_t v = read16(a + 2 * k);
                if (take(&v, 2)) write16(a + 2 * k, v);
            }
            return 2 * count;
        case T_BYTE:
            for (uint32_t k = 0; k < count; ++k) {
                uint8_t v = read8(a + k);
                if (take(&v, 1)) write8(a + k, v);
            }
            return count;
        case T_STRING: {
            const uint32_t n_strings = bennu_ ? count : 1;
            for (uint32_t k = 0; k < n_strings; ++k) {
                int32_t len = 0;
                if (!take(&len, 4) || len < 0 || static_cast<size_t>(len) > in.size() - pos) break;
                std::string s(reinterpret_cast<const char*>(in.data() + pos), static_cast<size_t>(len));
                pos += static_cast<size_t>(len);
                strings.discard(read32(a + 4 * k));
                write32(a + 4 * k, strings.make_used(std::move(s)));
            }
            return 4 * n_strings;
        }
        case T_STRUCT: {
            size_t total = 0;
            for (uint32_t k = 0; k < count && t.members < dcb_.varspaces.size(); ++k)
                for (const Var& v : dcb_.varspaces[t.members])
                    total += load_type(in, pos, a + static_cast<uint32_t>(total), v.type);
            return total;
        }
        default: fail("No es posible recuperar esta estructura");
    }
}

std::vector<uint8_t> Vm::save_bytes(uint32_t address, uint32_t types, int count) {
    std::vector<uint8_t> out;
    for (int k = 0; k < count; ++k)
        address += static_cast<uint32_t>(save_type(out, address, type_at(types + static_cast<uint32_t>(typedef_size(dcb_.version) * k))));
    return out;
}

void Vm::load_bytes(uint32_t address, uint32_t types, int count, const std::vector<uint8_t>& data) {
    size_t pos = 0;
    for (int k = 0; k < count; ++k)
        address += static_cast<uint32_t>(load_type(data, pos, address, type_at(types + static_cast<uint32_t>(typedef_size(dcb_.version) * k))));
}

// --- Instances ----------------------------------------------------------------------------

Instance::Instance(Vm& vm, int proc) : vm_(vm), proc_(proc) {
    const ProcDef& def = vm.dcb_.procs[static_cast<size_t>(proc)];
    privates = def.privates;
    locals = vm.dcb_.locals;
    slot_ = vm.take_slot(this, &privates);
    // The predefined locals start as the program says (size = 100...).
    for (size_t k = 0; k < vm.local_fields_.size(); ++k) {
        const Vm::Field f = vm.local_fields_[k];
        if (f == Vm::Field::Raw || f <= Vm::Field::Bigbro || 4 * k + 4 > locals.size()) continue;
        int32_t v;
        std::memcpy(&v, locals.data() + 4 * k, 4);
        vm.set_field(*this, f, v);
    }
    for (uint32_t off : def.strings) vm.strings.use(vm.read32(vm.private_address(*this, off)));
    for (uint32_t off : vm.dcb_.local_strings) vm.strings.use(vm.read32(vm.local_address(*this, off)));
}

Instance::Instance(Vm& vm, const Instance& o, size_t resume_at)
    : vm_(vm), proc_(o.proc_), pc_(resume_at) {
    privates = o.privates;
    locals = o.locals;
    slot_ = vm.take_slot(this, &privates);
    priority = o.priority, ctype = o.ctype, x = o.x, y = o.y, z = o.z, graph = o.graph, flags = o.flags;
    size = o.size, angle = o.angle, region = o.region, file = o.file, resolution = o.resolution, alpha = o.alpha;
    size_x = o.size_x, size_y = o.size_y;
    for (uint32_t off : vm.dcb_.procs[static_cast<size_t>(proc_)].strings)
        vm.strings.use(vm.read32(vm.private_address(*this, off)));
    for (uint32_t off : vm.dcb_.local_strings) vm.strings.use(vm.read32(vm.local_address(*this, off)));
}

Instance::~Instance() {
    while (!calls_.empty()) leave_call();
    for (uint32_t off : vm_.dcb_.procs[static_cast<size_t>(proc_)].strings)
        vm_.strings.discard(vm_.read32(vm_.private_address(*this, off)));
    for (uint32_t off : vm_.dcb_.local_strings) vm_.strings.discard(vm_.read32(vm_.local_address(*this, off)));
    vm_.free_slot(slot_);
}

// fxi_get_id() with type 0: the instances that are not killed, in creation
// order, after the one returned last; 0 at the end or if that one is gone.
int Instance::next_any() {
    const auto& all = fx::scheduler().instances();
    size_t k = 0;
    if (id_scan_) {
        while (k < all.size() && !(all[k]->id() == id_scan_ && !all[k]->ended())) ++k;
        ++k;
    }
    for (; k < all.size(); ++k)
        if (all[k]->alive()) return id_scan_ = all[k]->id();
    return id_scan_ = 0;
}

void Instance::leave_call() {
    const Call& c = calls_.back();
    for (uint32_t off : vm_.dcb_.procs[static_cast<size_t>(c.proc)].strings)
        vm_.strings.discard(vm_.read32(vm_.private_address(c.slot, off)));
    vm_.free_slot(c.slot);
    calls_.pop_back();
}

// The coroutine only waits: the bytecode runs in execute(), an ordinary
// function (MSVC 2019 miscompiles exceptions in big optimised coroutines).
fx::Task Instance::run() {
    if (result) *result = id();
    for (;;) {
        int percent = 0;
        if (execute(percent) == Stop::End) co_return;
        co_await frame(percent);
    }
}

// instance_go(): runs the bytecode from where it was until FRAME, END or
// RETURN (or a statement after which the process is no longer running).
Instance::Stop Instance::execute(int& percent) {
    Vm& vm = vm_;
    Strings& str = vm.strings;
    int32_t* const st = vm.stack.data();
    const size_t stack_limit = vm.stack.size() - 64;
    const size_t stack_base = vm.sp;
    size_t sp = stack_base;
    size_t pc = pc_;
    int switchval = 0, cased = 0, switch_string = 0;
    id_scan_ = 0;

    // The code running and where its privates are: the instance's, or those of
    // the process called in place last.
    const ProcDef* def = nullptr;
    uint32_t privs = 0;
    const auto running = [&] {
        def = &vm.dcb_.procs[static_cast<size_t>(calls_.empty() ? proc_ : calls_.back().proc)];
        privs = vm.private_address(calls_.empty() ? slot_ : calls_.back().slot, 0);
    };
    running();

    const auto jump = [&](int32_t to) {
        if (to < 0 || static_cast<size_t>(to) >= def->code.size()) fail("Salto fuera del código");
        pc = static_cast<size_t>(to);
    };

    for (;;) {
        if (pc + 1 >= def->code.size()) fail("El código de " + def->name + " se terminó");
        if (sp >= stack_limit) fail("Stack overflow!");
        const int32_t op = def->code[pc];
        const int32_t arg = def->code[pc + 1];
        const uint32_t top = static_cast<uint32_t>(sp ? st[sp - 1] : 0);  // as an address
        switch (op) {
            // --- The stack ---
            case MN_DUP: st[sp] = st[sp - 1], ++sp, ++pc; break;
            case MN_PUSH:
            case MN_PUSH | MN_FLOAT: st[sp++] = arg, pc += 2; break;
            case MN_POP: --sp, ++pc; break;
            case MN_INDEX:
            case MN_INDEX | MN_WORD:
            case MN_INDEX | MN_BYTE:
            case MN_INDEX | MN_STRING:
            case MN_INDEX | MN_FLOAT: st[sp - 1] += arg, pc += 2; break;
            case MN_ARRAY: st[sp - 2] += arg * st[sp - 1], --sp, pc += 2; break;

            // --- Processes ---
            case MN_CLONE: {
                if (!calls_.empty()) fail("Error: CLONE dentro de " + def->name + " (no implementado)");
                vm.sp = sp;
                fx::scheduler().create_as(std::make_unique<Instance>(vm, *this, pc + 2), vm.type_of(proc_));
                jump(arg);
                break;
            }
            case MN_CALL:
            case MN_PROC: {
                if (arg < 0 || static_cast<size_t>(arg) >= vm.dcb_.procs.size()) fail("Error: Procedimiento desconocido");
                const ProcDef& callee = vm.dcb_.procs[static_cast<size_t>(arg)];
                const int params = callee.params;
                if (vm.fenix093_ && !(callee.flags & (kUsesFrame | kUsesLocals | kUsesPublics))) {
                    // 0.92's stack call: no instance, the code runs here.
                    Call& c = calls_.emplace_back(Call{arg, 0, callee.privates, pc + 2, 0, op == MN_CALL});
                    c.slot = vm.take_slot(nullptr, &c.privates);
                    for (uint32_t off : callee.strings) str.use(vm.read32(vm.private_address(c.slot, off)));
                    sp -= static_cast<size_t>(params);
                    std::memcpy(c.privates.data(), &st[sp], 4 * static_cast<size_t>(params));
                    c.sp = sp;
                    pc = 0;
                    running();
                    break;
                }
                auto child = std::make_unique<Instance>(vm, arg);
                sp -= static_cast<size_t>(params);
                for (int k = 0; k < params; ++k) std::memcpy(child->privates.data() + 4 * k, &st[sp + k], 4);
                int32_t value = 0;
                child->result = &value;
                vm.sp = sp;
                const int child_id = fx::scheduler().spawn_as(std::move(child), vm.type_of(arg));
                sp = vm.sp;
                // 0.92 and BennuGD have the caller wait for a function that
                // stopped at a FRAME.
                if (vm.stop_killed_ && (callee.flags & kFunction) && fx::scheduler().find(child_id))
                    fail("Error: la función " + callee.name + " hizo FRAME (no implementado)");
                if (op == MN_CALL) st[sp++] = value;
                pc += 2;
                break;
            }
            case MN_SYSCALL:
            case MN_SYSPROC: {
                const SysProc* f = sysproc(arg);
                if (!f) fail("Error: Función del sistema desconocida (" + std::to_string(arg) + ")");
                sp -= static_cast<size_t>(f->stack_params);
                vm.sp = sp;
                const int32_t r = call(*f, vm, *this, st + sp);
                sp = vm.sp;
                if (op == MN_SYSCALL) st[sp++] = r;
                pc += 2;
                break;
            }
            case MN_TYPE:
                if (arg < 0 || static_cast<size_t>(arg) >= vm.dcb_.procs.size()) fail("Error: Procedimiento desconocido");
                st[sp++] = arg, pc += 2;
                break;
            case MN_FRAME:
                // FXI_WATCH=PROCESS in the environment: where it is at each FRAME (debugging).
                if (static const char* watch = SDL_getenv("FXI_WATCH"); watch && def->name == watch)
                    std::fprintf(stderr, "frame %d %s %d: x=%d y=%d z=%d graph=%d file=%d size=%d alpha=%d flags=%d\n",
                                 fx::journal::frames(), def->name.c_str(), id(), x, y, z, graph, file, size, alpha, flags);
                percent = st[--sp];
                pc_ = pc + 1;
                vm.sp = sp;
                result = nullptr;
                return Stop::Frame;
            case MN_END:
            case MN_RETURN:
                if (!calls_.empty()) {
                    // The end of a call in place: back to the caller's code.
                    const int32_t v = op == MN_END ? id() : st[--sp];
                    const Call& c = calls_.back();
                    pc = c.pc, sp = c.sp;
                    if (c.value) st[sp++] = v;
                    leave_call();
                    running();
                    break;
                }
                if (op == MN_RETURN) {
                    --sp;
                    if (result) *result = st[sp];
                }
                vm.sp = sp;
                return Stop::End;

            // --- Addresses ---
            case MN_PRIVATE:
            case MN_PRIVATE | MN_WORD:
            case MN_PRIVATE | MN_BYTE:
            case MN_PRIVATE | MN_STRING:
            case MN_PRIVATE | MN_FLOAT:
                st[sp++] = static_cast<int32_t>(privs + static_cast<uint32_t>(arg)), pc += 2;
                break;
            case MN_LOCAL:
            case MN_LOCAL | MN_WORD:
            case MN_LOCAL | MN_BYTE:
            case MN_LOCAL | MN_STRING:
            case MN_LOCAL | MN_FLOAT:
                st[sp++] = static_cast<int32_t>(vm.local_address(*this, static_cast<uint32_t>(arg))), pc += 2;
                break;
            case MN_GLOBAL:
            case MN_GLOBAL | MN_WORD:
            case MN_GLOBAL | MN_BYTE:
            case MN_GLOBAL | MN_STRING:
            case MN_GLOBAL | MN_FLOAT:
                st[sp++] = static_cast<int32_t>(vm.global_address(static_cast<uint32_t>(arg))), pc += 2;
                break;
            case MN_REMOTE:
            case MN_REMOTE | MN_WORD:
            case MN_REMOTE | MN_BYTE:
            case MN_REMOTE | MN_STRING:
            case MN_REMOTE | MN_FLOAT: {
                Instance* i = vm.instance(st[sp - 1]);
                if (!i)
                    fail("Error de ejecucion en proceso " + std::to_string(id()) + ":\nProcedimiento " +
                         std::to_string(st[sp - 1]) + " no activo");
                st[sp - 1] = static_cast<int32_t>(vm.local_address(*i, static_cast<uint32_t>(arg)));
                pc += 2;
                break;
            }

            // --- Reading variables ---
            case MN_GET_PRIV:
            case MN_GET_PRIV | MN_FLOAT:
                st[sp++] = vm.read32(privs + static_cast<uint32_t>(arg)), pc += 2;
                break;
            case MN_GET_LOCAL:
            case MN_GET_LOCAL | MN_FLOAT: st[sp++] = vm.local32(*this, static_cast<uint32_t>(arg)), pc += 2; break;
            case MN_GET_GLOBAL:
            case MN_GET_GLOBAL | MN_FLOAT: st[sp++] = vm.global32(static_cast<uint32_t>(arg)), pc += 2; break;
            case MN_GET_REMOTE:
            case MN_GET_REMOTE | MN_FLOAT:
            case MN_GET_REMOTE | MN_WORD:
            case MN_GET_REMOTE | MN_BYTE:
            case MN_GET_REMOTE | MN_STRING: {
                Instance* i = vm.instance(st[sp - 1]);
                if (!i)
                    fail("Error de ejecucion en proceso " + std::to_string(id()) + ":\nProcedimiento " +
                         std::to_string(st[sp - 1]) + " no activo");
                const uint32_t a = vm.local_address(*i, static_cast<uint32_t>(arg));
                if ((op & 0xf00) == MN_WORD) st[sp - 1] = vm.read16(a);
                else if ((op & 0xf00) == MN_BYTE) st[sp - 1] = vm.read8(a);
                else st[sp - 1] = vm.read32(a);
                if ((op & 0xf00) == MN_STRING) str.use(st[sp - 1]);
                pc += 2;
                break;
            }
            case MN_PTR:
            case MN_PTR | MN_FLOAT: st[sp - 1] = vm.read32(top), ++pc; break;
            case MN_GET_PRIV | MN_WORD: st[sp++] = vm.read16(privs + arg), pc += 2; break;
            case MN_GET_LOCAL | MN_WORD: st[sp++] = vm.read16(vm.local_address(*this, arg)), pc += 2; break;
            case MN_GET_GLOBAL | MN_WORD: st[sp++] = vm.read16(vm.global_address(arg)), pc += 2; break;
            case MN_PTR | MN_WORD: st[sp - 1] = static_cast<int16_t>(vm.read16(top)), ++pc; break;
            case MN_GET_PRIV | MN_BYTE: st[sp++] = vm.read8(privs + arg), pc += 2; break;
            case MN_GET_LOCAL | MN_BYTE: st[sp++] = vm.read8(vm.local_address(*this, arg)), pc += 2; break;
            case MN_GET_GLOBAL | MN_BYTE: st[sp++] = vm.read8(vm.global_address(arg)), pc += 2; break;
            case MN_PTR | MN_BYTE: st[sp - 1] = vm.read8(top), ++pc; break;

            // --- Strings ---
            case MN_PUSH | MN_STRING: st[sp++] = arg, str.use(arg), pc += 2; break;
            case MN_GET_PRIV | MN_STRING:
                st[sp] = vm.read32(privs + arg), str.use(st[sp++]), pc += 2;
                break;
            case MN_GET_LOCAL | MN_STRING: st[sp] = vm.local32(*this, arg), str.use(st[sp++]), pc += 2; break;
            case MN_GET_GLOBAL | MN_STRING: st[sp] = vm.global32(arg), str.use(st[sp++]), pc += 2; break;
            case MN_PTR | MN_STRING: st[sp - 1] = vm.read32(top), str.use(st[sp - 1]), ++pc; break;
            case MN_POP | MN_STRING: str.discard(st[--sp]), ++pc; break;
            case MN_EQ | MN_STRING:
            case MN_NE | MN_STRING:
            case MN_GTE | MN_STRING:
            case MN_LTE | MN_STRING:
            case MN_LT | MN_STRING:
            case MN_GT | MN_STRING: {
                const int c = std::strcmp(str.get(st[sp - 2]).c_str(), str.get(st[sp - 1]).c_str());
                const int base = op & 0xff;
                const int r = base == MN_EQ ? c == 0 : base == MN_NE ? c != 0 : base == MN_GTE ? c >= 0
                            : base == MN_LTE ? c <= 0 : base == MN_LT ? c < 0 : c > 0;
                str.discard(st[sp - 2]), str.discard(st[sp - 1]);
                st[sp - 2] = r, --sp, ++pc;
                break;
            }
            case MN_VARADD | MN_STRING: {
                const uint32_t a = static_cast<uint32_t>(st[sp - 2]);
                const int old = vm.read32(a);
                const int now = str.make(str.get(old) + str.get(st[sp - 1]));
                vm.write32(a, now);
                str.use(now), str.discard(old), str.discard(st[sp - 1]);
                --sp, ++pc;
                break;
            }
            case MN_LETNP | MN_STRING:
                str.discard(vm.read32(static_cast<uint32_t>(st[sp - 2])));
                vm.write32(static_cast<uint32_t>(st[sp - 2]), st[sp - 1]);
                sp -= 2, ++pc;
                break;
            case MN_LET | MN_STRING: {
                const uint32_t a = static_cast<uint32_t>(st[sp - 2]);
                str.discard(vm.read32(a));
                vm.write32(a, st[sp - 1]);
                --sp, ++pc;
                break;
            }
            case MN_ADD | MN_STRING: {
                const int n = str.make(str.get(st[sp - 2]) + str.get(st[sp - 1]));
                str.use(n), str.discard(st[sp - 2]), str.discard(st[sp - 1]);
                --sp, st[sp - 1] = n, ++pc;
                break;
            }
            case MN_INT2STR: {
                int32_t& v = st[sp - arg - 1];
                v = str.make_used(std::to_string(v)), pc += 2;
                break;
            }
            case MN_FLOAT2STR: {
                int32_t& v = st[sp - arg - 1];
                v = str.make_used(float_text(as_float(v))), pc += 2;
                break;
            }
            case MN_CHR2STR: {
                int32_t& v = st[sp - arg - 1];
                const char c = static_cast<char>(v);
                v = str.make_used(c ? std::string(1, c) : std::string()), pc += 2;
                break;
            }
            case MN_STRI2CHR: {
                // string_char(): negative counts from the end; past it, 0.
                const std::string& s = str.get(st[sp - 2]);
                int n = st[sp - 1];
                if (n < 0) n += static_cast<int>(s.size());
                const int c = n >= 0 && n < static_cast<int>(s.size()) ? static_cast<signed char>(s[static_cast<size_t>(n)]) : 0;
                str.discard(st[sp - 2]);
                --sp, st[sp - 1] = c, ++pc;
                break;
            }
            case MN_CHRSTR: {
                const std::string& s = str.get(st[sp - 2]);
                const int len = static_cast<int>(s.size());
                int n = st[sp - 1];
                if (n >= len) n = len;
                if (n < 0) n = len + n;
                if (n < 0) n = len;
                const int r = str.make(n < len ? std::string(1, s[static_cast<size_t>(n)]) : std::string());
                str.use(r), str.discard(st[sp - 2]);
                --sp, st[sp - 1] = r, ++pc;
                break;
            }
            case MN_POINTER2STR: {
                int32_t& v = st[sp - arg - 1];
                char buf[16];
                std::snprintf(buf, sizeof buf, "%08X", static_cast<uint32_t>(v));
                v = str.make_used(buf), pc += 2;
                break;
            }
            case MN_POINTER2BOL: st[sp - arg - 1] = st[sp - arg - 1] ? 1 : 0, pc += 2; break;
            case MN_STR2INT: {
                int32_t& v = st[sp - arg - 1];
                const int n = v;
                v = std::atoi(str.get(n).c_str());
                str.discard(n), pc += 2;
                break;
            }
            case MN_STR2FLOAT: {
                int32_t& v = st[sp - arg - 1];
                const int n = v;
                v = from_float(static_cast<float>(std::atof(str.get(n).c_str())));
                str.discard(n), pc += 2;
                break;
            }

            // --- Floats ---
            case MN_NEG | MN_FLOAT: st[sp - 1] = from_float(-as_float(st[sp - 1])), ++pc; break;
            case MN_NOT | MN_FLOAT: st[sp - 1] = from_float(as_float(st[sp - 1]) == 0.0f ? 1.0f : 0.0f), ++pc; break;
            case MN_ADD | MN_FLOAT:
                st[sp - 2] = from_float(as_float(st[sp - 2]) + as_float(st[sp - 1])), --sp, ++pc;
                break;
            case MN_SUB | MN_FLOAT:
                st[sp - 2] = from_float(as_float(st[sp - 2]) - as_float(st[sp - 1])), --sp, ++pc;
                break;
            case MN_MUL | MN_FLOAT:
                st[sp - 2] = from_float(as_float(st[sp - 2]) * as_float(st[sp - 1])), --sp, ++pc;
                break;
            case MN_DIV | MN_FLOAT:
                if (as_float(st[sp - 1]) == 0.0f) fail("Error: Division por cero");
                st[sp - 2] = from_float(as_float(st[sp - 2]) / as_float(st[sp - 1])), --sp, ++pc;
                break;
            case MN_FLOAT2INT: st[sp - arg - 1] = static_cast<int32_t>(as_float(st[sp - arg - 1])), pc += 2; break;
            case MN_INT2FLOAT: st[sp - arg - 1] = from_float(static_cast<float>(st[sp - arg - 1])), pc += 2; break;
            case MN_EQ | MN_FLOAT:
            case MN_NE | MN_FLOAT:
            case MN_GTE | MN_FLOAT:
            case MN_LTE | MN_FLOAT:
            case MN_LT | MN_FLOAT:
            case MN_GT | MN_FLOAT: {
                const float a = as_float(st[sp - 2]), b = as_float(st[sp - 1]);
                const int base = op & 0xff;
                st[sp - 2] = base == MN_EQ ? a == b : base == MN_NE ? a != b : base == MN_GTE ? a >= b
                           : base == MN_LTE ? a <= b : base == MN_LT ? a < b : a > b;
                --sp, ++pc;
                break;
            }
            case MN_LET | MN_FLOAT: vm.write32(static_cast<uint32_t>(st[sp - 2]), st[sp - 1]), --sp, ++pc; break;
            case MN_INC | MN_FLOAT:
            case MN_DEC | MN_FLOAT:
            case MN_POSTINC | MN_FLOAT:
            case MN_POSTDEC | MN_FLOAT: {
                const int base = op & 0xff;
                const float d = static_cast<float>(base == MN_INC || base == MN_POSTINC ? arg : -arg);
                vm.write32(top, from_float(as_float(vm.read32(top)) + d));
                // The originals give back the float's bits plus or minus the step.
                if (base == MN_POSTINC) st[sp - 1] = vm.read32(top) - arg;
                if (base == MN_POSTDEC) st[sp - 1] = vm.read32(top) + arg;
                pc += 2;
                break;
            }
            case MN_VARADD | MN_FLOAT:
            case MN_VARSUB | MN_FLOAT:
            case MN_VARMUL | MN_FLOAT:
            case MN_VARDIV | MN_FLOAT: {
                const uint32_t a = static_cast<uint32_t>(st[sp - 2]);
                const float v = as_float(vm.read32(a)), b = as_float(st[sp - 1]);
                const int base = op & 0xff;
                if (base == MN_VARDIV && b == 0.0f) fail("Error: Division por cero");
                vm.write32(a, from_float(base == MN_VARADD ? v + b : base == MN_VARSUB ? v - b
                                       : base == MN_VARMUL ? v * b : v / b));
                --sp, ++pc;
                break;
            }

            // --- Integers ---
            case MN_NEG: st[sp - 1] = -st[sp - 1], ++pc; break;
            case MN_NOT:
            case MN_NOT | MN_WORD:
            case MN_NOT | MN_BYTE: st[sp - 1] = ~st[sp - 1], ++pc; break;
            case MN_ADD: st[sp - 2] += st[sp - 1], --sp, ++pc; break;
            case MN_SUB: st[sp - 2] -= st[sp - 1], --sp, ++pc; break;
            case MN_MUL: st[sp - 2] *= st[sp - 1], --sp, ++pc; break;
            case MN_DIV:
            case MN_DIV | MN_WORD:
            case MN_DIV | MN_BYTE:
                if (st[sp - 1] == 0) fail("Error: Division por cero");
                st[sp - 2] /= st[sp - 1], --sp, ++pc;
                break;
            case MN_MOD:
            case MN_MOD | MN_WORD:
            case MN_MOD | MN_BYTE:
                if (st[sp - 1] == 0) fail("Error: Division por cero");
                st[sp - 2] %= st[sp - 1], --sp, ++pc;
                break;
            case MN_ROR: st[sp - 2] >>= st[sp - 1], --sp, ++pc; break;
            case MN_ROL: st[sp - 2] <<= st[sp - 1], --sp, ++pc; break;
            case MN_AND: st[sp - 2] &= st[sp - 1], --sp, ++pc; break;
            case MN_OR: st[sp - 2] |= st[sp - 1], --sp, ++pc; break;
            case MN_XOR: st[sp - 2] ^= st[sp - 1], --sp, ++pc; break;
            case MN_EQ: st[sp - 2] = st[sp - 2] == st[sp - 1], --sp, ++pc; break;
            case MN_NE: st[sp - 2] = st[sp - 2] != st[sp - 1], --sp, ++pc; break;
            case MN_GTE: st[sp - 2] = st[sp - 2] >= st[sp - 1], --sp, ++pc; break;
            case MN_LTE: st[sp - 2] = st[sp - 2] <= st[sp - 1], --sp, ++pc; break;
            case MN_LT: st[sp - 2] = st[sp - 2] < st[sp - 1], --sp, ++pc; break;
            case MN_GT: st[sp - 2] = st[sp - 2] > st[sp - 1], --sp, ++pc; break;
            case MN_GTE | MN_UNSIGNED:
            case MN_LTE | MN_UNSIGNED:
            case MN_LT | MN_UNSIGNED:
            case MN_GT | MN_UNSIGNED: {
                const uint32_t a = static_cast<uint32_t>(st[sp - 2]), b = static_cast<uint32_t>(st[sp - 1]);
                const int k = op & 0xff;
                st[sp - 2] = k == MN_GTE ? a >= b : k == MN_LTE ? a <= b : k == MN_LT ? a < b : a > b;
                --sp, ++pc;
                break;
            }
            case MN_LNOT: st[sp - 1] = !st[sp - 1], ++pc; break;
            case MN_LAND: st[sp - 2] = st[sp - 2] && st[sp - 1], --sp, ++pc; break;
            case MN_LOR: st[sp - 2] = st[sp - 2] || st[sp - 1], --sp, ++pc; break;
            case MN_LXOR: st[sp - 2] = (st[sp - 2] != 0) != (st[sp - 1] != 0), --sp, ++pc; break;

            // --- Changing variables: dword ---
            case MN_LETNP:
            case MN_LETNP | MN_FLOAT: vm.write32(static_cast<uint32_t>(st[sp - 2]), st[sp - 1]), sp -= 2, ++pc; break;
            case MN_LET: vm.write32(static_cast<uint32_t>(st[sp - 2]), st[sp - 1]), --sp, ++pc; break;
            case MN_INC: vm.write32(top, vm.read32(top) + arg), pc += 2; break;
            case MN_DEC: vm.write32(top, vm.read32(top) - arg), pc += 2; break;
            case MN_POSTINC: vm.write32(top, vm.read32(top) + arg), st[sp - 1] = vm.read32(top) - arg, pc += 2; break;
            case MN_POSTDEC: vm.write32(top, vm.read32(top) - arg), st[sp - 1] = vm.read32(top) + arg, pc += 2; break;
            case MN_VARADD:
            case MN_VARSUB:
            case MN_VARMUL:
            case MN_VARDIV:
            case MN_VARMOD:
            case MN_VAROR:
            case MN_VARXOR:
            case MN_VARAND:
            case MN_VARROR:
            case MN_VARROL: {
                const uint32_t a = static_cast<uint32_t>(st[sp - 2]);
                const int32_t b = st[sp - 1];
                int32_t v = vm.read32(a);
                switch (op) {
                    case MN_VARADD: v += b; break;
                    case MN_VARSUB: v -= b; break;
                    case MN_VARMUL: v *= b; break;
                    case MN_VARDIV: if (!b) fail("Error: Division por cero"); v /= b; break;
                    case MN_VARMOD: if (!b) fail("Error: Division por cero"); v %= b; break;
                    case MN_VAROR: v |= b; break;
                    case MN_VARXOR: v ^= b; break;
                    case MN_VARAND: v &= b; break;
                    case MN_VARROR: v >>= b; break;
                    default: v <<= b; break;
                }
                vm.write32(a, v);
                --sp, ++pc;
                break;
            }

            // --- Changing variables: word (signed, as Sint16 in i_main.c) ---
            case MN_LETNP | MN_WORD: vm.write16(static_cast<uint32_t>(st[sp - 2]), static_cast<uint16_t>(st[sp - 1])), sp -= 2, ++pc; break;
            case MN_LET | MN_WORD: vm.write16(static_cast<uint32_t>(st[sp - 2]), static_cast<uint16_t>(st[sp - 1])), --sp, ++pc; break;
            case MN_INC | MN_WORD:
            case MN_DEC | MN_WORD:
            case MN_POSTINC | MN_WORD:
            case MN_POSTDEC | MN_WORD: {
                const int base = op & 0xff;
                const int d = base == MN_INC || base == MN_POSTINC ? arg : -arg;
                vm.write16(top, static_cast<uint16_t>(static_cast<int16_t>(vm.read16(top)) + d));
                if (base == MN_POSTINC || base == MN_POSTDEC) st[sp - 1] = static_cast<int16_t>(vm.read16(top)) - d;
                pc += 2;
                break;
            }
            case MN_VARADD | MN_WORD:
            case MN_VARSUB | MN_WORD:
            case MN_VARMUL | MN_WORD:
            case MN_VARDIV | MN_WORD:
            case MN_VARMOD | MN_WORD:
            case MN_VAROR | MN_WORD:
            case MN_VARXOR | MN_WORD:
            case MN_VARAND | MN_WORD:
            case MN_VARROR | MN_WORD:
            case MN_VARROL | MN_WORD: {
                const uint32_t a = static_cast<uint32_t>(st[sp - 2]);
                const int32_t b = st[sp - 1];
                int32_t v = static_cast<int16_t>(vm.read16(a));
                switch (op & 0xff) {
                    case MN_VARADD: v += b; break;
                    case MN_VARSUB: v -= b; break;
                    case MN_VARMUL: v *= b; break;
                    case MN_VARDIV: if (!static_cast<int16_t>(b)) fail("Error: Division por cero"); v /= static_cast<int16_t>(b); break;
                    case MN_VARMOD: if (!static_cast<int16_t>(b)) fail("Error: Division por cero"); v %= static_cast<int16_t>(b); break;
                    case MN_VAROR: v |= b; break;
                    case MN_VARXOR: v ^= b; break;
                    case MN_VARAND: v &= b; break;
                    case MN_VARROR: v >>= b; break;
                    default: v <<= b; break;
                }
                vm.write16(a, static_cast<uint16_t>(v));
                --sp, ++pc;
                break;
            }

            // --- Changing variables: byte (unsigned) ---
            case MN_LETNP | MN_BYTE: vm.write8(static_cast<uint32_t>(st[sp - 2]), static_cast<uint8_t>(st[sp - 1])), sp -= 2, ++pc; break;
            case MN_LET | MN_BYTE: vm.write8(static_cast<uint32_t>(st[sp - 2]), static_cast<uint8_t>(st[sp - 1])), --sp, ++pc; break;
            case MN_INC | MN_BYTE:
            case MN_DEC | MN_BYTE:
            case MN_POSTINC | MN_BYTE:
            case MN_POSTDEC | MN_BYTE: {
                const int base = op & 0xff;
                const int d = base == MN_INC || base == MN_POSTINC ? arg : -arg;
                vm.write8(top, static_cast<uint8_t>(vm.read8(top) + d));
                if (base == MN_POSTINC || base == MN_POSTDEC) st[sp - 1] = vm.read8(top) - d;
                pc += 2;
                break;
            }
            case MN_VARADD | MN_BYTE:
            case MN_VARSUB | MN_BYTE:
            case MN_VARMUL | MN_BYTE:
            case MN_VARDIV | MN_BYTE:
            case MN_VARMOD | MN_BYTE:
            case MN_VAROR | MN_BYTE:
            case MN_VARXOR | MN_BYTE:
            case MN_VARAND | MN_BYTE:
            case MN_VARROR | MN_BYTE:
            case MN_VARROL | MN_BYTE: {
                const uint32_t a = static_cast<uint32_t>(st[sp - 2]);
                const int32_t b = st[sp - 1];
                int32_t v = vm.read8(a);
                switch (op & 0xff) {
                    case MN_VARADD: v += b; break;
                    case MN_VARSUB: v -= b; break;
                    case MN_VARMUL: v *= b; break;
                    case MN_VARDIV: if (!static_cast<uint8_t>(b)) fail("Error: Division por cero"); v /= static_cast<uint8_t>(b); break;
                    case MN_VARMOD: if (!static_cast<uint8_t>(b)) fail("Error: Division por cero"); v %= static_cast<uint8_t>(b); break;
                    case MN_VAROR: v |= b; break;
                    case MN_VARXOR: v ^= b; break;
                    case MN_VARAND: v &= b; break;
                    case MN_VARROR: v >>= b; break;
                    default: v <<= b; break;
                }
                vm.write8(a, static_cast<uint8_t>(v));
                --sp, ++pc;
                break;
            }

            // --- Jumps ---
            case MN_JUMP: jump(arg); break;
            case MN_JTRUE:
                if (st[--sp] & 1) jump(arg);
                else pc += 2;
                break;
            case MN_JFALSE:
                if (!(st[--sp] & 1)) jump(arg);
                else pc += 2;
                break;
            case MN_JNZ:
                if (st[--sp]) jump(arg);
                else pc += 2;
                break;
            case MN_JZ:
                if (!st[--sp]) jump(arg);
                else pc += 2;
                break;
            case MN_JTTRUE:
                if (st[sp - 1]) jump(arg);
                else pc += 2;
                break;
            case MN_JTFALSE:
                if (!st[sp - 1]) jump(arg);
                else pc += 2;
                break;
            case MN_SWITCH: switchval = st[--sp], cased = 0, ++pc; break;
            case MN_SWITCH | MN_STRING:
                if (switch_string) str.discard(switch_string);
                switch_string = st[--sp], cased = 0, ++pc;
                break;
            case MN_CASE | MN_STRING:
                // i_main.c lets go of the case and of what is below it.
                --sp;
                if (str.get(switch_string) == str.get(st[sp])) cased = 2;
                str.discard(st[sp]), str.discard(st[sp - 1]), ++pc;
                break;
            case MN_CASE_R | MN_STRING:
                sp -= 2;
                if (str.get(switch_string) >= str.get(st[sp]) && str.get(switch_string) <= str.get(st[sp + 1])) cased = 1;
                str.discard(st[sp]), str.discard(st[sp + 1]), ++pc;
                break;
            case MN_CASE:
                if (switchval == st[--sp]) cased = 2;
                ++pc;
                break;
            case MN_CASE_R:
                sp -= 2;
                if (switchval >= st[sp] && switchval <= st[sp + 1]) cased = 1;
                ++pc;
                break;
            case MN_JNOCASE:
                if (cased < 1) jump(arg);
                else pc += 2;
                break;
            case MN_SENTENCE: pc += 2; break;
            case MN_DEBUG: ++pc; break;
            default: {
                char buf[64];
                std::snprintf(buf, sizeof buf, "Error: Mnemonico 0x%02X no implementado en %s", static_cast<unsigned>(op),
                              def->name.c_str());
                fail(buf);
            }
        }
        // After a whole statement (the shared stack is empty) a process that is
        // no longer running leaves its code there; asleep or frozen it goes on
        // from there once woken. 0.92 only stops a killed one, but at once.
        if (vm.stop_killed_) {
            if (status() == fx::Status::Killed) {
                pc_ = pc;
                vm.sp = stack_base;
                throw fx::ProcessKilled{};
            }
        } else if (sp == 0 && status() != fx::Status::Running) {
            pc_ = pc;
            vm.sp = sp;
            if (status() == fx::Status::Killed) throw fx::ProcessKilled{};
            percent = 0;
            return Stop::Frame;
        }
    }
}

}  // namespace fxi
