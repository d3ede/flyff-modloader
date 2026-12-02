#include <windows.h>
#include <cwchar>
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if(reason != DLL_PROCESS_ATTACH) return TRUE;
    wchar_t file[32768]{}, executable[32768]{};
    GetModuleFileNameW(module, file, 32768); GetModuleFileNameW(nullptr, executable, 32768);
    auto* leaf = wcsrchr(executable, L'\\'); if(!leaf) return FALSE;
    wcscpy_s(leaf + 1, 32768 - (leaf + 1 - executable), L"loaded.txt");
    const auto output = CreateFileW(executable, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if(output == INVALID_HANDLE_VALUE) return FALSE;
    const auto* name = wcsrchr(file, L'\\'); name = name ? name + 1 : file;
    char text[1024]{}; const auto size = WideCharToMultiByte(CP_UTF8, 0, name, -1, text, 1024, nullptr, nullptr);
    DWORD written = 0;
    if(size) { WriteFile(output, text, size - 1, &written, nullptr); WriteFile(output, "\n", 1, &written, nullptr); }
    CloseHandle(output); return TRUE;
}
