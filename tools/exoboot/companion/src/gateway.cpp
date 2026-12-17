// SPDX-License-Identifier: GPL-2.0-only
#include "companion/gateway.hpp"
#include "companion/platform.hpp"
#include <windows.h>
#include <winhttp.h>
#include <array>
#include <chrono>
#include <algorithm>

namespace companion {
namespace {
struct Internet {
    HINTERNET handle{};
    explicit Internet(HINTERNET value):handle(value){}
    ~Internet(){if(handle)WinHttpCloseHandle(handle);}
    Internet(const Internet&)=delete;Internet& operator=(const Internet&)=delete;
};
[[noreturn]] void failed(const char* message) {
    throw DeviceError(DeviceErrorCode::transport,std::string(message)+" (Windows error "+std::to_string(GetLastError())+")");
}
}
void GatewayClient::connect(const std::wstring& url) {
    disconnect();std::wstring error;
    auto parsed=platform::ParseLoopbackUrl(url,error);
    if(!parsed)throw DeviceError(DeviceErrorCode::invalid_argument,"IPMI address must be a loopback URL");
    // The upstream gateway binds exactly 127.0.0.1 and checks this Host. Never
    // relax origin/certificate policy or redirect requests to another service.
    URL_COMPONENTS parts{};parts.dwStructSize=sizeof(parts);parts.dwHostNameLength=static_cast<DWORD>(-1);
    if(!WinHttpCrackUrl(parsed->origin.c_str(),0,0,&parts))failed("Parse IPMI address");
    host_.assign(parts.lpszHostName,parts.dwHostNameLength);
    if(parts.nScheme!=INTERNET_SCHEME_HTTP||host_!=L"127.0.0.1"||!parts.nPort)
        throw DeviceError(DeviceErrorCode::invalid_argument,"The existing IPMI broker requires http://127.0.0.1:<port>");
    port_=parts.nPort;origin_=parsed->origin;connected_=true;
    try{interface_capabilities();}catch(...){disconnect();throw;}
}
void GatewayClient::disconnect() noexcept {connected_=negotiated_=false;gateway_epoch_.reset();origin_.clear();host_.clear();port_=0;}
exui_wire_reply GatewayClient::request(std::uint32_t command,exui_version after,const exui_theme_request* change) {
    if(!connected_||(command!=EXUI_WIRE_PROBE&&!negotiated_))
        throw DeviceError(DeviceErrorCode::unsupported,"IPMI shared-interface session is not negotiated");
    std::array<std::uint8_t,EXUI_WIRE_LIMIT> body{};std::size_t body_size=0;
    if(exui_wire_request(command,after,change,body.data(),body.size(),&body_size)!=EXUI_OK)
        throw DeviceError(DeviceErrorCode::invalid_argument,"Invalid IPMI interface request");
    return exchange(command,std::span<const std::uint8_t>(body.data(),body_size));
}
exui_wire_reply GatewayClient::exchange(std::uint32_t command,std::span<const std::uint8_t> body) {
    if(!connected_||(command!=EXUI_WIRE_PROBE&&!negotiated_))
        throw DeviceError(DeviceErrorCode::unsupported,"IPMI shared interface negotiation is required");
    const bool mutation=command==EXUI_WIRE_MUTATE||command==EXUI_WIRE_FEATURE_CHANGE;
    bool submitted=false,classified=false;
    try {
        std::array<std::uint8_t,EXUI_WIRE_LIMIT> data{};
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        Internet session(WinHttpOpen(L"ExobootCompanion/0.2",WINHTTP_ACCESS_TYPE_NO_PROXY,
            WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
        if(!session.handle)failed("Open IPMI transport");
        if(!WinHttpSetTimeouts(session.handle,1000,1000,1000,2500))failed("Set IPMI deadlines");
        Internet connection(WinHttpConnect(session.handle,host_.c_str(),port_,0));
        if(!connection.handle)failed("Connect to IPMI gateway");
        Internet message(WinHttpOpenRequest(connection.handle,L"POST",L"/api/interface",nullptr,
            WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0));
        if(!message.handle)failed("Prepare IPMI request");
        DWORD disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION|WINHTTP_DISABLE_COOKIES;
        if(!WinHttpSetOption(message.handle,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable)))failed("Limit IPMI request policy");
        std::wstring headers=L"Content-Type: application/octet-stream\r\nOrigin: "+origin_+L"\r\nX-Exoboot-Interface: 1\r\n";
        if(gateway_epoch_)headers+=L"X-Exoboot-Gateway-Epoch: "+std::to_wstring(*gateway_epoch_)+L"\r\n";
        // Even a failed SendRequest may have delivered a mutation. Never infer
        // that a missing response proves rejection, and never replay it.
        submitted=true;
        if(!WinHttpSendRequest(message.handle,headers.c_str(),static_cast<DWORD>(headers.size()),const_cast<std::uint8_t*>(body.data()),
            static_cast<DWORD>(body.size()),static_cast<DWORD>(body.size()),0)||!WinHttpReceiveResponse(message.handle,nullptr))failed("IPMI exchange");
        DWORD status=0,status_size=sizeof(status);
        if(!WinHttpQueryHeaders(message.handle,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,&status,&status_size,WINHTTP_NO_HEADER_INDEX))failed("Read IPMI status");
        if(status!=200) {
            wchar_t outcome[32]{};DWORD outcome_size=sizeof(outcome);
            const bool has_outcome=WinHttpQueryHeaders(message.handle,WINHTTP_QUERY_CUSTOM,L"X-Exoboot-Outcome",
                outcome,&outcome_size,WINHTTP_NO_HEADER_INDEX)!=FALSE;
            const bool unknown=has_outcome&&std::wstring(outcome)==L"unknown";
            const bool not_sent=has_outcome&&std::wstring(outcome)==L"not-sent";
            // The current broker explicitly marks submitted mutations unknown.
            // Unexpected server errors have no reliable rejection receipt either.
            if(mutation&&(unknown||(status>=500&&!not_sent)))
                throw DeviceError(DeviceErrorCode::indeterminate,"The gateway could not prove the write outcome. Reconnect and read the owner state; no request was retried");
            classified=true;
            disconnect();
            throw DeviceError(status==403?DeviceErrorCode::denied:DeviceErrorCode::unavailable,
                "The gateway rejected this request before execution (HTTP "+std::to_string(status)+")");
        }
        wchar_t content_type[96]{};DWORD type_size=sizeof(content_type);
        if(!WinHttpQueryHeaders(message.handle,WINHTTP_QUERY_CONTENT_TYPE,WINHTTP_HEADER_NAME_BY_INDEX,
            content_type,&type_size,WINHTTP_NO_HEADER_INDEX)||std::wstring(content_type)!=L"application/octet-stream")
            throw DeviceError(DeviceErrorCode::protocol,"Unexpected IPMI interface content type");
        wchar_t epoch_text[32]{};DWORD epoch_size=sizeof(epoch_text);
        if(!WinHttpQueryHeaders(message.handle,WINHTTP_QUERY_CUSTOM,L"X-Exoboot-Gateway-Epoch",
            epoch_text,&epoch_size,WINHTTP_NO_HEADER_INDEX))
            throw DeviceError(DeviceErrorCode::protocol,"IPMI reply omitted its USB owner epoch");
        const std::wstring epoch_value(epoch_text);
        std::uint64_t observed_epoch=0;
        if(epoch_value.empty()||epoch_value.size()>20||(epoch_value.size()>1&&epoch_value.front()==L'0'))
            throw DeviceError(DeviceErrorCode::protocol,"Invalid IPMI owner epoch");
        for(const auto digit:epoch_value) {
            if(digit<L'0'||digit>L'9'||observed_epoch>(UINT64_MAX-static_cast<unsigned>(digit-L'0'))/10u)
                throw DeviceError(DeviceErrorCode::protocol,"Invalid IPMI owner epoch");
            observed_epoch=observed_epoch*10u+static_cast<unsigned>(digit-L'0');
        }
        if(gateway_epoch_&&observed_epoch!=*gateway_epoch_)
            throw DeviceError(DeviceErrorCode::session_lost,"IPMI USB owner session changed; connect explicitly before continuing");
        if(!gateway_epoch_&&command!=EXUI_WIRE_PROBE)
            throw DeviceError(DeviceErrorCode::protocol,"IPMI USB owner epoch was not negotiated");
        std::size_t used=0;
        for(;;) {
            const auto remaining=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();
            if(remaining<=0)throw DeviceError(DeviceErrorCode::timeout,"IPMI reply exceeded its overall deadline");
            if(!WinHttpSetTimeouts(message.handle,1000,1000,1000,static_cast<int>(std::min<std::int64_t>(remaining,2500))))failed("Set bounded IPMI read");
            DWORD available=0;if(!WinHttpQueryDataAvailable(message.handle,&available))failed("Read IPMI reply size");
            if(!available)break;
            if(available>data.size()-used)throw DeviceError(DeviceErrorCode::protocol,"Oversized IPMI interface reply");
            DWORD received=0;if(!WinHttpReadData(message.handle,data.data()+used,available,&received)||received==0)failed("Read IPMI reply");
            used+=received;
        }
        exui_wire_reply reply{};
        if(exui_wire_decode(command,data.data(),used,&reply)!=EXUI_OK)
            throw DeviceError(DeviceErrorCode::protocol,"Malformed IPMI shared-interface reply");
        classified=true;
        if(reply.result!=EXUI_OK) {
            auto code=reply.result==EXUI_CONFLICT?DeviceErrorCode::conflict:
                reply.result==EXUI_RESYNC||reply.result==EXUI_STALE_SESSION?DeviceErrorCode::resync:
                reply.result==EXUI_BUSY?DeviceErrorCode::busy:
                reply.result==EXUI_PERMISSION?DeviceErrorCode::denied:
                reply.result==EXUI_INVALID?DeviceErrorCode::invalid_argument:
                reply.result==EXUI_IO?DeviceErrorCode::unavailable:DeviceErrorCode::unsupported;
            if(reply.result==EXUI_STALE_SESSION)negotiated_=false;
            throw DeviceError(code,exui_result_text(reply.result));
        }
        if(command==EXUI_WIRE_PROBE&&!gateway_epoch_)gateway_epoch_=observed_epoch;
        return reply;
    }catch(const DeviceError& error) {
        const bool broken=error.code()==DeviceErrorCode::transport||error.code()==DeviceErrorCode::timeout||
            error.code()==DeviceErrorCode::protocol||error.code()==DeviceErrorCode::indeterminate||error.code()==DeviceErrorCode::session_lost;
        if(broken)disconnect();
        if(mutation&&submitted&&!classified&&broken&&error.code()!=DeviceErrorCode::indeterminate)
            throw DeviceError(DeviceErrorCode::indeterminate,std::string("IPMI write outcome is unknown; reconnect and inspect current owner state, without retry. Cause: ")+error.what());
        throw;
    }catch(...) {
        disconnect();
        if(mutation&&submitted&&!classified)
            throw DeviceError(DeviceErrorCode::indeterminate,"IPMI write interrupted without a verified receipt; reconnect and inspect owner state");
        throw;
    }
}
exui_wire_capabilities GatewayClient::interface_capabilities(){negotiated_=false;auto r=request(EXUI_WIRE_PROBE);negotiated_=true;return r.capabilities;}
exui_theme_snapshot GatewayClient::theme_snapshot(){return request(EXUI_WIRE_SNAPSHOT).snapshot;}
std::vector<exui_theme_event> GatewayClient::theme_events(exui_version after,std::uint64_t origin,std::uint64_t transaction){
    exui_theme_request touch{};touch.origin=origin;touch.transaction=transaction;
    auto r=request(EXUI_WIRE_EVENTS,after,origin?&touch:nullptr);return {r.events,r.events+r.event_count};}
exui_theme_event GatewayClient::theme_apply(const exui_theme_request& change){return request(EXUI_WIRE_MUTATE,{},&change).events[0];}
exui_wire_reply GatewayClient::feature_request(const std::string& id,const exui_change* change) {
    std::array<std::uint8_t,EXUI_WIRE_LIMIT> bytes{};std::size_t used=0;
    if(exui_wire_feature_request(id.c_str(),change,bytes.data(),bytes.size(),&used)!=EXUI_OK)
        throw DeviceError(DeviceErrorCode::invalid_argument,"Invalid parameter request");
    return exchange(change?EXUI_WIRE_FEATURE_CHANGE:EXUI_WIRE_FEATURE_READ,std::span<const std::uint8_t>(bytes.data(),used));
}
FeatureObservation GatewayClient::feature_read(const std::string& id){auto r=feature_request(id,nullptr);return {r.feature_value,r.feature_version};}
exui_version GatewayClient::feature_change(const std::string& id,const exui_change& change){return feature_request(id,&change).feature_version;}
}
