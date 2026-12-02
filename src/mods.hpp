#pragma once
#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <vector>

namespace modloader {
namespace fs = std::filesystem;
inline bool before(const fs::path& a, const fs::path& b) {
    const auto left = a.filename().wstring(), right = b.filename().wstring();
    const auto folded = CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE);
    return folded == CSTR_LESS_THAN || (folded == CSTR_EQUAL && left < right);
}
// Only direct, regular files. Do not follow links or change process DLL search paths.
inline std::vector<fs::path> discover(const fs::path& directory) {
    const auto attributes = GetFileAttributesW(directory.c_str());
    if(attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY) ||
       (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) throw fs::filesystem_error(
        "Invalid mods directory", directory, std::make_error_code(std::errc::not_a_directory));
    std::vector<fs::path> files;
    for(const auto& item : fs::directory_iterator(directory)) {
        const auto flags = GetFileAttributesW(item.path().c_str());
        if(flags == INVALID_FILE_ATTRIBUTES || (flags & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) continue;
        const auto extension = item.path().extension().wstring();
        if(_wcsicmp(extension.c_str(), L".dll") == 0 || _wcsicmp(extension.c_str(), L".asi") == 0)
            files.push_back(item.path());
    }
    std::sort(files.begin(), files.end(), before);
    return files;
}
template<class Load> void load(const fs::path& directory, Load&& action) {
    fs::create_directories(directory);
    for(const auto& path : discover(directory)) action(path);
}
}
