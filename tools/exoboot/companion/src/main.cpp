#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include "companion/services.hpp"
#include <exception>
#include <cwchar>
#include <stdexcept>

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(com)) {MessageBoxW(nullptr,L"Cannot initialize Windows COM.",L"Exoboot Companion",MB_ICONERROR);return 1;}
    int result=1;
    try {
        struct Arguments {
            LPWSTR* value{};
            ~Arguments(){if(value)LocalFree(value);}
        } arguments;
        int argument_count{};
        arguments.value=CommandLineToArgvW(GetCommandLineW(),&argument_count);
        if(!arguments.value)throw std::runtime_error("Cannot parse process arguments");
        bool offline=false;
        std::wstring offline_profile;
        for(int i=1;i<argument_count;++i) {
            if(std::wcscmp(arguments.value[i],L"--offline")==0)offline=true;
            else if(std::wcscmp(arguments.value[i],L"--offline-profile")==0) {
                if(!offline_profile.empty()||i+1>=argument_count)
                    throw std::runtime_error("Specify one name after --offline-profile");
                offline_profile=arguments.value[++i];
                if(offline_profile.empty())throw std::runtime_error("Offline profile name is empty");
            }
        }
        if(!offline_profile.empty()) {
            if(!offline)throw std::runtime_error("--offline-profile requires --offline");
            companion::platform::ConfigureOfflineProfile(offline_profile);
        }
        companion::AppServices services(offline);
        companion::UiCallbacks callbacks;
        callbacks.snapshot=[&]{return services.snapshot();};
        callbacks.dispatch=[&](auto action,const auto& value){services.dispatch(action,value);};
        callbacks.layout_webview=[&](HWND parent,const RECT& rect,bool visible){services.layout_webview(parent,rect,visible);};
        result=companion::RunUi(instance,show,std::move(callbacks));
    }catch(const std::exception& e){
        const auto detail=companion::platform::Utf8ToWide(e.what());
        MessageBoxW(nullptr,detail.c_str(),L"Exoboot Companion",MB_ICONERROR);
    }catch(...){MessageBoxW(nullptr,L"Unexpected startup failure.",L"Exoboot Companion",MB_ICONERROR);}
    CoUninitialize();return result;
}
