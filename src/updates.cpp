#include "updates.hpp"
#include <bcrypt.h>
#include <array>
#include <charconv>
#include <cstring>
#include <map>
#include <set>
#include <stdexcept>

namespace modloader::updates {
namespace {
void require(bool ok){if(!ok)throw std::runtime_error("Mod update validation failed");}
bool plain(const fs::path& path,bool directory=false){const auto a=GetFileAttributesW(path.c_str());return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_REPARSE_POINT)&&bool(a&FILE_ATTRIBUTE_DIRECTORY)==directory;}
void mkdir(const fs::path& path){if(!fs::exists(path))fs::create_directory(path);require(plain(path,true));}
struct File {HANDLE h=INVALID_HANDLE_VALUE;~File(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}};
Bytes read(const fs::path& path,std::size_t limit){
    require(plain(path));File file{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
    require(file.h!=INVALID_HANDLE_VALUE);LARGE_INTEGER size{};require(GetFileSizeEx(file.h,&size)&&size.QuadPart>=0&&std::uint64_t(size.QuadPart)<=limit);
    Bytes data(static_cast<std::size_t>(size.QuadPart));DWORD count=0;
    require(data.empty()||(ReadFile(file.h,data.data(),static_cast<DWORD>(data.size()),&count,nullptr)&&count==data.size()));return data;
}
void erase(const fs::path& path){if(fs::exists(path)){require(plain(path));require(DeleteFileW(path.c_str()));}}
void write(const fs::path& path,std::span<const unsigned char> data){
    require(!fs::exists(path));File file{CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr)};
    require(file.h!=INVALID_HANDLE_VALUE);DWORD count=0;require(WriteFile(file.h,data.data(),static_cast<DWORD>(data.size()),&count,nullptr)&&count==data.size()&&FlushFileBuffers(file.h));
}
void move(const fs::path& from,const fs::path& to){
    require(plain(from));require(!fs::exists(to)||plain(to));
    for(unsigned attempt=0;attempt<20;++attempt){
        if(MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return;
        const auto error=GetLastError();
        if(error!=ERROR_ACCESS_DENIED&&error!=ERROR_SHARING_VIOLATION&&error!=ERROR_LOCK_VIOLATION)break;
        if(attempt<19)Sleep(25); // Short-lived scanner/loader image locks; never wait indefinitely.
    }
    require(false);
}
std::string narrow(std::wstring_view value){std::string out;for(auto c:value){require(c>0&&c<128);out+=static_cast<char>(c);}return out;}
std::wstring wide(std::string_view value){return {value.begin(),value.end()};}
std::uint64_t number(std::string_view value){std::uint64_t result=0;const auto [end,error]=std::from_chars(value.data(),value.data()+value.size(),result);require(!value.empty()&&error==std::errc{}&&end==value.data()+value.size()&&value[0]>='0'&&value[0]<='9');return result;}
std::string digest(std::string value){require(value.size()==64);for(auto& c:value){if(c>='A'&&c<='F')c=static_cast<char>(c-'A'+'a');require((c>='0'&&c<='9')||(c>='a'&&c<='f'));}return value;}
std::map<std::string,std::string> fields(std::span<const unsigned char> bytes,const std::set<std::string>& expected){
    require(!bytes.empty()&&bytes.size()<=MaxManifest);std::string text(bytes.begin(),bytes.end());
    for(unsigned char c:text)require(c==10||c==13||(c>=32&&c<=126));
    std::map<std::string,std::string> result;
    for(std::size_t at=0;at<text.size();){auto end=text.find('\n',at);if(end==std::string::npos)end=text.size();auto line=text.substr(at,end-at);at=end+1;if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty())continue;
        const auto split=line.find('=');require(split!=std::string::npos&&split>0);const auto key=line.substr(0,split);require(expected.contains(key)&&!result.contains(key));result.emplace(key,line.substr(split+1));}
    require(result.size()==expected.size()&&result.at("format")=="1");return result;
}
Manifest manifest(const std::map<std::string,std::string>& data){
    Manifest m{number(data.at("build")),number(data.at("size")),wide(data.at("url")),digest(data.at("sha256"))};
    require(m.build&&m.size&&m.size<=MaxBinary&&httpsUrl(m.url));return m;
}
struct Pending {Manifest release;std::string base;std::wstring feed;};
Pending pending(const fs::path& dir){const auto values=fields(read(dir/L"pending.ini",MaxManifest),{"format","build","size","url","sha256","base","feed"});
    Pending p{manifest(values),digest(values.at("base")),wide(values.at("feed"))};require(httpsUrl(p.feed));return p;}
std::string text(const Pending& p){return "format=1\nbuild="+std::to_string(p.release.build)+"\nsize="+std::to_string(p.release.size)+"\nurl="+narrow(p.release.url)+"\nsha256="+p.release.hash+"\nbase="+p.base+"\nfeed="+narrow(p.feed)+"\n";}
void store(const fs::path& path,std::string_view value){auto temporary=path;temporary+=L".tmp";erase(temporary);write(temporary,{reinterpret_cast<const unsigned char*>(value.data()),value.size()});move(temporary,path);}
void logFailure(){OutputDebugStringW(L"flyff-modloader: mod update skipped / обновление мода пропущено\n");}
bool promote(const fs::path& dir,const Pending& p){
    const auto next=dir/L"previous.next",old=dir/L"previous.dll";
    if(fs::exists(next)){require(sha256(read(next,MaxBinary))==p.base);move(next,old);}
    return plain(old)&&sha256(read(old,MaxBinary))==p.base;
}
}
std::string sha256(std::span<const unsigned char> bytes){
    BCRYPT_ALG_HANDLE algorithm=nullptr;require(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0);
    struct Close {BCRYPT_ALG_HANDLE h;~Close(){BCryptCloseAlgorithmProvider(h,0);}} close{algorithm};
    DWORD length=0,count=0;require(BCryptGetProperty(algorithm,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&length),sizeof length,&count,0)>=0);
    Bytes object(length);BCRYPT_HASH_HANDLE hash=nullptr;require(BCryptCreateHash(algorithm,&hash,object.data(),length,nullptr,0,0)>=0);
    struct Destroy {BCRYPT_HASH_HANDLE h;~Destroy(){BCryptDestroyHash(h);}} destroy{hash};
    std::array<unsigned char,32> output{};require(bytes.size()<=MaxBinary&&BCryptHashData(hash,const_cast<PUCHAR>(bytes.data()),static_cast<ULONG>(bytes.size()),0)>=0&&BCryptFinishHash(hash,output.data(),output.size(),0)>=0);
    constexpr char digits[]="0123456789abcdef";std::string result;for(auto c:output){result+=digits[c>>4];result+=digits[c&15];}return result;
}
bool x86Dll(std::span<const unsigned char> bytes){
    auto value=[&]<class T>(std::size_t at,T& out){if(at>bytes.size()||sizeof out>bytes.size()-at)return false;std::memcpy(&out,bytes.data()+at,sizeof out);return true;};
    IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS32 nt{};
    if(!value(0,dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<64||!value(static_cast<std::size_t>(dos.e_lfanew),nt)||nt.Signature!=IMAGE_NT_SIGNATURE||
       nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_I386||!(nt.FileHeader.Characteristics&IMAGE_FILE_DLL)||nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC||
       nt.FileHeader.SizeOfOptionalHeader!=sizeof(IMAGE_OPTIONAL_HEADER32)||!nt.FileHeader.NumberOfSections||nt.FileHeader.NumberOfSections>96||
       nt.OptionalHeader.SizeOfHeaders>bytes.size()||!nt.OptionalHeader.SizeOfImage||nt.OptionalHeader.SizeOfImage>256*1024*1024)return false;
    const auto table=static_cast<std::size_t>(dos.e_lfanew)+24+nt.FileHeader.SizeOfOptionalHeader;
    if(table+nt.FileHeader.NumberOfSections*sizeof(IMAGE_SECTION_HEADER)>nt.OptionalHeader.SizeOfHeaders)return false;
    for(unsigned i=0;i<nt.FileHeader.NumberOfSections;++i){IMAGE_SECTION_HEADER s{};if(!value(table+i*sizeof s,s)||s.PointerToRawData>bytes.size()||s.SizeOfRawData>bytes.size()-s.PointerToRawData||
        s.VirtualAddress>=nt.OptionalHeader.SizeOfImage||s.Misc.VirtualSize>nt.OptionalHeader.SizeOfImage-s.VirtualAddress)return false;}
    return true;
}
Manifest parseManifest(std::span<const unsigned char> bytes){return manifest(fields(bytes,{"format","build","size","url","sha256"}));}
Info describe(HMODULE module){
    Info result;const auto callback=reinterpret_cast<FlyffModGetUpdateInfoV1>(GetProcAddress(module,"FlyffMod_GetUpdateInfo"));if(!callback)return result;
    FlyffModUpdateInfoV1 info{};info.size=sizeof info;info.abi=FLYFF_MOD_UPDATE_ABI_V1;
    if(!callback(&info)||info.size!=sizeof info||info.abi!=FLYFF_MOD_UPDATE_ABI_V1||!info.build)return result;
    const auto end=std::find(std::begin(info.manifestUrl),std::end(info.manifestUrl),L'\0');if(end==std::end(info.manifestUrl))return result;
    std::wstring url(std::begin(info.manifestUrl),end);if(httpsUrl(url))result={info.build,std::move(url)};return result;
}
Updater::Updater(fs::path root,Fetch fetch):root_(fs::absolute(root).lexically_normal()),mods_(root_/L"mods"),state_(mods_/L".updates"),fetch_(std::move(fetch)){
    try {if(!plain(root_,true)||!plain(root_/L"flyff-modloader.updates")||!plain(mods_,true))return;
        mkdir(state_);if(fs::exists(state_/L"lock")&&!plain(state_/L"lock"))return;
        lock_=CreateFileW((state_/L"lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    }catch(...){logFailure();}
}
Updater::~Updater(){if(active())CloseHandle(lock_);}
bool Updater::enabled(const fs::path& mod) const {
    const auto extension=mod.extension().wstring();return active()&&plain(root_/L"flyff-modloader.updates")&&plain(mods_,true)&&plain(state_,true)&&
        plain(root_,true)&&mod.parent_path()==mods_&&(_wcsicmp(extension.c_str(),L".dll")==0||_wcsicmp(extension.c_str(),L".asi")==0)&&
        !fs::exists(fs::path(mod.wstring()+L".updates-disabled"))&&plain(mod);
}
fs::path Updater::directory(const fs::path& mod) const {return state_/mod.filename();}
void Updater::prepare(const fs::path& mod) noexcept {try{
    if(!enabled(mod))return;
    HMODULE loaded=nullptr;
    if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,mod.c_str(),&loaded))return;
    const auto dir=directory(mod);if(!fs::exists(dir))return;require(plain(dir,true));if(!plain(dir/L"pending.ini"))return;
    const auto p=pending(dir);auto current=read(mod,MaxBinary);const auto hash=sha256(current);
    if(hash==p.release.hash){installed_.push_back(mod);if(promote(dir,p))erase(dir/L"pending.ini");return;}
    if(hash!=p.base){erase(dir/L"pending.ini");erase(dir/L"candidate.bin");return;}
    const auto candidate=read(dir/L"candidate.bin",MaxBinary);require(candidate.size()==p.release.size&&sha256(candidate)==p.release.hash&&x86Dll(candidate));
    erase(dir/L"previous.next");write(dir/L"previous.next",current);require(sha256(read(dir/L"previous.next",MaxBinary))==p.base);
    move(dir/L"candidate.bin",mod);installed_.push_back(mod);
    require(sha256(read(mod,MaxBinary))==p.release.hash);require(promote(dir,p));erase(dir/L"pending.ini");
}catch(...){logFailure();}}
bool Updater::rollbackFailedLoad(const fs::path& mod) noexcept {try{
    if(!enabled(mod)||std::find(installed_.begin(),installed_.end(),mod)==installed_.end())return false;
    const auto dir=directory(mod);require(plain(dir,true));const auto rejected=sha256(read(mod,MaxBinary));
    // Recovery may have stopped between the atomic DLL swap and backup promotion.
    if(plain(dir/L"pending.ini"))require(promote(dir,pending(dir)));
    const auto previous=read(dir/L"previous.dll",MaxBinary);require(x86Dll(previous));
    store(dir/L"rejected.sha256",rejected);erase(dir/L"restore.tmp");write(dir/L"restore.tmp",previous);move(dir/L"restore.tmp",mod);
    erase(dir/L"pending.ini");installed_.erase(std::remove(installed_.begin(),installed_.end(),mod),installed_.end());return true;
}catch(...){logFailure();return false;}}
void Updater::inspect(const fs::path& mod,HMODULE module) noexcept {try{
    if(enabled(mod))enroll(mod,describe(module));
}catch(...){logFailure();}}
void Updater::enroll(const fs::path& mod,const Info& info) noexcept {try{
    if(!enabled(mod)||!info.build||!httpsUrl(info.manifest)||jobs_.size()>=64)return;
    for(const auto& job:jobs_)if(job.mod==mod)return;
    jobs_.push_back({mod,info,sha256(read(mod,MaxBinary))});
}catch(...){logFailure();}}
void Updater::run() noexcept {
    const auto started=GetTickCount64();
    for(const auto& job:jobs_){if(GetTickCount64()-started>180000)break;try{
        if(!enabled(job.mod))continue;const auto dir=directory(job.mod);mkdir(dir);if(fs::exists(dir/L"pending.ini"))continue;
        require(sha256(read(job.mod,MaxBinary))==job.base);
        const auto m=parseManifest(fetch_(job.info.manifest,MaxManifest));if(m.build<=job.info.build||m.hash==job.base)continue;
        if(plain(dir/L"rejected.sha256")){const auto rejected=read(dir/L"rejected.sha256",64);if(std::string(rejected.begin(),rejected.end())==m.hash)continue;}
        auto bytes=fetch_(m.url,static_cast<std::size_t>(m.size));require(bytes.size()==m.size&&sha256(bytes)==m.hash&&x86Dll(bytes));
        if(!enabled(job.mod))continue;require(sha256(read(job.mod,MaxBinary))==job.base);
        erase(dir/L"candidate.tmp");write(dir/L"candidate.tmp",bytes);move(dir/L"candidate.tmp",dir/L"candidate.bin");
        store(dir/L"pending.ini",text({m,job.base,job.info.manifest}));
    }catch(...){logFailure();}}
}
namespace {DWORD WINAPI worker(void* context){std::unique_ptr<Updater> owned(static_cast<Updater*>(context));owned->run();return 0;}}
void Updater::launch(std::unique_ptr<Updater> updater) noexcept {
    if(!updater||!updater->active()||updater->jobs_.empty())return;
    auto* raw=updater.release();
    const auto thread=CreateThread(nullptr,0,worker,raw,0,nullptr);
    if(thread)CloseHandle(thread);else delete raw;
}
}
