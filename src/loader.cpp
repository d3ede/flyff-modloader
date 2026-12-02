#include "mods.hpp"
#include <fstream>

namespace {
HMODULE self = nullptr;
bool targetProcess() {
    wchar_t file[32768]{};
    const auto size = GetModuleFileNameW(nullptr, file, 32768);
    if(!size || size >= 32768) return false;
    const auto* name = wcsrchr(file, L'\\');
    return _wcsicmp(name ? name + 1 : file, L"Neuz.exe") == 0;
}
DWORD WINAPI start(void*) {
    try {
        wchar_t file[32768]{};
        const auto size = GetModuleFileNameW(self, file, 32768);
        if(!size || size >= 32768) return ERROR_BAD_PATHNAME;
        const auto root = std::filesystem::path(file).parent_path();
        // Opt-in, overwritten each launch and bounded to 256 KiB.
        std::ofstream log;
        if(GetFileAttributesW((root / L"flyff-modloader.diagnostics").c_str()) != INVALID_FILE_ATTRIBUTES)
            log.open(root / L"flyff-modloader.log", std::ios::binary | std::ios::trunc);
        modloader::load(root / L"mods", [&](const auto& path) {
            // A malformed/incompatible mod must not show a modal OS error box.
            DWORD previous = 0;
            const auto changed = SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &previous);
            const auto library = LoadLibraryExW(path.c_str(), nullptr,
                LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
            const auto error = library ? ERROR_SUCCESS : GetLastError();
            if(changed) SetThreadErrorMode(previous, nullptr);
            // Hold each successful LoadLibrary reference until process exit.
            if(log) {
                const auto name = path.filename().u8string();
                if(log.tellp() + static_cast<std::streamoff>(name.size() + 12) <= 256 * 1024) {
                    log.write(reinterpret_cast<const char*>(name.data()), name.size());
                    log << '\t' << error << '\n'; log.flush();
                }
            }
        });
        return ERROR_SUCCESS;
    } catch(...) {
        OutputDebugStringW(L"flyff-modloader: cannot read/create mods / не удалось прочитать/создать mods\n");
        return ERROR_PATH_NOT_FOUND;
    }
}
}
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if(reason == DLL_PROCESS_ATTACH) {
        self = module; DisableThreadLibraryCalls(module);
        if(targetProcess()) {
            HMODULE pinned = nullptr;
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&self), &pinned)) return FALSE;
            // Never load mods or wait under the loader lock.
            const auto thread = CreateThread(nullptr, 0, start, nullptr, 0, nullptr);
            if(!thread) return FALSE;
            CloseHandle(thread);
        }
    }
    return TRUE;
}
