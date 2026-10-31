#pragma once
// Everything a translated PiX Pang process needs: the Fénix runtime, the
// game's globals and the declaration of every process.
#include <string>

#include "engine/fenix.hpp"
#include "game/globals.hpp"
#include "game/online.hpp"
#include "game/procs.hpp"
#include "game/video.hpp"

using namespace fx;

// Fénix `id.local` for another process: P(father).x, P(toca).alto...
// Killed processes stay reachable until the end of the frame, like in Fénix.
// An id that no longer exists gives a scratch object, so reads return zeros
// and writes are lost instead of crashing.
Proc& P(int id);

// argv[n] as Fénix sees it: "" past the last argument.
std::string arg(int n);

// Fénix (like DIV) treats a value as true when it is odd: If(2) does not run.
// Comparisons give 0/1 and process ids are always odd, so this only matters
// for plain numbers used as conditions.
inline bool odd(int v) { return (v & 1) != 0; }

// The program's main process (the BEGIN block of pixpang.prg).
struct Main : Proc {
    fx::Task run() override;
};
