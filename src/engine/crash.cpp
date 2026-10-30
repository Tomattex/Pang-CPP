// Reports hard crashes (access violations, uncaught C++ exceptions...) with the
// failing addresses as offsets into the executable, so they can be looked up
// in the linker map (build/bin/pixpang.map).
#include "engine/crash.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace fx {

namespace {

void (*g_report)(const char*) = nullptr;
DWORD g_main_thread = 0;

std::string module_offset(uintptr_t addr) {
    HMODULE mod = nullptr;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCSTR>(addr), &mod)) {
        GetModuleFileNameA(mod, name, MAX_PATH);
        const char* base = std::strrchr(name, '\\');
        char buf[MAX_PATH + 32];
        std::snprintf(buf, sizeof buf, "%s+0x%llX", base ? base + 1 : name,
                      static_cast<unsigned long long>(addr - reinterpret_cast<uintptr_t>(mod)));
        return buf;
    }
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%llX", static_cast<unsigned long long>(addr));
    return buf;
}

// Name of the type thrown by an MSVC C++ exception (code 0xE06D7363).
std::string cpp_exception_type(const EXCEPTION_RECORD& rec) {
    if (rec.NumberParameters < 4) return {};
    const auto image = static_cast<uintptr_t>(rec.ExceptionInformation[3]);
    const auto* throw_info = reinterpret_cast<const int32_t*>(rec.ExceptionInformation[2]);
    if (!throw_info || !image) return {};
    const auto* types = reinterpret_cast<const int32_t*>(image + throw_info[3]);  // CatchableTypeArray
    if (types[0] < 1) return {};
    const auto* catchable = reinterpret_cast<const int32_t*>(image + types[1]);   // first CatchableType
    const auto* descriptor = reinterpret_cast<const char*>(image + catchable[1]);  // TypeDescriptor
    return descriptor + 2 * sizeof(void*);  // decorated name, e.g. ".?AUProcessKilled@fx@@"
}

LONG WINAPI on_crash(EXCEPTION_POINTERS* info) {
    const EXCEPTION_RECORD& rec = *info->ExceptionRecord;
    std::string msg = "Excepcion 0x";
    char code[16];
    std::snprintf(code, sizeof code, "%08lX", static_cast<unsigned long>(rec.ExceptionCode));
    msg += code;
    if (rec.ExceptionCode == 0xE06D7363) msg += " (C++ " + cpp_exception_type(rec) + ")";
    msg += GetCurrentThreadId() == g_main_thread ? " en el hilo principal" : " en otro hilo";
    msg += "\nen " + module_offset(reinterpret_cast<uintptr_t>(rec.ExceptionAddress));
    // The stack is not unwound yet: this walks back from the throw/fault.
    void* frames[48];
    const USHORT n = RtlCaptureStackBackTrace(0, 48, frames, nullptr);
    for (USHORT i = 0; i < n; ++i) {
        const std::string where = module_offset(reinterpret_cast<uintptr_t>(frames[i]));
        if (where.rfind("pixpang", 0) == 0) msg += "\n  " + where;
    }
    if (g_report) g_report(msg.c_str());
    return EXCEPTION_EXECUTE_HANDLER;
}

}  // namespace

void install_crash_handler(void (*report)(const char*)) {
    g_report = report;
    g_main_thread = GetCurrentThreadId();
    SetUnhandledExceptionFilter(on_crash);
}

}  // namespace fx

#else

namespace fx {
void install_crash_handler(void (*)(const char*)) {}
}  // namespace fx

#endif
