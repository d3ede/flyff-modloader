#include <windows.h>
#include <d3d9.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cassert>
#include <string>
#include "mods.hpp"
DWORD WINAPI smallThread(void*) {return 0;}
int main(int argc, char** argv) {
    assert(argc == 2);
    wchar_t file[32768]{}; GetModuleFileNameW(nullptr, file, 32768);
    const auto root = std::filesystem::path(file).parent_path();
    // This executable imports d3d9 before main, as a real DX9 game does.
    const auto proxy = GetModuleHandleW(L"d3d9.dll"); assert(proxy);
    GetModuleFileNameW(proxy, file, 32768);
    assert(std::filesystem::equivalent(file, root / "d3d9.dll"));
    const auto thread=CreateThread(nullptr,32768,smallThread,nullptr,STACK_SIZE_PARAM_IS_A_RESERVATION,nullptr);
    assert(thread && WaitForSingleObject(thread,5000)==WAIT_OBJECT_0);CloseHandle(thread);
    for(unsigned i = 16; i <= 38; ++i) assert(GetProcAddress(proxy, MAKEINTRESOURCEA(i)));
    for(int i = 0; i < 16; ++i) {
        auto* d3d = Direct3DCreate9(D3D_SDK_VERSION); assert(d3d); assert(d3d->GetAdapterCount()); d3d->Release();
        IDirect3D9Ex* extended = nullptr;
        assert(SUCCEEDED(Direct3DCreate9Ex(D3D_SDK_VERSION, &extended))); extended->Release();
        D3DPERF_SetMarker(0, L"modloader forwarding fixture"); D3DPERF_GetStatus();
        D3DPERF_BeginEvent(0, L"fixture"); D3DPERF_EndEvent();
    }
    const bool empty = std::string(argv[1]) == "empty";
    const bool inert = std::string(argv[1]) == "inert";
    if(inert) { Sleep(300); assert(!std::filesystem::exists(root / "mods")); return 0; }
    const auto until = GetTickCount64() + 10000;
    const std::string expected = "10-alpha.ASI\n2-beta.dll\nZ-last.DLL\n\xd0\xaf.asi\n";
    std::string actual;
    do {
        if(empty && std::filesystem::is_directory(root / "mods")) break;
        std::ifstream input(root / "loaded.txt", std::ios::binary);
        actual.assign(std::istreambuf_iterator<char>(input), {});
        if(actual == expected) break;
        Sleep(25);
    } while(GetTickCount64() < until);
    if(empty) { assert(std::filesystem::is_directory(root / "mods")); assert(std::filesystem::is_empty(root / "mods")); }
    else {
        assert(actual == expected);
        // The invalid first file must not prevent subsequent plugin loads.
        std::ifstream log(root / "flyff-modloader.log", std::ios::binary);
        const std::string text(std::istreambuf_iterator<char>(log), {});
        assert(text.starts_with("00-broken.dll\t") && !text.starts_with("00-broken.dll\t0\n"));
        assert(text.find("10-alpha.ASI\t0\n") != std::string::npos);
        std::ifstream wrapping(root / "wrapped.txt", std::ios::binary);
        const std::string wrapped(std::istreambuf_iterator<char>(wrapping), {});
        std::string expectedWrapping;
        for(int i=0;i<32;++i) expectedWrapping+=expected; // DX9 + Ex, sixteen calls each.
        assert(wrapped==expectedWrapping);
    }
    std::cout << "DX9 forwarding, ordinals and mod startup passed: " << argv[1] << '\n';
}
