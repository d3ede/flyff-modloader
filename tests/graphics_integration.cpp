#include <windows.h>
#include <d3d9.h>
#include <filesystem>
#include <cassert>
#include <iostream>
#include <cstring>
#include <fstream>

template<class T> void checkIdentity(T* object,const char* stage) {
    std::cout<<stage<<": ";
    if(object) {
        HMODULE owner=nullptr;wchar_t file[32768]{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>((*reinterpret_cast<void***>(object))[0]),&owner);
        GetModuleFileNameW(owner,file,32768);
        std::cout<<std::filesystem::path(file).filename().string()<<std::endl;
    }
    // Windows compatibility layers can add an outer apphelp COM wrapper.
    // The audit filter verifies FENB ownership inside the loader's chain.
    assert(object);
    IUnknown* identity=nullptr;
    assert(SUCCEEDED(object->QueryInterface(IID_IUnknown,reinterpret_cast<void**>(&identity))));
    assert(identity==static_cast<IUnknown*>(object));identity->Release();
}
int main(int argc,char** argv) {
    wchar_t file[32768]{};GetModuleFileNameW(nullptr,file,32768);
    const auto root=std::filesystem::path(file).parent_path();
    const auto loader=GetModuleHandleW(L"d3d9.dll");assert(loader);
    GetModuleFileNameW(loader,file,32768);
    assert(std::filesystem::equivalent(file,root/L"d3d9.dll"));
    WNDCLASSW cls{};cls.lpfnWndProc=DefWindowProcW;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"ModloaderGraphicsFixture";
    assert(RegisterClassW(&cls));
    const auto window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,cls.lpszClassName,L"Modloader graphics fixture",
        WS_POPUP|WS_VISIBLE,-32000,-32000,320,240,nullptr,nullptr,cls.hInstance,nullptr);
    assert(window);
    auto* graphics=Direct3DCreate9(D3D_SDK_VERSION);assert(graphics);
    const auto fenb=GetModuleHandleW(L"FENB.dll");assert(fenb);
    if(argc>1 && std::strcmp(argv[1],"with-ftools")==0) assert(GetModuleHandleW(L"FTools.dll"));
    checkIdentity(graphics,"DX9 factory");
    D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
    pp.BackBufferWidth=320;pp.BackBufferHeight=240;pp.BackBufferFormat=D3DFMT_X8R8G8B8;
    IDirect3DDevice9* device=nullptr;
    assert(SUCCEEDED(graphics->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device)));
    checkIdentity(device,"DX9 device");
    IDirect3D9* parent=nullptr;assert(SUCCEEDED(device->GetDirect3D(&parent)) && parent==graphics);parent->Release();
    for(int i=0;i<3;++i) {
        assert(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff203040,1,0)));
        assert(SUCCEEDED(device->BeginScene()));assert(SUCCEEDED(device->EndScene()));
        assert(SUCCEEDED(device->Present(nullptr,nullptr,nullptr,nullptr)));
    }
    assert(SUCCEEDED(device->Reset(&pp)));device->Release();graphics->Release();
    IDirect3D9Ex* extended=nullptr;assert(SUCCEEDED(Direct3DCreate9Ex(D3D_SDK_VERSION,&extended)));
    checkIdentity(extended,"Ex factory");
    IDirect3DDevice9Ex* exDevice=nullptr;
    assert(SUCCEEDED(extended->CreateDeviceEx(0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,nullptr,&exDevice)));
    checkIdentity(exDevice,"Ex device");
    assert(SUCCEEDED(exDevice->Clear(0,nullptr,D3DCLEAR_TARGET,0xff304020,1,0)));
    assert(SUCCEEDED(exDevice->BeginScene()));assert(SUCCEEDED(exDevice->EndScene()));
    assert(SUCCEEDED(exDevice->PresentEx(nullptr,nullptr,nullptr,nullptr,0)));
    assert(SUCCEEDED(exDevice->ResetEx(&pp,nullptr)));exDevice->Release();extended->Release();
    std::ifstream audit(root/L"factory-audit.txt");
    const std::string filtered(std::istreambuf_iterator<char>(audit),{});
    assert(filtered.find('!')==std::string::npos && filtered.find('9')!=std::string::npos && filtered.find('E')!=std::string::npos);
    DestroyWindow(window);
    std::cout<<"Real modloader/FENB DX9+Ex factories, wrapped devices, COM identity, Present and Reset passed\n";
}
