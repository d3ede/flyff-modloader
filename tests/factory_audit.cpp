#include <windows.h>
#include <d3d9.h>
#include <filesystem>
#include <fstream>
template<class T> void audit(T** factory,char type) {
    HMODULE owner=nullptr;wchar_t file[32768]{};
    const bool wrapped=factory && *factory && GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>((*reinterpret_cast<void***>(*factory))[0]),&owner) && owner==GetModuleHandleW(L"FENB.dll");
    GetModuleFileNameW(nullptr,file,32768);
    std::ofstream output(std::filesystem::path(file).parent_path()/L"factory-audit.txt",std::ios::app);
    output<<(wrapped ? type : '!')<<'\n';
}
extern "C" __declspec(dllexport) void WINAPI FlyffMod_WrapDirect3D9(IDirect3D9** value) {audit(value,'9');}
extern "C" __declspec(dllexport) void WINAPI FlyffMod_WrapDirect3D9Ex(IDirect3D9Ex** value) {audit(value,'E');}
