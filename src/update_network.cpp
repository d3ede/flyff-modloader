#include "updates.hpp"
#include <winhttp.h>
#include <array>
#include <stdexcept>

namespace modloader::updates {
namespace {
struct Internet {HINTERNET value=nullptr;~Internet(){if(value)WinHttpCloseHandle(value);}operator HINTERNET() const{return value;}};
URL_COMPONENTS split(std::wstring_view url) {
    URL_COMPONENTS parts{};parts.dwStructSize=sizeof parts;
    parts.dwHostNameLength=parts.dwUrlPathLength=parts.dwExtraInfoLength=parts.dwUserNameLength=parts.dwPasswordLength=DWORD(-1);
    if(url.empty()||url.size()>2047||!url.starts_with(L"https://"))throw std::runtime_error("Invalid HTTPS URL");
    for(auto c:url)if(c<=32||c>=127||c==L'\\'||c==L'#')throw std::runtime_error("Invalid URL character");
    if(!WinHttpCrackUrl(url.data(),static_cast<DWORD>(url.size()),0,&parts)||parts.nScheme!=INTERNET_SCHEME_HTTPS||
       parts.nPort!=INTERNET_DEFAULT_HTTPS_PORT||!parts.dwHostNameLength||parts.dwUserNameLength||parts.dwPasswordLength)
        throw std::runtime_error("Invalid HTTPS origin");
    return parts;
}
}
bool httpsUrl(std::wstring_view url){try{split(url);return true;}catch(...){return false;}}
Bytes download(const std::wstring& initial,std::size_t limit) {
    if(limit>MaxBinary)throw std::runtime_error("Download bound");
    const auto started=GetTickCount64();auto url=initial;
    Internet session{WinHttpOpen(L"flyff-modloader-updates/1",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session||!WinHttpSetTimeouts(session,3000,3000,3000,3000))throw std::runtime_error("Network session");
    for(unsigned redirects=0;redirects<=5;++redirects){
        if(GetTickCount64()-started>60000)throw std::runtime_error("Download deadline");
        auto parts=split(url);const std::wstring host(parts.lpszHostName,parts.dwHostNameLength);
        std::wstring path(parts.lpszUrlPath,parts.dwUrlPathLength);if(path.empty())path=L"/";
        if(parts.dwExtraInfoLength)path.append(parts.lpszExtraInfo,parts.dwExtraInfoLength);
        Internet connection{WinHttpConnect(session,host.c_str(),parts.nPort,0)};
        Internet request{connection?WinHttpOpenRequest(connection,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):nullptr};
        DWORD headerTimeout=3000;
        if(!request||!WinHttpSetOption(request,WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT,&headerTimeout,sizeof headerTimeout))throw std::runtime_error("Response timeout");
        DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
        if(!request||!WinHttpSetOption(request,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof disabled)||
           !WinHttpSendRequest(request,L"Cache-Control: no-cache\r\n",DWORD(-1),WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(request,nullptr))throw std::runtime_error("HTTP request");
        DWORD status=0,size=sizeof status;
        if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX))throw std::runtime_error("HTTP status");
        if(status==301||status==302||status==303||status==307||status==308){
            std::array<wchar_t,2048> location{};size=sizeof location;
            if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_LOCATION,WINHTTP_HEADER_NAME_BY_INDEX,location.data(),&size,WINHTTP_NO_HEADER_INDEX))throw std::runtime_error("Redirect bound");
            std::wstring next(location.data());
            if(next.starts_with(L"/")&&!next.starts_with(L"//"))next=L"https://"+host+next;
            if(!httpsUrl(next))throw std::runtime_error("Insecure redirect");url=std::move(next);continue;
        }
        if(status!=200)throw std::runtime_error("HTTP failure");
        Bytes result;std::array<unsigned char,32768> chunk{};
        for(;;){
            if(GetTickCount64()-started>60000)throw std::runtime_error("Download deadline");
            DWORD count=0;if(!WinHttpReadData(request,chunk.data(),static_cast<DWORD>(chunk.size()),&count))throw std::runtime_error("HTTP body");
            if(!count)return result;
            if(count>limit-result.size())throw std::runtime_error("Download size");result.insert(result.end(),chunk.begin(),chunk.begin()+count);
        }
    }
    throw std::runtime_error("Redirect limit");
}
}
