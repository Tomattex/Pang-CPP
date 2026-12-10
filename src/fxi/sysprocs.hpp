#pragma once
// Fénix's system functions (sysprocs.h), each one handed to the runtime's own.
#include <cstdint>

namespace fxi {

class Vm;
class Instance;

using SysFunc = int32_t (*)(Vm& vm, Instance& self, int32_t* args);

struct SysProc {
    int code;
    const char* name;
    const char* params;  // one letter per stack word: I int, S string, F float, P pointer, V+ variable + its type
    int stack_params;
    SysFunc fn;  // nullptr: not done (yet)
};

// The function `code` calls in the program being run (fxi 0.84's numbering,
// then the libraries it imports), nullptr if there is none.
const SysProc* sysproc(int code);

// Runs it; the string parameters are let go afterwards, as Fénix's do.
int32_t call(const SysProc& f, Vm& vm, Instance& self, int32_t* args);

// Matches the program's imports (DLLs) with the functions they add.
void setup_sysprocs(const Vm& vm);

// --window: set_mode() always opens a window, whatever the game chose.
void force_window(bool on);

}  // namespace fxi
