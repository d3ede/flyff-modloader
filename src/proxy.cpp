#include <windows.h>
#include <iterator>

namespace {
INIT_ONCE once = INIT_ONCE_STATIC_INIT;
HMODULE runtime = nullptr;
BOOL CALLBACK initialize(PINIT_ONCE, void*, void**) {
    wchar_t file[32768]{};
    const auto size = GetSystemDirectoryW(file, 32768);
    if(!size || size + 10 >= 32768) return FALSE;
    lstrcatW(file, L"\\d3d9.dll");
    runtime = LoadLibraryExW(file, nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    return runtime != nullptr;
}
constexpr const char* names[] = {
    nullptr, nullptr, nullptr, nullptr, "Direct3DCreate9On12", "Direct3DCreate9On12Ex", nullptr, nullptr,
    "Direct3DShaderValidatorCreate9", "PSGPError", "PSGPSampleTexture", "D3DPERF_BeginEvent", "D3DPERF_EndEvent",
    "D3DPERF_GetStatus", "D3DPERF_QueryRepeatFrame", "D3DPERF_SetMarker", "D3DPERF_SetOptions", "D3DPERF_SetRegion",
    "DebugSetLevel", "DebugSetMute", "Direct3D9EnableMaximizedWindowedModeShim", "Direct3DCreate9", "Direct3DCreate9Ex"
};
}
extern "C" FARPROC __cdecl resolve(unsigned index) {
    const auto lastError = GetLastError();
    FARPROC method = nullptr;
    if(index < std::size(names) && InitOnceExecuteOnce(&once, initialize, nullptr, nullptr))
        method = GetProcAddress(runtime, names[index] ? names[index] : MAKEINTRESOURCEA(index + 16));
    if(!method) {
        // An unavailable entry cannot be called with a guessed undocumented ABI.
        RaiseFailFastException(nullptr, nullptr, 0);
        TerminateProcess(GetCurrentProcess(), ERROR_PROC_NOT_FOUND);
    }
    SetLastError(lastError);
    return method;
}
// x86 tail jumps preserve the runtime's actual calling conventions and return values,
// including undocumented and ordinal-only exports. No Direct3D interfaces are wrapped.
#define STRING_IMPL(x) #x
#define STRING(x) STRING_IMPL(x)
#if defined(_MSC_VER) && !defined(__clang__)
#define THUNK(index) extern "C" __declspec(naked) void proxy##index() { \
    __asm pushfd \
    __asm pushad \
    __asm push index \
    __asm call resolve \
    __asm add esp, 4 \
    __asm mov [esp + 28], eax \
    __asm popad \
    __asm popfd \
    __asm jmp eax \
}
#else
#define THUNK(index) extern "C" __attribute__((naked)) void proxy##index() { __asm__ volatile( \
    "pushfl\n\tpushal\n\tpushl $" STRING(index) "\n\tcall _resolve\n\taddl $4, %esp\n\t" \
    "movl %eax, 28(%esp)\n\tpopal\n\tpopfl\n\tjmp *%eax"); }
#endif
THUNK(0) THUNK(1) THUNK(2) THUNK(3) THUNK(4) THUNK(5) THUNK(6) THUNK(7)
THUNK(8) THUNK(9) THUNK(10) THUNK(11) THUNK(12) THUNK(13) THUNK(14) THUNK(15)
THUNK(16) THUNK(17) THUNK(18) THUNK(19) THUNK(20) THUNK(21) THUNK(22)
