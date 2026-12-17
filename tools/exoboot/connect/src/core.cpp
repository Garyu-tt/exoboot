// SPDX-License-Identifier: GPL-2.0-only
#include "connect/core.hpp"

#include <algorithm>
#include <charconv>
#include <stdexcept>
#include <utility>
#include <vector>

namespace exoboot::connect {
namespace {
constexpr std::uint64_t kJsonSafeInteger=9007199254740991ULL;
struct Invalid : std::runtime_error { using std::runtime_error::runtime_error; };
enum class Kind { Null, Boolean, Number, String, Object, Array };
struct Json {
    Kind kind{Kind::Null};
    bool boolean{};
    std::string text;
    std::vector<std::pair<std::string,Json>> object;
    std::vector<Json> array;
};
void AppendUtf8(std::string& out, std::uint32_t cp) {
    if(cp<0x80)out.push_back(static_cast<char>(cp));
    else if(cp<0x800){out.push_back(static_cast<char>(0xc0|(cp>>6)));out.push_back(static_cast<char>(0x80|(cp&63)));}
    else if(cp<0x10000){out.push_back(static_cast<char>(0xe0|(cp>>12)));out.push_back(static_cast<char>(0x80|((cp>>6)&63)));out.push_back(static_cast<char>(0x80|(cp&63)));}
    else {out.push_back(static_cast<char>(0xf0|(cp>>18)));out.push_back(static_cast<char>(0x80|((cp>>12)&63)));out.push_back(static_cast<char>(0x80|((cp>>6)&63)));out.push_back(static_cast<char>(0x80|(cp&63)));}
}
class Parser {
    std::string_view input_;
    std::size_t at_{},nodes_{};
    char peek() const { return at_<input_.size()?input_[at_]:'\0'; }
    void space(){while(at_<input_.size()&&(peek()==' '||peek()=='\r'||peek()=='\n'||peek()=='\t'))++at_;}
    bool take(char c){if(peek()!=c)return false;++at_;return true;}
    void need(char c){if(!take(c))throw Invalid("Malformed JSON structure");}
    void literal(std::string_view value){if(input_.substr(at_,value.size())!=value)throw Invalid("Malformed JSON literal");at_+=value.size();}
    std::uint32_t hex4(){
        std::uint32_t n{};
        for(unsigned i=0;i<4;++i){if(at_==input_.size())throw Invalid("Truncated Unicode escape");char c=input_[at_++];
            unsigned v=c>='0'&&c<='9'?static_cast<unsigned>(c-'0'):c>='a'&&c<='f'?static_cast<unsigned>(c-'a'+10):c>='A'&&c<='F'?static_cast<unsigned>(c-'A'+10):16;
            if(v==16)throw Invalid("Malformed Unicode escape");n=(n<<4)|v;}
        return n;
    }
    std::string string(){
        need('"');std::string out;
        while(at_<input_.size()){
            const auto c=static_cast<unsigned char>(input_[at_++]);
            if(c=='"')return out;
            if(c<0x20)throw Invalid("Control character in JSON string");
            if(c=='\\'){
                if(at_==input_.size())throw Invalid("Truncated JSON escape");
                switch(input_[at_++]){
                case '"':out+='"';break;case '\\':out+='\\';break;case '/':out+='/';break;
                case 'b':out+='\b';break;case 'f':out+='\f';break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;
                case 'u':{auto cp=hex4();
                    if(cp>=0xd800&&cp<=0xdbff){need('\\');need('u');auto low=hex4();if(low<0xdc00||low>0xdfff)throw Invalid("Unpaired Unicode surrogate");cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00);}
                    else if(cp>=0xdc00&&cp<=0xdfff)throw Invalid("Unpaired Unicode surrogate");
                    if(!cp)throw Invalid("Embedded NUL in JSON string");AppendUtf8(out,cp);break;}
                default:throw Invalid("Unknown JSON escape");}
            }else if(c<0x80)out+=static_cast<char>(c);
            else {
                unsigned count{};std::uint32_t cp{},minimum{};
                if(c>=0xc2&&c<=0xdf){count=1;cp=c&31;minimum=0x80;}
                else if(c>=0xe0&&c<=0xef){count=2;cp=c&15;minimum=0x800;}
                else if(c>=0xf0&&c<=0xf4){count=3;cp=c&7;minimum=0x10000;}
                else throw Invalid("Invalid UTF-8 leading byte");
                for(unsigned i=0;i<count;++i){if(at_==input_.size())throw Invalid("Truncated UTF-8");auto next=static_cast<unsigned char>(input_[at_++]);if((next&0xc0)!=0x80)throw Invalid("Invalid UTF-8 continuation");cp=(cp<<6)|(next&63);}
                if(cp<minimum||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))throw Invalid("Invalid UTF-8 code point");AppendUtf8(out,cp);
            }
            if(out.size()>4096)throw Invalid("JSON string exceeds the bound");
        }
        throw Invalid("Unterminated JSON string");
    }
    Json value(unsigned depth){
        if(depth>8||++nodes_>160)throw Invalid("JSON nesting or item bound exceeded");space();Json v;
        switch(peek()){
        case 'n':literal("null");return v;
        case 't':literal("true");v.kind=Kind::Boolean;v.boolean=true;return v;
        case 'f':literal("false");v.kind=Kind::Boolean;return v;
        case '"':v.kind=Kind::String;v.text=string();return v;
        case '{':{
            ++at_;v.kind=Kind::Object;space();if(take('}'))return v;
            do {space();auto key=string();if(key.size()>96)throw Invalid("JSON member name exceeds the bound");
                if(std::any_of(v.object.begin(),v.object.end(),[&](const auto& x){return x.first==key;}))throw Invalid("Duplicate JSON member");
                space();need(':');v.object.emplace_back(std::move(key),value(depth+1));space();
            }while(take(','));need('}');return v;}
        case '[':{++at_;v.kind=Kind::Array;space();if(take(']'))return v;
            do{v.array.push_back(value(depth+1));space();}while(take(','));need(']');return v;}
        default:{
            const auto start=at_;take('-');
            if(!take('0')){if(peek()<'1'||peek()>'9')throw Invalid("Invalid JSON number");while(peek()>='0'&&peek()<='9')++at_;}
            if(take('.')){if(peek()<'0'||peek()>'9')throw Invalid("Invalid JSON fraction");while(peek()>='0'&&peek()<='9')++at_;}
            if(peek()=='e'||peek()=='E'){++at_;if(peek()=='+'||peek()=='-')++at_;if(peek()<'0'||peek()>'9')throw Invalid("Invalid JSON exponent");while(peek()>='0'&&peek()<='9')++at_;}
            if(at_-start>64)throw Invalid("JSON number exceeds the bound");v.kind=Kind::Number;v.text=input_.substr(start,at_-start);return v;}
        }
    }
public:
    explicit Parser(std::string_view text):input_(text){if(text.empty()||text.size()>16384)throw Invalid("Status body exceeds the bound");}
    Json parse(){auto root=value(0);space();if(at_!=input_.size())throw Invalid("Trailing JSON data");return root;}
};
const Json& Member(const Json& v,std::string_view name){
    if(v.kind!=Kind::Object)throw Invalid("Expected JSON object");
    for(const auto& [key,member]:v.object)if(key==name)return member;
    throw Invalid("Required status member is missing");
}
bool Boolean(const Json& v){if(v.kind!=Kind::Boolean)throw Invalid("Expected boolean status member");return v.boolean;}
std::string Text(const Json& v){if(v.kind!=Kind::String)throw Invalid("Expected string status member");return v.text;}
std::uint64_t Integer(const Json& v){
    if(v.kind!=Kind::Number||v.text.empty()||v.text.front()=='-'||v.text.find_first_not_of("0123456789")!=std::string::npos)throw Invalid("Expected nonnegative integer status member");
    std::uint64_t n{};auto [p,e]=std::from_chars(v.text.data(),v.text.data()+v.text.size(),n);
    if(e!=std::errc{}||p!=v.text.data()+v.text.size()||n>kJsonSafeInteger)throw Invalid("Status integer exceeds browser-safe range");return n;
}
std::optional<std::uint64_t> NullableInteger(const Json& v){if(v.kind==Kind::Null)return std::nullopt;return Integer(v);}
bool Fresh(const Inputs& i,const Observation& o){return o.configuration==i.configuration&&o.received_ms<=i.now_ms&&i.now_ms-o.received_ms<=kObservationLifetimeMs;}
}

std::string Endpoint::authority() const{return "127.0.0.1:"+std::to_string(port);}
std::string Endpoint::url() const{return "http://"+authority()+"/";}
std::optional<Endpoint> ParseEndpoint(std::string_view text,std::string& error){
    error.clear();constexpr std::string_view prefix="http://127.0.0.1:";
    if(!text.starts_with(prefix)){error="Use the existing gateway address: http://127.0.0.1:PORT/";return std::nullopt;}
    auto tail=text.substr(prefix.size());if(tail.ends_with('/'))tail.remove_suffix(1);
    if(tail.empty()||tail.size()>5||tail.front()=='0'||tail.find_first_not_of("0123456789")!=std::string_view::npos){error="The gateway port must be canonical decimal 1 through 65535; no path, query or credentials";return std::nullopt;}
    unsigned port{};auto [end,ec]=std::from_chars(tail.data(),tail.data()+tail.size(),port);
    if(ec!=std::errc{}||end!=tail.data()+tail.size()||port==0||port>65535){error="Gateway port is outside 1 through 65535";return std::nullopt;}
    return Endpoint{static_cast<std::uint16_t>(port)};
}
std::optional<GatewayStatus> ParseStatus(std::string_view json,std::string& error){
    error.clear();
    try{
        const auto root=Parser(json).parse();GatewayStatus s;
        if(Integer(Member(root,"api_version"))!=1||Integer(Member(root,"width"))!=1280||Integer(Member(root,"height"))!=720)throw Invalid("Unsupported gateway status schema or screen geometry");
        const auto source=Text(Member(root,"source"));
        if(source=="desktop-session")s.source=Source::DesktopSession;
        else if(source=="headless-session")s.source=Source::HeadlessSession;
        else if(source=="demo")s.source=Source::Demo;
        else throw Invalid("Unknown gateway source");
        s.connected=Boolean(Member(root,"connected"));s.frame_available=Boolean(Member(root,"frame_available"));
        s.epoch=Integer(Member(root,"epoch"));s.frame_id=Integer(Member(root,"frame_id"));
        s.frame_age_ms=NullableInteger(Member(root,"frame_age_ms"));s.wire_bytes=NullableInteger(Member(root,"wire_bytes"));s.capture_ms=NullableInteger(Member(root,"capture_ms"));
        s.message=Text(Member(root,"message"));s.power_state=Text(Member(root,"power_state"));s.power_message=Text(Member(root,"power_message"));
        const auto& caps=Member(root,"capabilities");
        s.capabilities={Boolean(Member(caps,"status")),Boolean(Member(caps,"snapshot")),Boolean(Member(caps,"input")),Boolean(Member(caps,"power")),Boolean(Member(caps,"update")),Boolean(Member(caps,"websocket"))};
        if(s.connected&&s.source!=Source::Demo&&!s.epoch)throw Invalid("A real online gateway session requires an epoch");
        if(s.frame_available){if(!s.connected||!s.frame_id||!s.frame_age_ms||!s.wire_bytes||!s.capture_ms)throw Invalid("Contradictory current-frame status");}
        else if(s.frame_id||s.frame_age_ms||s.wire_bytes||s.capture_ms)throw Invalid("Frame metadata without a current frame");
        if(!s.connected&&(s.capabilities.input||s.capabilities.power))throw Invalid("Control capability on an offline session");
        if(s.capabilities.power&&s.power_state!="ready")throw Invalid("Power capability contradicts its state");
        if(s.power_state!="offline"&&s.power_state!="ready"&&s.power_state!="blocked"&&s.power_state!="queued"&&s.power_state!="sending"&&s.power_state!="ack"&&s.power_state!="unknown"&&s.power_state!="failed")throw Invalid("Unknown power state");
        return s;
    }catch(const Invalid& e){error=e.what();return std::nullopt;}
}
ViewState Reduce(const Inputs& i,const Observation& o){
    ViewState v;
    if(i.offline){v.phase=Phase::OfflinePreview;return v;}
    if(i.paused){v.phase=Phase::Paused;return v;}
    if(o.kind==ResultKind::None){v.phase=i.checking?Phase::Checking:i.present_devices>1?Phase::MultipleDevices:i.present_devices?Phase::DeviceDetected:Phase::WaitingForDevice;return v;}
    if(o.configuration!=i.configuration){v.phase=i.checking?Phase::Checking:Phase::GatewayUnavailable;return v;}
    v.current_observation=Fresh(i,o);
    if(o.kind==ResultKind::Denied){v.phase=Phase::AccessDenied;return v;}
    if(o.kind==ResultKind::Unsupported){v.phase=Phase::Unsupported;return v;}
    if(o.kind==ResultKind::Error){v.phase=Phase::GatewayError;return v;}
    if(o.kind==ResultKind::Unavailable){v.phase=i.previously_online?Phase::Reconnecting:Phase::GatewayUnavailable;return v;}
    if(!v.current_observation){v.phase=i.checking?Phase::Checking:i.previously_online?Phase::Reconnecting:Phase::GatewayUnavailable;return v;}
    if(!o.gateway){v.phase=Phase::GatewayError;return v;}
    const auto& s=*o.gateway;v.epoch=s.epoch;
    if(s.source==Source::Demo){v.phase=Phase::Demonstration;return v;}
    if(!s.capabilities.status||!s.capabilities.snapshot){v.phase=Phase::Unsupported;return v;}
    if(!s.connected){v.phase=i.previously_online?Phase::Reconnecting:i.present_devices>1?Phase::MultipleDevices:Phase::WaitingForSession;return v;}
    if(!s.epoch){v.phase=Phase::Unsupported;return v;}
    if(i.guest){v.phase=Phase::GuestObservation;return v;}
    v.phase=Phase::Ready;v.may_open=true;v.show_frame_wait=!s.frame_available;return v;
}
bool CanCompleteOpen(const OpenIntent& intent,const Inputs& inputs,const Observation& observation,std::uint64_t completed_request_ticket){
    const auto v=Reduce(inputs,observation);
    return intent.request_ticket&&completed_request_ticket>=intent.request_ticket&&v.may_open&&intent.epoch==v.epoch&&intent.configuration==inputs.configuration&&intent.endpoint==observation.endpoint;
}
TransitionKey NotificationKey(const Inputs& i,const ViewState& s){return {s.phase,i.configuration,s.epoch};}
bool ShouldNotify(const TransitionKey* previous,const TransitionKey& current,bool enabled,bool guest,bool offline){
    if(!enabled||guest||offline||(previous&&*previous==current))return false;
    return current.phase==Phase::Ready||current.phase==Phase::AccessDenied||current.phase==Phase::Unsupported||current.phase==Phase::Reconnecting;
}
} // namespace exoboot::connect
