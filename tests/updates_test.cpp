#include "updates.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <cstring>

using namespace modloader;
using namespace modloader::updates;
namespace {
Bytes bytes(std::string_view text){return {text.begin(),text.end()};}
Bytes readFile(const fs::path& path){std::ifstream input(path,std::ios::binary);assert(input);return {std::istreambuf_iterator<char>(input),{}};}
void writeFile(const fs::path& path,std::span<const unsigned char> data){fs::create_directories(path.parent_path());std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(data.data()),data.size());assert(out);}
void writeText(const fs::path& path,std::string_view text){writeFile(path,bytes(text));}
template<class F> void reject(F action){bool caught=false;try{action();}catch(...){caught=true;}assert(caught);}
std::string feed(const Bytes& data,std::uint64_t build=2){return "format=1\nbuild="+std::to_string(build)+"\nsize="+std::to_string(data.size())+"\nurl=https://example.invalid/mod/latest.dll\nsha256="+sha256(data)+"\n";}
struct Fixture {
    fs::path root,mod,dir;Bytes old,next;unsigned requests=0;std::string response;bool corrupt=false,networkError=false;
    explicit Fixture(fs::path path,const Bytes& dll):root(std::move(path)),mod(root/L"mods"/L"Тест.dll"),dir(root/L"mods"/L".updates"/L"Тест.dll"),old(dll),next(dll){
        next.push_back(1);writeFile(mod,old);writeText(root/L"config.ini","keep user settings");writeText(root/L"d3d9.dll","keep root loader");response=feed(next);
    }
    void enable(){writeText(root/L"flyff-modloader.updates","");}
    Fetch fetch(){return [&](const std::wstring& url,std::size_t limit){++requests;if(networkError)throw std::runtime_error("offline");if(url==L"https://example.invalid/mod/update.ini")return bytes(response);
        assert(url==L"https://example.invalid/mod/latest.dll"&&limit==next.size());auto result=next;if(corrupt)result.back()^=1;return result;};}
    void stage(){Updater updater(root,fetch());assert(updater.active());updater.enroll(mod,{1,L"https://example.invalid/mod/update.ini"});updater.run();}
    void protectedData(){assert(readFile(root/L"config.ini")==bytes("keep user settings"));assert(readFile(root/L"d3d9.dll")==bytes("keep root loader"));}
};
}
int main(int argc,char** argv){
    assert(argc>=3);const auto root=fs::absolute(argv[1]);fs::create_directories(root);const auto dll=readFile(argv[2]);assert(x86Dll(dll));
    assert(sha256(bytes("abc"))=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    for(auto url:{L"http://example.invalid/a",L"https://user:pass@example.invalid/a",L"https://example.invalid:444/a",L"https://example.invalid/a#fragment",L"https://example.invalid/a\nb",L"https://example.invalid\\other/a",L"file:///a"})assert(!httpsUrl(url));
    assert(httpsUrl(L"https://example.invalid:443/a?token=x%20y"));
    const auto valid=feed(dll);assert(parseManifest(bytes(valid)).size==dll.size());
    for(const auto& bad:{valid+"build=3\n",valid+"extra=1\n",std::string("format=1\nbuild=-1\n"),std::string("format=1\nbuild=18446744073709551616\n")})reject([&]{parseManifest(bytes(bad));});
    for(auto replacement:{std::string("0"),std::to_string(MaxBinary+1)}){auto value=valid;const auto begin=value.find("size=")+5;value.replace(begin,value.find('\n',begin)-begin,replacement);reject([&]{parseManifest(bytes(value));});}
    auto invalid=valid;invalid.replace(invalid.find("https://"),8,"http://");reject([&]{parseManifest(bytes(invalid));});
    reject([&]{parseManifest(Bytes(MaxManifest+1,'x'));});
    assert(!x86Dll(bytes("not a DLL")));auto wrong=dll;IMAGE_DOS_HEADER dos{};std::memcpy(&dos,wrong.data(),sizeof dos);wrong[dos.e_lfanew+4]=0x64;wrong[dos.e_lfanew+5]=0x86;assert(!x86Dll(wrong));
    {
        Fixture f(root/L"disabled",dll);Updater updater(f.root,f.fetch());assert(!updater.active());updater.enroll(f.mod,{1,L"https://example.invalid/mod/update.ini"});updater.run();assert(f.requests==0&&!fs::exists(f.root/L"mods"/L".updates"));
    }
    {
        Fixture f(root/L"stage",dll);f.enable();{
            Updater updater(f.root,f.fetch());assert(updater.active());Updater second(f.root,f.fetch());assert(!second.active());
            updater.enroll(f.mod,{});updater.enroll(f.mod,{1,L"http://bad"});updater.run();assert(!f.requests);
        }
        f.stage();assert(f.requests==2&&readFile(f.mod)==f.old&&fs::exists(f.dir/L"pending.ini"));
        {Updater updater(f.root,f.fetch());updater.prepare(f.mod);}assert(readFile(f.mod)==f.next&&readFile(f.dir/L"previous.dll")==f.old&&!fs::exists(f.dir/L"pending.ini"));f.protectedData();
        // A second update retains just the immediately preceding binary.
        const auto preceding=f.next;f.next.push_back(2);f.response=feed(f.next,3);{
            Updater updater(f.root,f.fetch());updater.enroll(f.mod,{2,L"https://example.invalid/mod/update.ini"});updater.run();
        }{Updater updater(f.root,f.fetch());updater.prepare(f.mod);}assert(readFile(f.mod)==f.next&&readFile(f.dir/L"previous.dll")==preceding&&!fs::exists(f.dir/L"previous.next"));
    }
    {
        Fixture f(root/L"offline",dll);f.enable();f.networkError=true;f.stage();assert(readFile(f.mod)==f.old&&!fs::exists(f.dir/L"pending.ini"));f.protectedData();
    }
    {
        Fixture f(root/L"hash",dll);f.enable();f.corrupt=true;f.stage();assert(readFile(f.mod)==f.old&&!fs::exists(f.dir/L"pending.ini"));
    }
    {
        Fixture f(root/L"pe",dll);f.enable();f.next=bytes("not an x86 DLL");f.response=feed(f.next);f.stage();assert(readFile(f.mod)==f.old&&!fs::exists(f.dir/L"pending.ini"));
    }
    {
        Fixture f(root/L"current",dll);f.enable();f.response=feed(f.next,1);f.stage();assert(f.requests==1&&!fs::exists(f.dir/L"pending.ini"));
    }
    {
        Fixture f(root/L"optout",dll);f.enable();f.stage();writeText(fs::path(f.mod.wstring()+L".updates-disabled"),"");{
            Updater updater(f.root,f.fetch());updater.prepare(f.mod);updater.enroll(f.mod,{1,L"https://example.invalid/mod/update.ini"});updater.run();
        }assert(readFile(f.mod)==f.old&&f.requests==2);fs::remove(fs::path(f.mod.wstring()+L".updates-disabled"));fs::remove(f.root/L"flyff-modloader.updates");{
            Updater updater(f.root,f.fetch());updater.prepare(f.mod);
        }assert(readFile(f.mod)==f.old);f.enable();{Updater updater(f.root,f.fetch());updater.prepare(f.mod);}assert(readFile(f.mod)==f.next);
    }
    {
        Fixture f(root/L"manual",dll);f.enable();f.stage();auto manual=f.old;manual.push_back(9);writeFile(f.mod,manual);{Updater updater(f.root,f.fetch());updater.prepare(f.mod);}assert(readFile(f.mod)==manual&&!fs::exists(f.dir/L"pending.ini"));
    }
    {
        Fixture f(root/L"corrupt-cache",dll);f.enable();f.stage();writeText(f.dir/L"candidate.bin","corrupt");{Updater updater(f.root,f.fetch());updater.prepare(f.mod);}assert(readFile(f.mod)==f.old);f.protectedData();
    }
    {
        Fixture f(root/L"rollback",dll);f.enable();f.stage();{Updater updater(f.root,f.fetch());updater.prepare(f.mod);assert(readFile(f.mod)==f.next);assert(updater.rollbackFailedLoad(f.mod));assert(!updater.rollbackFailedLoad(root/L"other.dll"));}
        assert(readFile(f.mod)==f.old);f.requests=0;f.stage();assert(f.requests==1&&!fs::exists(f.dir/L"pending.ini"));f.protectedData();
    }
    {
        Fixture f(root/L"interrupted",dll);f.enable();f.stage();fs::copy_file(f.mod,f.dir/L"previous.next");fs::copy_file(f.dir/L"candidate.bin",f.mod,fs::copy_options::overwrite_existing);fs::remove(f.dir/L"candidate.bin");
        {Updater updater(f.root,f.fetch());updater.prepare(f.mod);assert(readFile(f.mod)==f.next&&readFile(f.dir/L"previous.dll")==f.old&&!fs::exists(f.dir/L"pending.ini"));assert(updater.rollbackFailedLoad(f.mod));}assert(readFile(f.mod)==f.old);
    }
    {
        Fixture f(root/L"locked",dll);f.enable();f.stage();const auto lock=CreateFileW(f.mod.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);assert(lock!=INVALID_HANDLE_VALUE);
        {Updater updater(f.root,f.fetch());updater.prepare(f.mod);}assert(readFile(f.mod)==f.old&&fs::exists(f.dir/L"pending.ini"));CloseHandle(lock);
        {Updater updater(f.root,f.fetch());updater.prepare(f.mod);}assert(readFile(f.mod)==f.next);
    }
    {
        Fixture f(root/L"reparse",dll);f.enable();const auto outside=root/L"unrelated-state";fs::create_directories(outside);
        if(CreateSymbolicLinkW((f.root/L"mods"/L".updates").c_str(),outside.c_str(),SYMBOLIC_LINK_FLAG_DIRECTORY|2)){
            Updater updater(f.root,f.fetch());assert(!updater.active()&&fs::is_empty(outside));
            std::cout<<"Reparse update directory rejected\n";
        }else std::cout<<"Reparse fixture unavailable: Windows symbolic-link privilege/developer mode\n";
    }
    {
        Fixture f(root/L"already-loaded",dll);f.enable();f.stage();const auto loaded=LoadLibraryW(f.mod.c_str());assert(loaded);
        {Updater updater(f.root,f.fetch());updater.prepare(f.mod);}assert(readFile(f.mod)==f.old&&fs::exists(f.dir/L"pending.ini"));FreeLibrary(loaded);
        {Updater updater(f.root,f.fetch());updater.prepare(f.mod);}assert(readFile(f.mod)==f.next);
    }
    if(argc>=4){const auto module=LoadLibraryW(fs::absolute(argv[3]).c_str());assert(module);const auto info=describe(module);assert(info.build==17&&info.manifest==L"https://example.invalid/mod/update.ini");FreeLibrary(module);}
    if(argc>=5&&std::string(argv[4])!="--network"){
        Fixture f(root/L"failed-load",dll);f.enable();f.next=readFile(argv[4]);f.response=feed(f.next);f.stage();
        Updater updater(f.root,f.fetch());updater.prepare(f.mod);assert(readFile(f.mod)==f.next);
        DWORD previous=0;assert(SetThreadErrorMode(SEM_FAILCRITICALERRORS|SEM_NOOPENFILEERRORBOX,&previous));
        assert(!LoadLibraryW(f.mod.c_str()));assert(updater.rollbackFailedLoad(f.mod));
        const auto restored=LoadLibraryW(f.mod.c_str());assert(restored);FreeLibrary(restored);SetThreadErrorMode(previous,nullptr);
        assert(readFile(f.mod)==f.old);f.protectedData();
    }
    if((argc>=5&&std::string(argv[4])=="--network")||(argc>=6&&std::string(argv[5])=="--network")){
        const auto response=download(L"https://api.github.com/repos/d3ede/flyff-modloader",65536);const std::string text(response.begin(),response.end());assert(text.find("d3ede/flyff-modloader")!=std::string::npos);
        reject([&]{download(L"https://api.github.com/repos/d3ede/flyff-modloader",16);});
        const std::wstring release=L"https://github.com/d3ede/flyff-modloader/releases/download/f1/flyff-modloader-f1-windows-x86.zip";
        const auto archive=download(release,8*1024*1024),checksum=download(release+L".sha256",512);
        assert(checksum.size()>=64&&sha256(archive)==std::string(checksum.begin(),checksum.begin()+64));
        std::cout<<"Live HTTPS transport, GitHub asset redirects, SHA-256 and response-size bound passed\n";
    }
    std::cout<<"Optional update ABI, strict manifest/URL/PE/hash checks, no-network opt-out, background staging, restart install, one backup, manual replacement, corruption, locks, interrupted recovery and load-failure rollback passed\n";
}
