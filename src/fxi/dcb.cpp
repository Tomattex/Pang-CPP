// Reading a .dcb (see dcb.hpp). The layout is Fénix 0.83b's dcbr.c: a header
// of absolute offsets, then each table where the header says.
#include "fxi/dcb.hpp"

#include <algorithm>
#include <cstring>

namespace fxi {
namespace {

// Bounds-checked little-endian reads of the file.
class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& d) : d_(d) {}
    bool ok() const { return ok_; }
    uint32_t u32(size_t at) {
        if (at + 4 > d_.size()) return fail();
        return d_[at] | d_[at + 1] << 8 | d_[at + 2] << 16 | static_cast<uint32_t>(d_[at + 3]) << 24;
    }
    std::vector<uint8_t> bytes(size_t at, size_t n) {
        if (at + n > d_.size() || at + n < at) {
            fail();
            return {};
        }
        return {d_.begin() + static_cast<ptrdiff_t>(at), d_.begin() + static_cast<ptrdiff_t>(at + n)};
    }
    TypeDef type(size_t at) {
        TypeDef t;
        for (int k = 0; k < 6; ++k) t.base[k] = at + k < d_.size() ? d_[at + k] : 0;
        for (int k = 0; k < 6; ++k) t.count[k] = u32(at + 6 + 4 * k);
        t.members = u32(at + 30);
        return t;
    }
    Var var(size_t at) {
        Var v;
        v.type = type(at);
        v.id = u32(at + TypeDef::kSize);
        v.offset = u32(at + TypeDef::kSize + 4);
        v.varspace = u32(at + TypeDef::kSize + 8);
        return v;
    }
    std::vector<Var> vars(size_t at, uint32_t n) {
        std::vector<Var> out;
        for (uint32_t k = 0; k < n && ok_; ++k) out.push_back(var(at + k * kVarSize));
        return out;
    }

    static constexpr size_t kVarSize = TypeDef::kSize + 12;

private:
    uint32_t fail() {
        ok_ = false;
        return 0;
    }
    const std::vector<uint8_t>& d_;
    bool ok_ = true;
};

// The header's fields, in file order after the 8-byte signature.
enum H {
    Version, NProcs, NFiles, NID, NStrings, NLocStrings, NLocVars, NGloVars, NVarSpaces, SGlobal, SLocal, SText,
    NImports, NSourceFiles, R1a, R1b, R1c, OProcsTab, OID, OStrings, OText, OGlobal, OGloVars, OLocal, OLocVars,
    OLocStrings, OVarSpaces, OFilesTab, OImports, OSourceFiles, HeaderFields = OSourceFiles + 4
};

// DCB_PROC of 0.83/0.84: 12 dwords.
enum P { ID, NParams, NPriVars, NPriStrings, NSentences, SPrivate, SCode, OPrivate, OPriVars, OPriStrings, OCode,
         OSentences, ProcFields };
// DCB_PROC_DATA of 0.92/0.93: 20 dwords, with flags and public variables.
enum P6 { ID6, Flags6, NParams6, NPriVars6, NPriStrings6, NPubVars6, NPubStrings6, NSentences6, SPrivate6, SPublic6,
          SCode6, OPrivate6, OPriVars6, OPriStrings6, OPublic6, OPubVars6, OPubStrings6, OCode6, OSentences6,
          OExitCode6, ProcFields6 };

}  // namespace

std::string Dcb::name_of(uint32_t id) const {
    auto it = ids.find(id);
    return it != ids.end() ? it->second : "#" + std::to_string(id);
}

std::optional<Dcb> load_dcb(const std::vector<uint8_t>& data, std::string& error) {
    static const char kMagic[8] = {'d', 'c', 'b', '\r', '\n', 0x1f, 0, 0};
    if (data.size() < 8 + 4 * HeaderFields || std::memcmp(data.data(), kMagic, 8) != 0) {
        error = "no es un programa de Fénix (.dcb)";
        return std::nullopt;
    }
    Reader r(data);
    uint32_t h[HeaderFields];
    for (int k = 0; k < HeaderFields; ++k) h[k] = r.u32(8 + 4 * k);
    const bool v6 = (h[Version] & 0xff00) == 0x0600;
    if ((h[Version] & 0xff00) > 0x0100 && !v6) {
        error = "es de una versión de Fénix que este intérprete no lee (DCB " + std::to_string(h[Version] >> 8) + ")";
        return std::nullopt;
    }

    Dcb dcb;
    dcb.version = h[Version];
    for (uint32_t k = 0; k < h[NID] && r.ok(); ++k) {
        const size_t at = h[OID] + 64 * k;
        const std::vector<uint8_t> name = r.bytes(at, 60);
        dcb.ids[r.u32(at + 60)] = std::string(reinterpret_cast<const char*>(name.data()),
                                              strnlen(reinterpret_cast<const char*>(name.data()), name.size()));
    }

    const std::vector<uint8_t> text = r.bytes(h[OText], h[SText]);
    for (uint32_t k = 0; k < h[NStrings] && r.ok(); ++k) {
        const uint32_t at = r.u32(h[OStrings] + 4 * k);
        if (at >= text.size()) {
            error = "el archivo está cortado o dañado";
            return std::nullopt;
        }
        const char* s = reinterpret_cast<const char*>(text.data()) + at;
        dcb.strings.emplace_back(s, strnlen(s, text.size() - at));
    }

    dcb.globals = r.bytes(h[OGlobal], h[SGlobal]);
    dcb.locals = r.bytes(h[OLocal], h[SLocal]);
    for (uint32_t k = 0; k < h[NLocStrings]; ++k) dcb.local_strings.push_back(r.u32(h[OLocStrings] + 4 * k));
    dcb.glovars = r.vars(h[OGloVars], h[NGloVars]);
    dcb.locvars = r.vars(h[OLocVars], h[NLocVars]);
    for (uint32_t k = 0; k < h[NVarSpaces] && r.ok(); ++k)
        dcb.varspaces.push_back(r.vars(r.u32(h[OVarSpaces] + 8 * k + 4), r.u32(h[OVarSpaces] + 8 * k)));
    for (uint32_t k = 0; k < h[NImports]; ++k) dcb.imports.push_back(r.u32(h[OImports] + 4 * k));

    for (uint32_t n = 0; n < h[NProcs] && r.ok(); ++n) {
        uint32_t p[ProcFields];
        ProcDef proc;
        if (v6) {
            uint32_t q[ProcFields6];
            for (int k = 0; k < ProcFields6; ++k) q[k] = r.u32(h[OProcsTab] + 4 * (ProcFields6 * n + k));
            if (q[NPubVars6] || q[OExitCode6]) {
                error = "usa variables públicas u ONEXIT, que este intérprete todavía no tiene";
                return std::nullopt;
            }
            proc.flags = q[Flags6];
            const uint32_t map6[ProcFields] = {q[ID6], q[NParams6], q[NPriVars6], q[NPriStrings6], q[NSentences6],
                                               q[SPrivate6], q[SCode6], q[OPrivate6], q[OPriVars6], q[OPriStrings6],
                                               q[OCode6], q[OSentences6]};
            std::copy(map6, map6 + ProcFields, p);
        } else {
            for (int k = 0; k < ProcFields; ++k) p[k] = r.u32(h[OProcsTab] + 4 * (ProcFields * n + k));
        }
        proc.name = dcb.name_of(p[ID]);
        proc.params = p[NParams] == 0xffffffffu ? 0 : static_cast<int>(p[NParams]);  // -1: the program
        proc.privates = r.bytes(p[OPrivate], p[SPrivate]);
        const std::vector<uint8_t> code = r.bytes(p[OCode], p[SCode]);
        proc.code.resize(code.size() / 4);
        std::memcpy(proc.code.data(), code.data(), proc.code.size() * 4);
        proc.code.push_back(0);  // an END after the last word, should a jump land there
        for (uint32_t k = 0; k < p[NPriStrings]; ++k) proc.strings.push_back(r.u32(p[OPriStrings] + 4 * k));
        proc.vars = r.vars(p[OPriVars], p[NPriVars]);
        if (static_cast<size_t>(proc.params) * 4 > proc.privates.size()) proc.privates.resize(proc.params * 4u);
        dcb.procs.push_back(std::move(proc));
    }
    if (!r.ok() || dcb.procs.empty()) {
        error = "el archivo está cortado o dañado";
        return std::nullopt;
    }
    return dcb;
}

}  // namespace fxi
