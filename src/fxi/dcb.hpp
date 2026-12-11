#pragma once
// A compiled Fénix program (.dcb), as Fénix 0.83/0.84 write them (versions
// 0x0000 and 0x0100: every PiX Pang from the 2003 demos to 2.0), 0.92/0.93
// (0x0600: PiX Pang 2.1) and BennuGD 1.0 (0x0710: the other 2.1). Read once
// and then only looked at by the interpreter (vm.hpp), which reads the code of
// the last two translated to 0.84's opcodes.
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace fxi {

// Base types of the DCB's type descriptions (fxc's BASETYPE in 0.83/0.84;
// BennuGD's, which number them otherwise and have signed and unsigned ones,
// are read as these).
enum BaseType : uint8_t {
    T_UNDEFINED = 0,
    T_DWORD = 1,
    T_WORD = 2,
    T_BYTE = 3,
    T_FLOAT = 8,
    T_STRING = 16,
    T_ARRAY = 17,
    T_STRUCT = 18,
    T_POINTER = 19,
};

// DCB_TYPEDEF: up to 6 chunks (arrays of arrays of ... a base type), 8 in
// BennuGD.
struct TypeDef {
    static constexpr int kChunks = 8;
    uint8_t base[kChunks] = {};
    uint32_t count[kChunks] = {};
    uint32_t members = 0;  // varspace of a struct
};

// The size of a DCB_TYPEDEF in a file (and in the global data, where save()
// finds its types) of version `version`, and its base type `t` as BaseType.
size_t typedef_size(uint32_t version);
uint8_t base_type(uint32_t version, uint8_t t);

// DCB_VAR: a variable or a struct member.
struct Var {
    TypeDef type;
    uint32_t id = 0;
    uint32_t offset = 0;
    uint32_t varspace = 0;
};

// ProcDef::flags (0x0600): what the compiler saw the process use. One that
// uses none of FRAME, locals or publics is called in place, without an instance.
inline constexpr uint32_t kUsesFrame = 0x01, kUsesLocals = 0x02, kFunction = 0x04, kUsesPublics = 0x08;

struct ProcDef {
    std::string name;
    uint32_t flags = kUsesFrame | kUsesLocals;  // 0x0000/0x0100: always an instance
    int params = 0;  // the first `params` dwords of the private data
    std::vector<int32_t> code;
    std::vector<uint8_t> privates;   // their values at the start
    std::vector<uint32_t> strings;   // offsets of the string privates
    std::vector<Var> vars;
};

// A system function as BennuGD's DCBs name it (DCB_SYSPROC_CODE).
struct SysProcName {
    std::string name;
    std::string params;
};

struct Dcb {
    uint32_t version = 0;
    std::vector<ProcDef> procs;        // 0: the program itself
    std::vector<std::string> strings;  // the literal strings (ids 0...)
    std::vector<uint8_t> globals, locals;  // their values at the start
    std::vector<uint32_t> local_strings;   // offsets of the string locals
    std::vector<Var> glovars, locvars;
    std::vector<std::vector<Var>> varspaces;
    std::vector<uint32_t> imports;  // libraries (DLL names, as string ids)
    std::unordered_map<uint32_t, std::string> ids;
    std::unordered_map<int, SysProcName> sysprocs;  // BennuGD: by the code the program calls

    std::string name_of(uint32_t id) const;
};

// nullopt and `error` set when `data` is not a DCB this interpreter reads.
std::optional<Dcb> load_dcb(const std::vector<uint8_t>& data, std::string& error);

}  // namespace fxi
