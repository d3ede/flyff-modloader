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
