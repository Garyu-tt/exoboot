// SPDX-License-Identifier: GPL-2.0-only
#include "connect/core.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace exoboot::connect;
namespace {
unsigned checks{},failures{};
void check(bool value,const char* name){++checks;if(!value){++failures;std::cerr<<"FAIL: "<<name<<'\n';}}
std::string status=R"({"api_version":1,"source":"headless-session","message":"MEAPI R48; snapshots","connected":true,"epoch":7,"frame_id":0,"frame_available":false,"width":1280,"height":720,"frame_age_ms":null,"wire_bytes":null,"capture_ms":null,"power_state":"ready","power_message":"Power controls available","capabilities":{"status":true,"snapshot":true,"input":true,"power":true,"update":false,"websocket":true}})";
std::string replaced(std::string input,std::string_view from,std::string_view to){const auto at=input.find(from);if(at==std::string::npos){std::cerr<<"Bad fixture replacement\n";std::exit(2);}input.replace(at,from.size(),to);return input;}
bool parses(std::string_view value){std::string error;return ParseStatus(value,error).has_value();}
Observation ready(){std::string error;Observation o;o.kind=ResultKind::Success;o.gateway=ParseStatus(status,error);o.configuration=9;o.received_ms=1000;return o;}
Inputs current(){Inputs i;i.configuration=9;i.now_ms=1000;return i;}
}
int main(){
    std::string error;
    for(const auto& s:std::vector<std::string>{"http://127.0.0.1:8765/","http://127.0.0.1:8765","http://127.0.0.1:1/","http://127.0.0.1:65535/","http://127.0.0.1:80/"})check(ParseEndpoint(s,error).has_value(),"actual numeric loopback authority");
    for(const auto& s:std::vector<std::string>{"","https://127.0.0.1:8765/","http://localhost:8765/","http://127.1:8765/","http://[::1]:8765/","http://2130706433:8765/","http://127.0.0.1.evil:8765/","http://127.0.0.1:0/","http://127.0.0.1:65536/","http://127.0.0.1:08765/","http://127.0.0.1:+8765/","http://127.0.0.1:8765/path","http://127.0.0.1:8765/?token=x","http://127.0.0.1:8765/#x","http://127.0.0.1:8765/@host","http://127.0.0.1:8765@evil/","http://user@127.0.0.1:8765/","http://127.0.0.1:8765//","http://127.0.0.1:8765\\x","http://127.0.0.1:8765/\r\nHost: evil"," http://127.0.0.1:8765/","http://127.0.0.1:8765/ "})check(!ParseEndpoint(s,error),"URL authority escape rejected");
    auto with_nul=std::string("http://127.0.0.1:8765/");with_nul.push_back('\0');check(!ParseEndpoint(with_nul,error),"embedded NUL URL rejected");
    auto endpoint=ParseEndpoint("http://127.0.0.1:80",error);check(endpoint&&endpoint->authority()=="127.0.0.1:80"&&endpoint->url()=="http://127.0.0.1:80/","exact Host includes port 80");

    check(parses(status),"real upstream status before first frame");
    auto frame=replaced(status,"\"frame_id\":0","\"frame_id\":1");frame=replaced(frame,"\"frame_available\":false","\"frame_available\":true");frame=replaced(frame,"\"frame_age_ms\":null","\"frame_age_ms\":0");frame=replaced(frame,"\"wire_bytes\":null","\"wire_bytes\":1024");frame=replaced(frame,"\"capture_ms\":null","\"capture_ms\":0");
    check(parses(frame),"zero age and capture time are valid measured integers");
    check(parses(replaced(status,"\"headless-session\"","\"desktop-session\"")),"existing desktop source");
    check(parses(replaced(replaced(status,"\"headless-session\"","\"demo\""),"\"epoch\":7","\"epoch\":0")),"demo is parsed but not promoted");
    check(parses(replaced(status,"MEAPI R48; snapshots","USB \\ud83d\\udd0c")),"valid surrogate pair");
    check(parses(replaced(status,"MEAPI R48; snapshots","Сессия USB")),"valid UTF-8 gateway text");
    check(parses(replaced(status,"\"api_version\":1","\"future_metadata\":{\"values\":[null,1.25,true]},\"api_version\":1")),"bounded unknown extension fields ignored");
    const std::vector<std::pair<std::string,std::string>> invalid={
        {"\"api_version\":1","\"api_version\":2"},{"\"width\":1280","\"width\":1920"},{"\"height\":720","\"height\":1080"},
        {"\"headless-session\"","\"authenticated\""},{"\"connected\":true","\"connected\":\"true\""},{"\"epoch\":7","\"epoch\":0"},
        {"\"epoch\":7","\"epoch\":-1"},{"\"epoch\":7","\"epoch\":7.0"},{"\"epoch\":7","\"epoch\":7e0"},{"\"epoch\":7","\"epoch\":07"},
        {"\"epoch\":7","\"epoch\":9007199254740992"},{"\"epoch\":7","\"epoch\":18446744073709551616"},
        {"\"epoch\":7","\"epoch\":7,\"epoch\":8"},{"\"epoch\":7","\"epoch\":7,\"\\u0065poch\":8"},
        {"\"status\":true","\"status\":1"},{"\"status\":true,",""},{"\"power_state\":\"ready\"","\"power_state\":\"blocked\""},
        {"\"power_state\":\"ready\"","\"power_state\":\"invented\""},{"\"frame_id\":0","\"frame_id\":1"},
        {"\"frame_available\":false","\"frame_available\":true"},{"\"frame_age_ms\":null","\"frame_age_ms\":0"},
        {"MEAPI R48; snapshots","bad \\ud800"},{"MEAPI R48; snapshots","bad \\udc00"},{"MEAPI R48; snapshots","bad \\u0000"},{"MEAPI R48; snapshots","bad \\x20"}
    };
    for(const auto& [from,to]:invalid)check(!parses(replaced(status,from,to)),"invalid status contract rejected");
    check(!parses(replaced(frame,"\"connected\":true","\"connected\":false")),"offline cannot retain a current frame");
    check(!parses(replaced(frame,"\"frame_id\":1","\"frame_id\":0")),"current frame requires identity");
    check(!parses(replaced(frame,"\"capture_ms\":0","\"capture_ms\":null")),"current frame requires actual metrics");
    check(!parses(replaced(status,"MEAPI R48; snapshots",std::string(1,static_cast<char>(0xc0))+std::string(1,static_cast<char>(0x80)))),"overlong UTF-8 rejected");
    check(!parses(status+" false"),"trailing second JSON value rejected");
    check(!parses(std::string(16385,' ')),"body bound enforced");
    auto nesting=replaced(status,"\"api_version\":1","\"future\":[[[[[[[[[0]]]]]]]]],\"api_version\":1");check(!parses(nesting),"untrusted unknown field nesting bounded");
    for(std::size_t n=0;n<status.size();++n)check(!parses(std::string_view(status).substr(0,n)),"truncated body never becomes ready");

    auto o=ready();auto i=current();auto view=Reduce(i,o);check(view.phase==Phase::Ready&&view.may_open&&view.show_frame_wait,"signed-online gateway status enables open while first frame waits");
    i.guest=true;check(Reduce(i,o).phase==Phase::GuestObservation&&!Reduce(i,o).may_open,"guest cannot open existing control surface");
    i=current();i.offline=true;check(Reduce(i,o).phase==Phase::OfflinePreview&&!Reduce(i,o).may_open,"offline dominates cached ready state");
    i=current();i.paused=true;check(Reduce(i,o).phase==Phase::Paused&&!Reduce(i,o).may_open,"paused dominates cached ready state");
    i=current();i.configuration=10;check(!Reduce(i,o).may_open,"changed URL/access configuration retires observation");
    i=current();i.now_ms=1000+kObservationLifetimeMs;check(Reduce(i,o).may_open,"freshness boundary inclusive");
    ++i.now_ms;check(!Reduce(i,o).may_open,"stale readiness cannot open");
    i=current();i.now_ms=999;check(!Reduce(i,o).may_open,"future observation timestamp rejected");
    i=current();o.gateway->source=Source::Demo;check(Reduce(i,o).phase==Phase::Demonstration&&!Reduce(i,o).may_open,"demo never sends console-ready state");
    o=ready();o.gateway->capabilities.status=false;check(Reduce(i,o).phase==Phase::Unsupported,"capabilities gate readiness");
    o=ready();o.gateway->connected=false;o.gateway->capabilities.input=false;o.gateway->capabilities.power=false;
    check(Reduce(i,o).phase==Phase::WaitingForSession,"answering gateway without live session is not ready");
    i.previously_online=true;check(Reduce(i,o).phase==Phase::Reconnecting,"session loss retains distinct transition");
    i=current();i.present_devices=2;check(Reduce(i,o).phase==Phase::MultipleDevices,"ambiguous presence remains a selection dependency");
    o=ready();i=current();o.kind=ResultKind::Denied;check(Reduce(i,o).phase==Phase::AccessDenied&&!Reduce(i,o).may_open,"HTTP access refusal dominates stale success payload");
    i.now_ms=100000;check(Reduce(i,o).phase==Phase::AccessDenied,"terminal refusal remains actionable after polling stops");
    i=current();o.kind=ResultKind::Unsupported;check(Reduce(i,o).phase==Phase::Unsupported,"unsupported endpoint unavailable");
    o.kind=ResultKind::Unavailable;check(Reduce(i,o).phase==Phase::GatewayUnavailable,"missing gateway is an explicit dependency");
    o.kind=ResultKind::None;i.present_devices=1;check(Reduce(i,o).phase==Phase::DeviceDetected&&!Reduce(i,o).may_open,"PnP alone never authorizes Web control");

    o=ready();i=current();OpenIntent intent{o.endpoint,i.configuration,7,4};
    check(CanCompleteOpen(intent,i,o,4),"fresh same-session request completes explicit intent");
    check(!CanCompleteOpen(intent,i,o,3),"pre-click in-flight reply cannot complete open");
    auto unsigned_intent=intent;unsigned_intent.request_ticket=0;check(!CanCompleteOpen(unsigned_intent,i,o,4),"notification alone is not an open authorization");
    ++o.gateway->epoch;check(!CanCompleteOpen(intent,i,o,4),"reconnect between click and response cancels open");
    o=ready();o.endpoint.port=9999;check(!CanCompleteOpen(intent,i,o,4),"authority mismatch cancels open");
    o=ready();i.guest=true;check(!CanCompleteOpen(intent,i,o,4),"guest transition cancels pending open");
    i=current();i.offline=true;check(!CanCompleteOpen(intent,i,o,4),"offline cancels pending open");
    i=current();i.paused=true;check(!CanCompleteOpen(intent,i,o,4),"pause cancels pending open");
    i=current();i.configuration=10;check(!CanCompleteOpen(intent,i,o,4),"configuration transition cancels pending open");
    i=current();i.now_ms+=kObservationLifetimeMs+1;check(!CanCompleteOpen(intent,i,o,4),"expired result cannot launch browser");

    i=current();o=ready();auto key=NotificationKey(i,Reduce(i,o));
    check(ShouldNotify(nullptr,key,true,false,false),"new real Ready transition notifies");
    check(!ShouldNotify(&key,key,true,false,false),"identical poll does not duplicate notification");
    auto later=key;++later.epoch;check(ShouldNotify(&key,later,true,false,false),"new confirmed epoch gets separate notice");
    check(!ShouldNotify(nullptr,key,false,false,false),"notification opt-out honored");
    check(!ShouldNotify(nullptr,key,true,true,false),"guest cannot emit owner-ready notification");
    check(!ShouldNotify(nullptr,key,true,false,true),"offline cannot emit device notification");
    key.phase=Phase::Demonstration;check(!ShouldNotify(nullptr,key,true,false,false),"demo never emits Switch-ready notification");
    key.phase=Phase::DeviceDetected;check(!ShouldNotify(nullptr,key,true,false,false),"mere presence never emits Ready notification");
    std::cout<<"Connect core: "<<checks<<" checks, "<<failures<<" failures\n";return failures?1:0;
}
