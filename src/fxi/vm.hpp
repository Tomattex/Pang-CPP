#pragma once
// An interpreter of Fénix 0.83/0.84 bytecode on top of the port's runtime, to
// play the other versions of PiX Pang as they were compiled. It is fxi's
// i_main.c (0.83b, the closest source to the 0.84 that compiled them), with
// what fxi did itself handed to the runtime the 2.0 translation already uses:
//
// - Every instance is an fx::Process (Instance) whose coroutine runs the
//   bytecode and waits at FRAME, so the scheduler, signals, collisions and
//   drawing are the runtime's, already checked against the original.
// - The predefined locals and globals (x, graph, father, mouse.x, timer[],
//   scroll[]...) are the runtime's own fields and globals, found by name in
//   the DCB's variable tables; everything else lives in byte arrays laid out
//   like Fénix's.
// - Fénix code passes 32-bit pointers around (to assign, to index arrays, in
//   pointer variables). Here an address is a number that says whose memory and
//   where: the globals, or the locals or privates of an instance's slot.
// - As in Fénix, all instances share one stack. A process stops at the end of
//   a statement once it is killed, asleep or frozen, but only when the stack is
//   empty: a process called in the middle of an expression never does.
//
// Fénix 0.92/0.93 (PiX Pang 2.1) numbers the instructions differently; its code
// is rewritten into 0.84's at the start. It also changed two things the loop
// knows about: a process stops as soon as it is killed, wherever it is (and
// only then: asleep or frozen it goes on until FRAME), and one that uses no
// FRAME, locals or publics is not an instance but runs inside its caller.
// BennuGD 1.0 (the other 2.1) numbers them as 0.93 and also stops a killed
// process at once, but every call is a new instance again.
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "engine/process.hpp"
#include "fxi/dcb.hpp"

namespace fxi {

class Vm;

// Fénix strings: ids with use counts (strings.c). The text is Latin-1 bytes,
// as in the DCB, so lengths and positions are Fénix's; the runtime gets UTF-8.
class Strings {
public:
    void load(const std::vector<std::string>& literals);
    const std::string& get(int id) const;
    void use(int id);
    void discard(int id);
    int make(std::string text);  // a new string, not used yet (count 0)
    int make_used(std::string text);

private:
    std::vector<std::string> text_;
    std::vector<int> uses_;
    std::vector<bool> live_;
    std::vector<int> free_;
    size_t literals_ = 0;
};

std::string to_utf8(const std::string& latin1);
std::string to_latin1(const std::string& utf8);

class Instance final : public fx::Process {
public:
    Instance(Vm& vm, int proc);
    Instance(Vm& vm, const Instance& original, size_t resume_at);  // CLONE
    ~Instance() override;

    int proc() const { return proc_; }
    int slot() const { return slot_; }

    // The runtime's process calls, for the system functions.
    int collision_with(int other) { return collision(other); }
    int collision_with(fx::TypeId t) { return collision(t); }
    int box_with(int other) { return collision_box(other); }
    int box_with(fx::TypeId t) { return collision_box(t); }
    int next_of(fx::TypeId t) { return get_id(t); }
    int next_any();  // get_id(0): every instance in turn, of any type
    void alone() { let_me_alone(); }

    std::vector<uint8_t> locals, privates;
    int32_t* result = nullptr;  // where a call wants the return value, until the first FRAME

protected:
    fx::Task run() override;

private:
    enum class Stop { Frame, End };
    Stop execute(int& percent);

    // A process called in place (0x0600): its code runs in this instance, with
    // its privates in a slot of their own; back to `pc` and `sp` at the end.
    struct Call {
        int proc;
        int slot;
        std::vector<uint8_t> privates;
        size_t pc, sp;
        bool value;  // CALL (wants the result) and not PROC
    };
    void leave_call();

    Vm& vm_;
    int proc_;
    int slot_;
    size_t pc_ = 0;
    int id_scan_ = 0;  // ID_SCAN, get_id(0)'s place; from 0 again each time the code runs
    std::deque<Call> calls_;  // a deque: the slots point at `privates`
};

class Vm {
public:
    explicit Vm(Dcb dcb);
    ~Vm();
    const Dcb& dcb() const { return dcb_; }
    // Processes whose code does what the interpreter treats specially: the
    // functions that FRAME (their caller waits), and CLONE (pixpang-fxi --scan).
    std::string scan() const;
    Strings strings;

    // Creates the program's own process (it runs in the next pass) with the
    // command line as ARGV (Latin-1).
    void start(const std::vector<std::string>& args);

    // Fénix's TYPE: the process type `n` as the runtime knows it.
    fx::TypeId type_of(int n) const { return &dcb_.procs[static_cast<size_t>(n)]; }
    // The DCB process type of a runtime type, -1 if it is none.
    int proc_of(fx::TypeId t) const;
    Instance* instance(int id) const;

    // --- Memory ---
    static constexpr uint32_t kGlobalBase = 0x10000000u, kLocalBase = 0x40000000u, kPrivateBase = 0x80000000u;
    // Memory the program reaches only through pointers a system function gave
    // it (net.dll's packets): blocks of up to kHeapBlock bytes from kHeapBase.
    static constexpr uint32_t kHeapBase = 0xC0000000u, kHeapBlock = 1u << 20;
    uint32_t heap_alloc(size_t size);  // zeroed; 0 if too big or out of blocks
    void heap_free(uint32_t address);
    static constexpr uint32_t kSlotBits = 18, kSlots = 4096;
    uint32_t global_address(uint32_t offset) const { return kGlobalBase + offset; }
    uint32_t local_address(const Instance& i, uint32_t offset) const {
        return kLocalBase + (static_cast<uint32_t>(i.slot()) << kSlotBits) + offset;
    }
    uint32_t private_address(const Instance& i, uint32_t offset) const { return private_address(i.slot(), offset); }
    uint32_t private_address(int slot, uint32_t offset) const {
        return kPrivateBase + (static_cast<uint32_t>(slot) << kSlotBits) + offset;
    }
    int32_t read32(uint32_t address);
    void write32(uint32_t address, int32_t value);
    uint16_t read16(uint32_t address);
    void write16(uint32_t address, uint16_t value);
    uint8_t read8(uint32_t address);
    void write8(uint32_t address, uint8_t value);
    // A string variable's text (its id read at `address`).
    const std::string& string_at(uint32_t address) { return strings.get(read32(address)); }

    int32_t local32(Instance& i, uint32_t offset);
    void set_local32(Instance& i, uint32_t offset, int32_t value);
    int32_t global32(uint32_t offset);
    void set_global32(uint32_t offset, int32_t value);

    // save()/load()/fwrite() of a variable described by `count` DCB_TYPEDEFs
    // stored at `types` (the compiler puts them in the global data).
    std::vector<uint8_t> save_bytes(uint32_t address, uint32_t types, int count);
    void load_bytes(uint32_t address, uint32_t types, int count, const std::vector<uint8_t>& data);

    // The shared stack (stack[] and stack_gptr of i_main.c).
    std::vector<int32_t> stack;
    size_t sp = 0;

private:
    friend class Instance;
    enum class Field : uint8_t;
    struct GlobalString;

    // A slot's memory: an instance's locals and privates, or only the
    // privates of a call in place (instance nullptr).
    struct Slot {
        Instance* instance = nullptr;
        std::vector<uint8_t>* privates = nullptr;
    };
    int take_slot(Instance* i, std::vector<uint8_t>* privates);
    void free_slot(int slot);
    uint8_t* raw(uint32_t address, size_t width);
    int32_t get_field(Instance& i, Field f);
    void set_field(Instance& i, Field f, int32_t v);
    int32_t get_global_field(uint32_t offset, Field f);
    void set_global_field(uint32_t offset, Field f, int32_t v);
    void map_fields();
    void map_fixed_fields();
    TypeDef type_at(uint32_t address);
    size_t save_type(std::vector<uint8_t>& out, uint32_t address, const TypeDef& t);
    size_t load_type(const std::vector<uint8_t>& in, size_t& pos, uint32_t address, const TypeDef& t);

    Dcb dcb_;
    bool fenix093_;     // Fénix 0.92/0.93's program (DCB 0x0600)
    bool bennu_;        // BennuGD's (0x0710)
    bool stop_killed_;  // either: a killed process stops at once
    std::vector<uint8_t> globals_;
    std::vector<Slot> slots_;
    std::vector<int> free_slots_;
    std::vector<std::vector<uint8_t>> heap_;  // by block; empty: free
    std::vector<Field> local_fields_;   // per dword of the locals
    std::vector<Field> global_fields_;  // per dword of the globals
    std::vector<int> global_index_;     // timer[n], scroll[n]: n
    std::vector<GlobalString> global_strings_;
};

// The one interpreter running (main.cpp creates it).
Vm& vm();
void set_vm(std::unique_ptr<Vm> vm);

}  // namespace fxi
