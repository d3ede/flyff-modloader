#include "factories.hpp"
extern "C" FARPROC __cdecl resolve(unsigned);

extern "C" IDirect3D9* WINAPI Factory9(UINT sdk) {
    using Create = IDirect3D9* (WINAPI*)(UINT);
    auto* result = reinterpret_cast<Create>(resolve(21))(sdk);
    if(result) modloader::wrap(&result);
    return result;
}
extern "C" HRESULT WINAPI Factory9Ex(UINT sdk, IDirect3D9Ex** result) {
    using Create = HRESULT (WINAPI*)(UINT, IDirect3D9Ex**);
    const auto status = reinterpret_cast<Create>(resolve(22))(sdk, result);
    if(SUCCEEDED(status) && result && *result) modloader::wrap(result);
    return status;
}
extern "C" IDirect3D9* WINAPI Factory9On12(UINT sdk, void* overrides, UINT count) {
    using Create = IDirect3D9* (WINAPI*)(UINT, void*, UINT);
    auto* result = reinterpret_cast<Create>(resolve(4))(sdk, overrides, count);
    if(result) modloader::wrap(&result);
    return result;
}
extern "C" HRESULT WINAPI Factory9On12Ex(UINT sdk, void* overrides, UINT count, IDirect3D9Ex** result) {
    using Create = HRESULT (WINAPI*)(UINT, void*, UINT, IDirect3D9Ex**);
    const auto status = reinterpret_cast<Create>(resolve(5))(sdk, overrides, count, result);
    if(SUCCEEDED(status) && result && *result) modloader::wrap(result);
    return status;
}
