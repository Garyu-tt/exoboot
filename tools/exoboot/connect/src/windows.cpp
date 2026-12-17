// SPDX-License-Identifier: GPL-2.0-only
#include "connect/windows.hpp"
#include <setupapi.h>
#include <winhttp.h>
#include <shellapi.h>
#include <shlobj.h>
#include <sddl.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cwchar>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <utility>

namespace exoboot::connect {
namespace {
struct Handle {
    HANDLE value{INVALID_HANDLE_VALUE};
    explicit Handle(HANDLE v=INVALID_HANDLE_VALUE):value(v){}
    ~Handle(){if(value&&value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
};
struct Http {
    HINTERNET value{};
    explicit Http(HINTERNET v):value(v){if(!value)throw GetLastError();}
    ~Http(){if(value)WinHttpCloseHandle(value);}
    Http(const Http&)=delete;Http& operator=(const Http&)=delete;
};
struct Registry { HKEY value{};~Registry(){if(value)RegCloseKey(value);} };
constexpr auto kRun=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto kRunName=L"ExobootConnect";
constexpr std::size_t kSettingsLimit=8192;
void Check(bool result){if(!result)throw GetLastError();}
void PlainDirectory(const std::filesystem::path& path){
    if(!CreateDirectoryW(path.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)throw std::runtime_error("Cannot create Connect settings directory");
    const auto flags=GetFileAttributesW(path.c_str());
    if(flags==INVALID_FILE_ATTRIBUTES||!(flags&FILE_ATTRIBUTE_DIRECTORY)||(flags&FILE_ATTRIBUTE_REPARSE_POINT))throw std::runtime_error("Connect settings directory is not an ordinary directory");
}
std::filesystem::path PreferencesPath(){
    PWSTR raw{};const auto hr=SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DEFAULT,nullptr,&raw);
    if(FAILED(hr)||!raw)throw std::runtime_error("LocalAppData is unavailable");
    std::filesystem::path root;try{root=raw;}catch(...){CoTaskMemFree(raw);throw;}CoTaskMemFree(raw);
    const auto attr=GetFileAttributesW(root.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||(attr&FILE_ATTRIBUTE_REPARSE_POINT))throw std::runtime_error("LocalAppData is not an ordinary directory");
    root/=L"ExobootConnect";PlainDirectory(root);return root/L"settings.ini";
}
bool OrdinaryFile(const std::filesystem::path& path){
    const auto a=GetFileAttributesW(path.c_str());
    if(a==INVALID_FILE_ATTRIBUTES){const auto e=GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
    return !(a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));
}
std::wstring StartupCommand(){return L"\""+ExecutablePath()+L"\" --background";}
std::wstring Property(HDEVINFO set,SP_DEVINFO_DATA& dev,DWORD id){
    DWORD type{},needed{};SetupDiGetDeviceRegistryPropertyW(set,&dev,id,&type,nullptr,0,&needed);
    if(!needed||needed>65536)return {};
    std::vector<wchar_t> data((needed+sizeof(wchar_t)-1)/sizeof(wchar_t)+1,0);
    if(!SetupDiGetDeviceRegistryPropertyW(set,&dev,id,&type,reinterpret_cast<BYTE*>(data.data()),needed,nullptr)||type!=REG_SZ)return {};
    return std::wstring(data.data()).substr(0,256);
}
std::wstring Header(HINTERNET request,DWORD query,const wchar_t* name=WINHTTP_HEADER_NAME_BY_INDEX){
    DWORD bytes{};
    if(!WinHttpQueryHeaders(request,query,name,nullptr,&bytes,WINHTTP_NO_HEADER_INDEX)&&GetLastError()!=ERROR_INSUFFICIENT_BUFFER)throw GetLastError();
    if(!bytes||bytes>4096||bytes%sizeof(wchar_t))throw static_cast<DWORD>(ERROR_INVALID_DATA);
    std::vector<wchar_t> out(bytes/sizeof(wchar_t)+1,0);
    Check(WinHttpQueryHeaders(request,query,name,out.data(),&bytes,WINHTTP_NO_HEADER_INDEX)!=FALSE);
    return std::wstring(out.data());
}
}

std::wstring Wide(std::string_view s){
    if(s.empty())return {};
    if(s.size()>static_cast<std::size_t>(std::numeric_limits<int>::max()))throw std::length_error("UTF-8 text too long");
    int size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(!size)throw std::runtime_error("Invalid UTF-8");std::wstring out(static_cast<std::size_t>(size),L'\0');
    if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),out.data(),size)!=size)throw std::runtime_error("UTF-8 conversion failed");return out;
}
std::string Utf8(std::wstring_view s){
    if(s.empty())return {};
    if(s.size()>static_cast<std::size_t>(std::numeric_limits<int>::max()))throw std::length_error("Wide text too long");
    int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0,nullptr,nullptr);
    if(!size)throw std::runtime_error("Invalid Unicode");std::string out(static_cast<std::size_t>(size),'\0');
    if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),out.data(),size,nullptr,nullptr)!=size)throw std::runtime_error("Unicode conversion failed");return out;
}
std::wstring WindowsError(DWORD e){
    wchar_t* raw{};FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_ALLOCATE_BUFFER|FORMAT_MESSAGE_IGNORE_INSERTS,nullptr,e,0,reinterpret_cast<wchar_t*>(&raw),0,nullptr);
    std::wstring out=raw?raw:L"Windows error "+std::to_wstring(e);if(raw)LocalFree(raw);
    while(!out.empty()&&(out.back()==L'\r'||out.back()==L'\n'||out.back()==L' '))out.pop_back();return out;
}
std::wstring ExecutablePath(){
    std::vector<wchar_t> path(32768);DWORD n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!n||n>=path.size())throw std::runtime_error("Cannot determine the executable path");return {path.data(),n};
}
std::wstring UserSid(){
    HANDLE raw{};if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw))throw std::runtime_error("Cannot read the current-user identity");Handle token(raw);
    DWORD n{};GetTokenInformation(token.value,TokenUser,nullptr,0,&n);if(!n||n>65536)throw std::runtime_error("Invalid current-user identity size");
    std::vector<BYTE> data(n);if(!GetTokenInformation(token.value,TokenUser,data.data(),n,&n))throw std::runtime_error("Cannot read current-user identity");
    LPWSTR text{};if(!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(data.data())->User.Sid,&text))throw std::runtime_error("Cannot encode current-user identity");
    std::wstring result;try{result=text;}catch(...){LocalFree(text);throw;}LocalFree(text);return result;
}
bool SystemDark() noexcept {
    DWORD light=1,size=sizeof(light);return RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size)==ERROR_SUCCESS&&!light;
}
Inventory DiscoverDevices(){
    Inventory result;HDEVINFO set=SetupDiGetClassDevsW(&kMeapiInterface,nullptr,nullptr,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    if(set==INVALID_HANDLE_VALUE){result.error=WindowsError(GetLastError());return result;}
    struct Cleanup{HDEVINFO value;~Cleanup(){SetupDiDestroyDeviceInfoList(value);}} cleanup{set};
    for(DWORD index=0;index<128;++index){
        SP_DEVICE_INTERFACE_DATA entry{};entry.cbSize=sizeof(entry);
        if(!SetupDiEnumDeviceInterfaces(set,nullptr,&kMeapiInterface,index,&entry)){
            if(GetLastError()!=ERROR_NO_MORE_ITEMS)result.error=WindowsError(GetLastError());return result;
        }
        DWORD size{};SetupDiGetDeviceInterfaceDetailW(set,&entry,nullptr,0,&size,nullptr);
        if(GetLastError()!=ERROR_INSUFFICIENT_BUFFER||size<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)||size>65536){result.error=L"Invalid device metadata size";return result;}
        std::vector<BYTE> data(size,0);auto* detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(data.data());detail->cbSize=sizeof(*detail);
        SP_DEVINFO_DATA dev{};dev.cbSize=sizeof(dev);
        if(!SetupDiGetDeviceInterfaceDetailW(set,&entry,detail,size,nullptr,&dev)){result.error=WindowsError(GetLastError());return result;}
        const auto max=(size-FIELD_OFFSET(SP_DEVICE_INTERFACE_DETAIL_DATA_W,DevicePath))/sizeof(wchar_t);
        const auto end=std::find(detail->DevicePath,detail->DevicePath+max,L'\0');
        if(end==detail->DevicePath+max||end==detail->DevicePath){result.error=L"Invalid device metadata path";return result;}
        auto name=Property(set,dev,SPDRP_FRIENDLYNAME);if(name.empty())name=Property(set,dev,SPDRP_DEVICEDESC);if(name.empty())name=L"Exoboot Remote";
        result.devices.push_back({std::wstring(detail->DevicePath,end),std::move(name)});
    }
    result.error=L"Exoboot interface inventory exceeds its bound";return result;
}

Observation PollStatus(Endpoint endpoint,std::uint64_t configuration){
    Observation out;out.endpoint=endpoint;out.configuration=configuration;
    const auto started=GetTickCount64();
    auto deadline=[&]{if(GetTickCount64()-started>3000)throw static_cast<DWORD>(ERROR_WINHTTP_TIMEOUT);};
    try{
        Http session(WinHttpOpen(L"ExobootConnect/0.1",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
        Check(WinHttpSetTimeouts(session.value,500,1000,1000,1000)!=FALSE);
        Http connection(WinHttpConnect(session.value,L"127.0.0.1",endpoint.port,0));
        const wchar_t* accept[]={L"application/json",nullptr};
        Http request(WinHttpOpenRequest(connection.value,L"GET",L"/api/v1/status",L"HTTP/1.1",WINHTTP_NO_REFERER,accept,0));
        DWORD disabled=WINHTTP_DISABLE_AUTHENTICATION|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_KEEP_ALIVE;
        Check(WinHttpSetOption(request.value,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled))!=FALSE);
        DWORD redirect=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        Check(WinHttpSetOption(request.value,WINHTTP_OPTION_REDIRECT_POLICY,&redirect,sizeof(redirect))!=FALSE);
        const auto headers=Wide("Host: "+endpoint.authority()+"\r\nOrigin: http://"+endpoint.authority()+"\r\nCache-Control: no-store\r\n");
        Check(WinHttpAddRequestHeaders(request.value,headers.c_str(),static_cast<DWORD>(headers.size()),WINHTTP_ADDREQ_FLAG_ADD|WINHTTP_ADDREQ_FLAG_REPLACE)!=FALSE);
        deadline();Check(WinHttpSendRequest(request.value,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)!=FALSE);
        deadline();Check(WinHttpReceiveResponse(request.value,nullptr)!=FALSE);deadline();
        DWORD status{},bytes=sizeof(status);Check(WinHttpQueryHeaders(request.value,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&bytes,WINHTTP_NO_HEADER_INDEX)!=FALSE);
        out.http_status=status;
        if(status!=200){out.kind=status==401||status==403?ResultKind::Denied:status==404||status==405||status>=300&&status<400?ResultKind::Unsupported:status==503?ResultKind::Unavailable:ResultKind::Error;out.detail="Local gateway HTTP "+std::to_string(status);}
        else {
            auto type=Header(request.value,WINHTTP_QUERY_CONTENT_TYPE);
            std::transform(type.begin(),type.end(),type.begin(),[](wchar_t c){return c>=L'A'&&c<=L'Z'?static_cast<wchar_t>(c-L'A'+L'a'):c;});
            if(type!=L"application/json"&&type!=L"application/json; charset=utf-8")throw static_cast<DWORD>(ERROR_INVALID_DATA);
            const auto length=Utf8(Header(request.value,WINHTTP_QUERY_CONTENT_LENGTH));
            std::size_t expected{};auto [p,e]=std::from_chars(length.data(),length.data()+length.size(),expected);
            if(e!=std::errc{}||p!=length.data()+length.size()||expected==0||expected>16384)throw static_cast<DWORD>(ERROR_INVALID_DATA);
            std::string body;body.reserve(expected);std::array<char,2048> buffer{};
            while(body.size()<expected){deadline();DWORD received{};Check(WinHttpReadData(request.value,buffer.data(),static_cast<DWORD>(std::min(buffer.size(),expected-body.size())),&received)!=FALSE);if(!received)throw static_cast<DWORD>(ERROR_INVALID_DATA);body.append(buffer.data(),received);}
            deadline();DWORD extra{};Check(WinHttpReadData(request.value,buffer.data(),1,&extra)!=FALSE);if(extra)throw static_cast<DWORD>(ERROR_INVALID_DATA);
            out.gateway=ParseStatus(body,out.detail);out.kind=out.gateway?ResultKind::Success:ResultKind::Unsupported;
        }
    }catch(DWORD error){out.native_error=error;out.kind=error==ERROR_INVALID_DATA||error==ERROR_WINHTTP_HEADER_NOT_FOUND?ResultKind::Unsupported:ResultKind::Unavailable;out.detail="Local status request failed (Windows "+std::to_string(error)+")";}
    catch(const std::exception& e){out.kind=ResultKind::Error;out.detail=e.what();}
    out.received_ms=GetTickCount64();return out;
}

Preferences LoadPreferences(bool offline,std::wstring& warning){
    warning.clear();Preferences p;if(offline)return p;
    try{
        auto path=PreferencesPath();if(!OrdinaryFile(path))throw std::runtime_error("Settings path is not an ordinary file");
        Handle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(file.value==INVALID_HANDLE_VALUE){if(GetLastError()==ERROR_FILE_NOT_FOUND)return p;throw std::runtime_error("Cannot read Connect settings");}
        BY_HANDLE_FILE_INFORMATION info{};if(!GetFileInformationByHandle(file.value,&info)||(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))throw std::runtime_error("Settings file is not ordinary");
        LARGE_INTEGER size{};if(!GetFileSizeEx(file.value,&size)||size.QuadPart<0||size.QuadPart>static_cast<LONGLONG>(kSettingsLimit))throw std::runtime_error("Invalid settings size");
        std::string data(static_cast<std::size_t>(size.QuadPart),'\0');DWORD got{};
        if(!ReadFile(file.value,data.data(),static_cast<DWORD>(data.size()),&got,nullptr)||got!=data.size())throw std::runtime_error("Incomplete settings read");
        std::vector<std::string> seen;
        for(std::size_t at=0;at<data.size();){auto end=data.find('\n',at);if(end==std::string::npos)end=data.size();auto line=data.substr(at,end-at);at=end+1;if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty())continue;
            auto equals=line.find('=');if(equals==std::string::npos)throw std::runtime_error("Malformed settings line");auto key=line.substr(0,equals),value=line.substr(equals+1);
            if(std::find(seen.begin(),seen.end(),key)!=seen.end())throw std::runtime_error("Duplicate settings key");seen.push_back(key);
            auto boolean=[&]{if(value!="0"&&value!="1")throw std::runtime_error("Invalid settings boolean");return value=="1";};
            if(key=="version"){if(value!="1")throw std::runtime_error("Unsupported settings version");}
            else if(key=="url"){std::string error;auto url=ParseEndpoint(value,error);if(!url)throw std::runtime_error(error);p.endpoint=*url;}
            else if(key=="guest")p.guest=boolean();else if(key=="notifications")p.notifications=boolean();
            else if(key=="theme"){if(value=="dark")p.theme=Theme::Dark;else if(value=="light")p.theme=Theme::Light;else if(value=="system")p.theme=Theme::System;else throw std::runtime_error("Invalid theme preference");}
            else if(key=="language"){if(value=="ru")p.language=Language::Russian;else if(value=="en")p.language=Language::English;else throw std::runtime_error("Invalid language preference");}
            else throw std::runtime_error("Unknown settings key");
        }
        if(std::find(seen.begin(),seen.end(),"version")==seen.end())throw std::runtime_error("Missing settings version");return p;
    }catch(const std::exception& e){warning=Wide(e.what());p={};p.guest=true;return p;}
}
bool SavePreferences(const Preferences& p,bool offline,std::wstring& error){
    error.clear();if(offline)return true;
    std::filesystem::path temporary;bool created=false;
    try{
        const auto path=PreferencesPath();if(!OrdinaryFile(path))throw std::runtime_error("Settings path is not an ordinary file");
        temporary=path;temporary+=L".tmp-"+std::to_wstring(GetCurrentProcessId());
        const std::string data="version=1\nurl="+p.endpoint.url()+"\nguest="+(p.guest?"1":"0")+"\nnotifications="+(p.notifications?"1":"0")+"\ntheme="+(p.theme==Theme::Dark?"dark":p.theme==Theme::Light?"light":"system")+"\nlanguage="+(p.language==Language::Russian?"ru":"en")+"\n";
        {Handle file(CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
            if(file.value==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create temporary settings file");created=true;DWORD n{};
            if(!WriteFile(file.value,data.data(),static_cast<DWORD>(data.size()),&n,nullptr)||n!=data.size()||!FlushFileBuffers(file.value))throw std::runtime_error("Cannot write complete settings");}
        if(!OrdinaryFile(path)||!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot atomically replace settings");return true;
    }catch(const std::exception& e){if(created&&!temporary.empty())DeleteFileW(temporary.c_str());error=Wide(e.what());return false;}
}
bool ReadAutostart() noexcept {
    try{DWORD bytes{};if(RegGetValueW(HKEY_CURRENT_USER,kRun,kRunName,RRF_RT_REG_SZ,nullptr,nullptr,&bytes)!=ERROR_SUCCESS||bytes>65536||bytes<2)return false;
        std::vector<wchar_t> value(bytes/sizeof(wchar_t)+1,0);if(RegGetValueW(HKEY_CURRENT_USER,kRun,kRunName,RRF_RT_REG_SZ,nullptr,value.data(),&bytes)!=ERROR_SUCCESS)return false;
        return CompareStringOrdinal(value.data(),-1,StartupCommand().c_str(),-1,TRUE)==CSTR_EQUAL;}catch(...){return false;}
}
bool WriteAutostart(bool enabled,std::wstring& error){
    error.clear();try{Registry key;LSTATUS status=enabled?RegCreateKeyExW(HKEY_CURRENT_USER,kRun,0,nullptr,0,KEY_SET_VALUE,nullptr,&key.value,nullptr):RegOpenKeyExW(HKEY_CURRENT_USER,kRun,0,KEY_SET_VALUE,&key.value);
        if(!enabled&&status==ERROR_FILE_NOT_FOUND)return true;if(status!=ERROR_SUCCESS){error=WindowsError(static_cast<DWORD>(status));return false;}
        if(enabled){auto command=StartupCommand();status=RegSetValueExW(key.value,kRunName,0,REG_SZ,reinterpret_cast<const BYTE*>(command.c_str()),static_cast<DWORD>((command.size()+1)*sizeof(wchar_t)));}
        else {status=RegDeleteValueW(key.value,kRunName);if(status==ERROR_FILE_NOT_FOUND)status=ERROR_SUCCESS;}
        if(status!=ERROR_SUCCESS){error=WindowsError(static_cast<DWORD>(status));return false;}return true;
    }catch(const std::exception& e){error=Wide(e.what());return false;}
}
bool OpenBrowser(const Endpoint& endpoint,std::wstring& error){
    // Endpoint has no user-supplied path or scheme; caller just revalidated its epoch.
    error.clear();const auto url=Wide(endpoint.url());
    const auto result=reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL));
    if(result<=32){error=L"Cannot open the verified local console (Shell "+std::to_wstring(result)+L")";return false;}return true;
}
} // namespace exoboot::connect
