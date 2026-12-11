#include "mods.hpp"
#include "factories.hpp"
#include "updates.hpp"
#include <fstream>

namespace {
HMODULE self = nullptr;
HANDLE complete = nullptr;
DWORD loaderThread = 0;
std::vector<modloader::Wrap9> wrappers;
std::vector<modloader::Wrap9Ex> extendedWrappers;
thread_local bool wrapping = false;
bool waitForMods() {
    // A mod's own startup/probe device must not wait on the thread loading it.
    return complete && GetCurrentThreadId() != loaderThread && !wrapping &&
        WaitForSingleObject(complete, INFINITE) == WAIT_OBJECT_0;
}
// Keep the 64 KiB path buffer out of DllMain's frame on DLL_THREAD_ATTACH.
// Driver-created threads can have a much smaller reserved stack than the game.
__declspec(noinline) bool targetProcess() {
    wchar_t file[32768]{};
    const auto size = GetModuleFileNameW(nullptr, file, 32768);
    if(!size || size >= 32768) return false;
    const auto* name = wcsrchr(file, L'\\');
    return _wcsicmp(name ? name + 1 : file, L"Neuz.exe") == 0;
}
DWORD WINAPI start(void*) {
    struct Finish { ~Finish() { SetEvent(complete); } } finish;
    try {
        wchar_t file[32768]{};
        const auto size = GetModuleFileNameW(self, file, 32768);
        if(!size || size >= 32768) return ERROR_BAD_PATHNAME;
        const auto root = std::filesystem::path(file).parent_path();
        // Opt-in, overwritten each launch and bounded to 256 KiB.
        std::ofstream log;
        if(GetFileAttributesW((root / L"flyff-modloader.diagnostics").c_str()) != INVALID_FILE_ATTRIBUTES)
            log.open(root / L"flyff-modloader.log", std::ios::binary | std::ios::trunc);
        std::filesystem::create_directories(root / L"mods");
        auto updater=std::make_unique<modloader::updates::Updater>(root);
        const auto paths=modloader::discover(root / L"mods");
        // Apply all staged binaries before Windows can load a dependency early.
        for(const auto& path:paths) updater->prepare(path);
        for(const auto& path:paths) {
            // A malformed/incompatible mod must not show a modal OS error box.
            DWORD previous = 0;
            const auto changed = SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &previous);
            auto library = LoadLibraryExW(path.c_str(), nullptr,
                LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
            auto error = library ? ERROR_SUCCESS : GetLastError();
            if(!library && updater->rollbackFailedLoad(path)) {
                library=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
                error=library?ERROR_SUCCESS:GetLastError();
            }
            if(changed) SetThreadErrorMode(previous, nullptr);
            if(library) {
                updater->inspect(path,library);
                if(const auto callback = GetProcAddress(library, "FlyffMod_WrapDirect3D9"))
                    wrappers.push_back(reinterpret_cast<modloader::Wrap9>(callback));
                if(const auto callback = GetProcAddress(library, "FlyffMod_WrapDirect3D9Ex"))
                    extendedWrappers.push_back(reinterpret_cast<modloader::Wrap9Ex>(callback));
            }
            // Hold each successful LoadLibrary reference until process exit.
            if(log) {
                const auto name = path.filename().u8string();
                if(log.tellp() + static_cast<std::streamoff>(name.size() + 12) <= 256 * 1024) {
                    log.write(reinterpret_cast<const char*>(name.data()), name.size());
                    log << '\t' << error << '\n'; log.flush();
                }
            }
        }
        modloader::updates::Updater::launch(std::move(updater));
        return ERROR_SUCCESS;
    } catch(...) {
        OutputDebugStringW(L"flyff-modloader: cannot read/create mods / не удалось прочитать/создать mods\n");
        return ERROR_PATH_NOT_FOUND;
    }
}
}
void modloader::wrap(IDirect3D9** factory) {
    if(!waitForMods()) return;
    struct Scope { Scope() { wrapping=true; } ~Scope() { wrapping=false; } } scope;
    for(const auto callback : wrappers) callback(factory);
}
void modloader::wrap(IDirect3D9Ex** factory) {
    if(!waitForMods()) return;
    struct Scope { Scope() { wrapping=true; } ~Scope() { wrapping=false; } } scope;
    for(const auto callback : extendedWrappers) callback(factory);
}
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if(reason == DLL_PROCESS_ATTACH) {
        self = module; DisableThreadLibraryCalls(module);
        if(targetProcess()) {
            HMODULE pinned = nullptr;
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&self), &pinned)) return FALSE;
            // Never load mods or wait under the loader lock.
            complete = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if(!complete) return FALSE;
            const auto thread = CreateThread(nullptr, 0, start, nullptr, 0, &loaderThread);
            if(!thread) return FALSE;
            CloseHandle(thread);
        }
    }
    return TRUE;
}
