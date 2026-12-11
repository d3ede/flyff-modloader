#pragma once
#include "mods.hpp"
#include "flyff_mod_updates.h"
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <memory>

namespace modloader::updates {
constexpr std::size_t MaxBinary=64*1024*1024, MaxManifest=8192;
using Bytes=std::vector<unsigned char>;
using Fetch=std::function<Bytes(const std::wstring&,std::size_t)>;
struct Info {std::uint64_t build=0;std::wstring manifest;};
struct Manifest {std::uint64_t build=0,size=0;std::wstring url;std::string hash;};
bool httpsUrl(std::wstring_view url);
Manifest parseManifest(std::span<const unsigned char> bytes);
std::string sha256(std::span<const unsigned char> bytes);
bool x86Dll(std::span<const unsigned char> bytes);
Info describe(HMODULE module);
Bytes download(const std::wstring& url,std::size_t limit);

class Updater {
public:
    explicit Updater(fs::path root,Fetch fetch=download);
    ~Updater();
    Updater(const Updater&)=delete;
    Updater& operator=(const Updater&)=delete;
    bool active() const {return lock_!=INVALID_HANDLE_VALUE;}
    void prepare(const fs::path& mod) noexcept;
    bool rollbackFailedLoad(const fs::path& mod) noexcept;
    void inspect(const fs::path& mod,HMODULE module) noexcept;
    void enroll(const fs::path& mod,const Info& info) noexcept;
    void run() noexcept;
    static void launch(std::unique_ptr<Updater> updater) noexcept;
private:
    struct Job {fs::path mod;Info info;std::string base;};
    fs::path root_,mods_,state_;
    Fetch fetch_;
    HANDLE lock_=INVALID_HANDLE_VALUE;
    std::vector<Job> jobs_;
    std::vector<fs::path> installed_;
    bool enabled(const fs::path& mod) const;
    fs::path directory(const fs::path& mod) const;
};
}
