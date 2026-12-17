// SPDX-License-Identifier: GPL-2.0-only
#include "connect/windows.hpp"
#include "vector_d2d.hpp"
#include "tokens.h"
#include <windowsx.h>
#include <commctrl.h>
#include <dbt.h>
#include <dwrite.h>
#include <shellapi.h>
#include <oleacc.h>
#include <objbase.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cwchar>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace exoboot::connect {
namespace {
constexpr wchar_t kClassName[]=L"ExobootConnect.R02.Window";
constexpr UINT kResultMessage=WM_APP+61,kTrayMessage=WM_APP+62,kFocusMessage=WM_APP+63,kComboCloseMessage=WM_APP+64;
constexpr UINT_PTR kUiTimer=1;
constexpr float kBodyTop=152.f,kFooterSpace=40.f;
enum : int { kNavHome=100,kNavDevices,kNavHistory,kNavSettings,kOpen=200,kRefresh,kHelp,kUrl,kSaveUrl,kGuest,kNotifications,kAutostart,kTheme,kLanguage,kClear,kMinimize,kMaximize,kClose,kTrayExit=300,kTrayShow,kTrayOpen,kTraySettings,kTrayPause };
template<class T>void Release(T*& value) noexcept {if(value){value->Release();value=nullptr;}}
D2D1_COLOR_F Color(unsigned rgb,float opacity=1.f){return D2D1::ColorF(rgb,opacity);}
COLORREF Gdi(unsigned rgb){return RGB((rgb>>16)&255,(rgb>>8)&255,rgb&255);}
struct ProbeResult {Inventory inventory;Observation observation;std::uint64_t serial{},configuration{},ticket{};};
class Observer final {
    std::mutex mutex_;std::condition_variable wake_;std::thread worker_;
    std::atomic<HWND> window_{};
    bool stop_{},requested_{true},offline_{},paused_{},terminal_{};
    Endpoint endpoint_;std::uint64_t configuration_{1},serial_{},ticket_{1};
    std::optional<ProbeResult> result_;
public:
    Observer()=default;Observer(const Observer&)=delete;Observer& operator=(const Observer&)=delete;
    ~Observer(){stop();}
    void start(HWND window,bool offline,Endpoint endpoint){window_.store(window);offline_=offline;endpoint_=endpoint;worker_=std::thread([this]{run();});}
    void configure(Endpoint endpoint,std::uint64_t configuration,bool paused){
        {std::lock_guard lock(mutex_);endpoint_=endpoint;configuration_=configuration;paused_=paused;requested_=true;terminal_=false;++ticket_;}wake_.notify_one();
    }
    std::uint64_t request(){std::uint64_t ticket;{std::lock_guard lock(mutex_);requested_=true;ticket=++ticket_;}wake_.notify_one();return ticket;}
    std::optional<ProbeResult> take(){std::lock_guard lock(mutex_);auto value=std::move(result_);result_.reset();return value;}
    void stop() noexcept {
        window_.store(nullptr);{std::lock_guard lock(mutex_);stop_=true;}wake_.notify_one();if(worker_.joinable())worker_.join();
    }
private:
    void run() noexcept {
        try {
            while(true){
                Endpoint endpoint;std::uint64_t configuration{},ticket{};bool paused{},offline{};
                {std::unique_lock lock(mutex_);wake_.wait_for(lock,std::chrono::seconds(2),[&]{return stop_||requested_;});
                    if(stop_)return;if(terminal_&&!requested_)continue;requested_=false;endpoint=endpoint_;configuration=configuration_;ticket=ticket_;paused=paused_;offline=offline_;}
                ProbeResult next;next.configuration=configuration;next.ticket=ticket;
                if(!offline&&!paused){next.inventory=DiscoverDevices();next.observation=PollStatus(endpoint,configuration);}
                else {next.observation.configuration=configuration;next.observation.endpoint=endpoint;next.observation.received_ms=GetTickCount64();}
                {std::lock_guard lock(mutex_);if(stop_)return;if(configuration!=configuration_)continue;terminal_=next.observation.kind==ResultKind::Denied||next.observation.kind==ResultKind::Unsupported;next.serial=++serial_;result_=std::move(next);}
                if(auto window=window_.load())PostMessageW(window,kResultMessage,0,0);
            }
        }catch(...){
            {std::lock_guard lock(mutex_);if(stop_)return;ProbeResult next;next.configuration=configuration_;next.ticket=ticket_;next.serial=++serial_;next.observation.configuration=configuration_;next.observation.endpoint=endpoint_;next.observation.received_ms=GetTickCount64();next.observation.kind=ResultKind::Error;next.observation.detail="Connect observation worker stopped";result_=std::move(next);}
            if(auto window=window_.load())PostMessageW(window,kResultMessage,0,0);
        }
    }
};
struct Line {std::wstring text;Phase phase{};};
class App final {
    HINSTANCE instance_;HWND window_{};bool offline_{},background_{},paused_{},quitting_{},tray_{},flyout_{};
    RECT normal_bounds_{};unsigned normal_page_{};
    bool autostart_{},previously_online_{},syncing_{},high_contrast_{};unsigned page_{};UINT dpi_{96},taskbar_created_{},show_message_{};
    struct ComboEdit {bool active{},accepted{};LRESULT value{CB_ERR};};
    ComboEdit combo_edits_[2]{};
    float scale_{1.f},width_{680.f},height_{620.f};
    float scroll_{},scroll_max_{},content_height_{},drag_offset_{};bool dragging_{};
    Preferences prefs_;std::wstring warning_,footer_;
    Observer observer_;Inventory inventory_;Observation observation_;ViewState view_;
    std::uint64_t configuration_{1},serial_{};std::optional<OpenIntent> open_intent_;
    std::optional<TransitionKey> notified_;
    std::deque<Line> history_;
    ID2D1Factory* factory_{};ID2D1HwndRenderTarget* target_{};ID2D1SolidColorBrush* brush_{};
    ID2D1DCRenderTarget* control_target_{};ID2D1SolidColorBrush* control_brush_{};
    IAccPropServices* accessibility_{};
    exv::D2dPainter painter_;exd_palette palette_{exd_obsidian};
    HBRUSH background_brush_{},field_brush_{};HFONT font_{},title_font_{};HICON icon_{},large_icon_{};HDEVNOTIFY devices_notify_{};
    struct Control {int id;HWND hwnd;bool wanted{},enabled{true},content{};float x{},y{},width{},height{};};std::vector<Control> controls_;
    HWND title_{},subtitle_{},status_{},description_{},usb_{},gateway_{},access_{},detail_{},devices_label_{},device_list_{},history_list_{},url_label_{},theme_label_{},language_label_{},settings_note_{},footer_label_{};
    const wchar_t* tr(const wchar_t* ru,const wchar_t* en)const{return prefs_.language==Language::Russian?ru:en;}
    HWND control(int id)const{for(const auto& c:controls_)if(c.id==id)return c.hwnd;return nullptr;}
    Inputs inputs()const{return {offline_,paused_,prefs_.guest,observation_.kind==ResultKind::None,previously_online_,static_cast<unsigned>(inventory_.devices.size()),configuration_,GetTickCount64()};}
    static LRESULT CALLBACK Procedure(HWND window,UINT message,WPARAM w,LPARAM l){
        App* app=reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));
        if(message==WM_NCCREATE){app=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);app->window_=window;SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(app));}
        try {if(app)return app->handle(message,w,l);}catch(const std::exception& e){
            if(app){try{app->footer_=Wide(e.what());if(app->footer_label_)SetWindowTextW(app->footer_label_,app->footer_.c_str());}catch(...){}}
            if(message==WM_CREATE)return -1;if(message==WM_NCCREATE)return FALSE;
        }catch(...){if(message==WM_CREATE)return -1;if(message==WM_NCCREATE)return FALSE;}
        return DefWindowProcW(window,message,w,l);
    }
    static LRESULT CALLBACK ChildProcedure(HWND window,UINT message,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
        auto* app=reinterpret_cast<App*>(data);
        if(message==WM_NCDESTROY)RemoveWindowSubclass(window,ChildProcedure,id);
        if(message==WM_SETFOCUS&&app&&app->window_)PostMessageW(app->window_,kFocusMessage,reinterpret_cast<WPARAM>(window),0);
        const int control_id=GetDlgCtrlID(window);
        if(app&&!app->high_contrast_&&(control_id==kTheme||control_id==kLanguage)&&
           (message==WM_PAINT||message==WM_PRINTCLIENT)){
            const LRESULT native=message==WM_PAINT?DefSubclassProc(window,message,w,l):0;
            HDC dc=message==WM_PAINT?GetDC(window):reinterpret_cast<HDC>(w);
            bool painted=false;
            if(dc){DRAWITEMSTRUCT item{};item.CtlType=ODT_BUTTON;item.CtlID=static_cast<UINT>(control_id);item.hwndItem=window;item.hDC=dc;GetClientRect(window,&item.rcItem);
                if(!IsWindowEnabled(window))item.itemState|=ODS_DISABLED;
                if(GetFocus()==window)item.itemState|=ODS_FOCUS;
                if(SendMessageW(window,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)item.itemState|=ODS_NOFOCUSRECT;
                painted=app->paint_semantic(item);if(message==WM_PAINT)ReleaseDC(window,dc);}
            if(painted||message==WM_PAINT)return native;
        }
        return DefSubclassProc(window,message,w,l);
    }
public:
    App(HINSTANCE instance,bool offline,bool background):instance_(instance),offline_(offline),background_(background){
        prefs_=LoadPreferences(offline_,warning_);autostart_=offline_?false:ReadAutostart();
        const auto hr=D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&factory_);if(FAILED(hr))throw std::runtime_error("Direct2D is unavailable");
        if(FAILED(painter_.Initialize(factory_))){Release(factory_);throw std::runtime_error("Cannot initialize the shared vector painter");}
    }
    ~App(){
        observer_.stop();if(window_&&IsWindow(window_))DestroyWindow(window_);remove_tray();
        if(devices_notify_)UnregisterDeviceNotification(devices_notify_);devices_notify_=nullptr;
        Release(accessibility_);discard_control_target();Release(brush_);Release(target_);painter_.Reset();Release(factory_);
        if(icon_)DestroyIcon(icon_);if(large_icon_)DestroyIcon(large_icon_);if(font_)DeleteObject(font_);if(title_font_)DeleteObject(title_font_);
        if(background_brush_)DeleteObject(background_brush_);if(field_brush_)DeleteObject(field_brush_);
    }
    int run(){
        const auto class_name=offline_?L"ExobootConnect.R02.Offline.Window":kClassName;
        WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=Procedure;wc.hInstance=instance_;wc.lpszClassName=class_name;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.style=CS_HREDRAW|CS_VREDRAW;
        if(!RegisterClassExW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Cannot register Connect window");
        const UINT initial=GetDpiForSystem();const float scale=static_cast<float>(initial)/96.f;
        POINT pointer{};GetCursorPos(&pointer);MONITORINFO monitor{sizeof(monitor)};
        int initial_width=static_cast<int>(680.f*scale),initial_height=static_cast<int>(620.f*scale),x=CW_USEDEFAULT,y=CW_USEDEFAULT;
        if(GetMonitorInfoW(MonitorFromPoint(pointer,MONITOR_DEFAULTTOPRIMARY),&monitor)){
            initial_width=std::min(initial_width,static_cast<int>(monitor.rcWork.right-monitor.rcWork.left));initial_height=std::min(initial_height,static_cast<int>(monitor.rcWork.bottom-monitor.rcWork.top));
            x=monitor.rcWork.left+(monitor.rcWork.right-monitor.rcWork.left-initial_width)/2;y=monitor.rcWork.top+(monitor.rcWork.bottom-monitor.rcWork.top-initial_height)/2;
        }
        if(!CreateWindowExW(0,class_name,L"Exoboot Connect",WS_POPUP|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU|WS_CLIPCHILDREN,
            x,y,initial_width,initial_height,nullptr,nullptr,instance_,this))throw std::runtime_error("Cannot create Connect window");
        if(!background_||!tray_)show();
        MSG message{};BOOL result{};
        while((result=GetMessageW(&message,nullptr,0,0))>0){
            if(message.message==WM_KEYDOWN&&message.wParam==VK_F5){observer_.request();continue;}
            if(message.message==WM_KEYDOWN&&message.wParam==VK_ESCAPE&&IsWindowVisible(window_)){
                const HWND focused=GetFocus();bool dropdown=false;
                for(int id:{kTheme,kLanguage}){const HWND combo=control(id);
                    if(combo&&(focused==combo||IsChild(combo,focused))&&SendMessageW(combo,CB_GETDROPPEDSTATE,0,0)){dropdown=true;break;}}
                // The native dropdown owns Escape until it has cancelled its list.
                if(dropdown){TranslateMessage(&message);DispatchMessageW(&message);continue;}
                SendMessageW(window_,WM_CLOSE,0,0);continue;
            }
            if(message.message==WM_KEYDOWN&&scroll_max_>0){const HWND focus=GetFocus();const bool native=focus==control(kUrl)||focus==control(kTheme)||focus==control(kLanguage)||focus==device_list_||focus==history_list_;
                if(!native){const float step=std::max(44.f,body_height()-44.f);if(message.wParam==VK_PRIOR){set_scroll(scroll_-step);continue;}if(message.wParam==VK_NEXT){set_scroll(scroll_+step);continue;}if(message.wParam==VK_HOME){set_scroll(0);continue;}if(message.wParam==VK_END){set_scroll(scroll_max_);continue;}}}
            if(!IsDialogMessageW(window_,&message)){TranslateMessage(&message);DispatchMessageW(&message);}
        }
        if(result<0){quitting_=true;if(window_)DestroyWindow(window_);return 1;}return static_cast<int>(message.wParam);
    }
private:
    HWND create(int id,const wchar_t* type,DWORD style,const wchar_t* label=L""){
        HWND item=CreateWindowExW(type==std::wstring_view(L"EDIT")?WS_EX_CLIENTEDGE:0,type,label,WS_CHILD|style,0,0,10,10,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),instance_,nullptr);
        if(!item)throw std::runtime_error("Cannot create a native accessible control");controls_.push_back({id,item});return item;
    }
    HWND label(int id){return create(id,L"STATIC",SS_LEFT|SS_NOPREFIX);}
    HWND button(int id,const wchar_t* text=L""){return create(id,L"BUTTON",WS_TABSTOP|BS_PUSHBUTTON,text);}
    void place(HWND item,float x,float y,float w,float h,bool visible=true,bool enabled=true){
        for(auto& c:controls_)if(c.hwnd==item){c.wanted=visible;c.enabled=enabled;c.content=false;c.x=x;c.y=y;c.width=std::max(1.f,w);c.height=std::max(1.f,h);break;}
    }
    void place_body(HWND item,float x,float y,float w,float h,bool enabled=true){
        place(item,x,y,w,h,true,enabled);for(auto& c:controls_)if(c.hwnd==item){c.content=true;break;}
        content_height_=std::max(content_height_,y+((item==control(kTheme)||item==control(kLanguage))?38.f:h));
    }
    float text_height(HWND item,float width,float minimum){
        const int length=std::min(4096,GetWindowTextLengthW(item));std::wstring text(static_cast<std::size_t>(length)+1,L'\0');GetWindowTextW(item,text.data(),length+1);
        HDC dc=GetDC(window_);if(!dc)return minimum;const auto old=SelectObject(dc,font_);RECT area{0,0,static_cast<LONG>(std::max(1.f,width)*scale_),0};
        DrawTextW(dc,text.c_str(),length,&area,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,old);ReleaseDC(window_,dc);return std::max(minimum,static_cast<float>(area.bottom-area.top)/scale_+3.f);
    }
    float body_height()const{return std::max(0.f,height_-kFooterSpace-kBodyTop);}
    D2D1_RECT_F scroll_track()const{return D2D1::RectF(width_-17,kBodyTop+4,width_-7,std::max(kBodyTop+4,height_-kFooterSpace-4));}
    D2D1_RECT_F scroll_thumb()const{
        auto r=scroll_track();const float total=r.bottom-r.top;const float h=std::min(total,std::max(24.f,total*body_height()/std::max(1.f,content_height_)));
        r.top+=scroll_max_>0?(total-h)*scroll_/scroll_max_:0;r.bottom=r.top+h;return r;
    }
    void set_scroll(float value){const float next=std::clamp(value,0.f,scroll_max_);if(next!=scroll_){scroll_=next;layout();}}
    void reveal(HWND item){
        for(const auto& c:controls_)if(c.hwnd==item&&c.wanted&&c.content){const float h=body_height();
            // A combo's creation height includes its popup list, not its closed field.
            const float visible_height=(c.id==kTheme||c.id==kLanguage)?38.f:c.height;
            if(c.y<scroll_)set_scroll(c.y);else if(c.y+visible_height>scroll_+h)set_scroll(c.y+visible_height-h);break;}
    }
    void finish_layout(){
        scroll_max_=std::max(0.f,content_height_+6.f-body_height());scroll_=std::clamp(scroll_,0.f,scroll_max_);
        if(scroll_max_==0&&dragging_){dragging_=false;if(GetCapture()==window_)ReleaseCapture();}
        const int clip_top=static_cast<int>(std::lround(kBodyTop*scale_)),clip_bottom=static_cast<int>(std::lround((height_-kFooterSpace)*scale_));
        for(const auto& c:controls_){
            if(c.wanted){const float y=c.content?kBodyTop+c.y-scroll_:c.y;const int py=static_cast<int>(std::lround(y*scale_)),w=std::max(1,static_cast<int>(std::lround(c.width*scale_))),h=std::max(1,static_cast<int>(std::lround(c.height*scale_)));
                MoveWindow(c.hwnd,static_cast<int>(std::lround(c.x*scale_)),py,w,h,TRUE);
                if(c.content){const int bottom=(c.id==kTheme||c.id==kLanguage)?std::min(h,static_cast<int>(38*scale_)):h;
                    const int top=std::clamp(clip_top-py,0,bottom),end=std::clamp(clip_bottom-py,top,bottom);HRGN region=CreateRectRgn(0,top,w,end);
                    if(region&&!SetWindowRgn(c.hwnd,region,TRUE))DeleteObject(region);
                }else SetWindowRgn(c.hwnd,nullptr,TRUE);
                if((IsWindowEnabled(c.hwnd)!=FALSE)!=c.enabled)EnableWindow(c.hwnd,c.enabled);
            }
            if(((GetWindowLongPtrW(c.hwnd,GWL_STYLE)&WS_VISIBLE)!=0)!=c.wanted)ShowWindow(c.hwnd,c.wanted?SW_SHOW:SW_HIDE);
        }
    }
    void create_controls(){
        title_=label(400);subtitle_=label(401);status_=label(402);description_=label(403);usb_=label(404);gateway_=label(405);access_=label(406);detail_=label(407);
        devices_label_=label(408);device_list_=create(409,L"LISTBOX",WS_TABSTOP|LBS_NOINTEGRALHEIGHT|WS_VSCROLL);
        history_list_=create(410,L"LISTBOX",WS_TABSTOP|LBS_NOINTEGRALHEIGHT|WS_VSCROLL|WS_HSCROLL);
        url_label_=label(411);theme_label_=label(412);language_label_=label(413);settings_note_=label(414);footer_label_=label(415);
        for(int id=kNavHome;id<=kNavSettings;++id)button(id);
        for(int id:{kOpen,kRefresh,kHelp,kSaveUrl,kClear,kMinimize,kMaximize,kClose})button(id);
        create(kUrl,L"EDIT",WS_TABSTOP|ES_AUTOHSCROLL);SendMessageW(control(kUrl),EM_SETLIMITTEXT,96,0);
        for(int id:{kGuest,kNotifications,kAutostart})create(id,L"BUTTON",WS_TABSTOP|BS_AUTOCHECKBOX|BS_MULTILINE);
        create(kTheme,L"COMBOBOX",WS_TABSTOP|CBS_DROPDOWNLIST|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|WS_VSCROLL);
        create(kLanguage,L"COMBOBOX",WS_TABSTOP|CBS_DROPDOWNLIST|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|WS_VSCROLL);
        SendMessageW(control(kTheme),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Obsidian"));
        SendMessageW(control(kTheme),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Daylight"));
        SendMessageW(control(kTheme),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Windows"));
        SendMessageW(control(kLanguage),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Русский"));
        SendMessageW(control(kLanguage),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"English"));
        SetWindowTextW(control(kUrl),Wide(prefs_.endpoint.url()).c_str());
        for(const auto& c:controls_)if(GetWindowLongPtrW(c.hwnd,GWL_STYLE)&WS_TABSTOP)
            if(!SetWindowSubclass(c.hwnd,ChildProcedure,1,reinterpret_cast<DWORD_PTR>(this)))throw std::runtime_error("Cannot preserve keyboard focus in the content viewport");
    }
    void theme(){
        const bool dark=prefs_.theme==Theme::Dark||(prefs_.theme==Theme::System&&SystemDark());palette_=dark?exd_obsidian:exd_daylight;
        HIGHCONTRASTW contrast{};contrast.cbSize=sizeof(contrast);
        high_contrast_=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(contrast),&contrast,0)&&(contrast.dwFlags&HCF_HIGHCONTRASTON);
        if(high_contrast_){
            const auto rgb=[](int role){const COLORREF c=GetSysColor(role);return (static_cast<unsigned>(GetRValue(c))<<16)|(static_cast<unsigned>(GetGValue(c))<<8)|GetBValue(c);};
            palette_.base=palette_.chrome=palette_.surface=rgb(COLOR_WINDOW);palette_.border=palette_.text=rgb(COLOR_WINDOWTEXT);
            palette_.active=palette_.accent=palette_.mint=rgb(COLOR_HIGHLIGHT);palette_.muted=rgb(COLOR_GRAYTEXT);
        }
        discard_control_target();
        if(background_brush_)DeleteObject(background_brush_);background_brush_=CreateSolidBrush(Gdi(palette_.base));
        if(field_brush_)DeleteObject(field_brush_);field_brush_=CreateSolidBrush(Gdi(palette_.surface));
        if(font_)DeleteObject(font_);if(title_font_)DeleteObject(title_font_);
        font_=CreateFontW(-MulDiv(15,static_cast<int>(dpi_),96),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        title_font_=CreateFontW(-MulDiv(26,static_cast<int>(dpi_),96),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        for(const auto& c:controls_)SendMessageW(c.hwnd,WM_SETFONT,reinterpret_cast<WPARAM>(c.hwnd==title_?title_font_:font_),TRUE);
        for(int id:{kTheme,kLanguage}){
            SendMessageW(control(id),CB_SETITEMHEIGHT,static_cast<WPARAM>(-1),static_cast<LPARAM>(28.f*scale_));
            SendMessageW(control(id),CB_SETITEMHEIGHT,0,static_cast<LPARAM>(32.f*scale_));
        }
        if(target_)target_->SetDpi(static_cast<float>(dpi_),static_cast<float>(dpi_));InvalidateRect(window_,nullptr,TRUE);
    }
    std::wstring phase_title()const{
        switch(view_.phase){
        case Phase::OfflinePreview:return tr(L"Автономный просмотр",L"Offline preview");case Phase::Paused:return tr(L"Наблюдение приостановлено",L"Observation paused");
        case Phase::Checking:return tr(L"Проверка подключения",L"Checking connection");case Phase::WaitingForDevice:return tr(L"Ожидание устройства",L"Waiting for a device");
        case Phase::DeviceDetected:return tr(L"Устройство обнаружено",L"Device detected");case Phase::MultipleDevices:return tr(L"Нужен выбор в gateway",L"Select a device in the gateway");
        case Phase::GatewayUnavailable:return tr(L"Локальный gateway недоступен",L"Local gateway unavailable");case Phase::GatewayError:return tr(L"Не удалось прочитать состояние",L"Cannot read gateway status");
        case Phase::AccessDenied:return tr(L"Gateway отклонил доступ",L"Gateway denied access");case Phase::Unsupported:return tr(L"Неподдерживаемый интерфейс",L"Unsupported interface");
        case Phase::Demonstration:return tr(L"Демонстрационная сессия",L"Demonstration session");case Phase::GuestObservation:return tr(L"Гостевой просмотр состояния",L"Guest status observation");
        case Phase::WaitingForSession:return tr(L"Ожидание сессии MEAPI",L"Waiting for a MEAPI session");case Phase::Reconnecting:return tr(L"Соединение потеряно",L"Connection interrupted");
        case Phase::Ready:return tr(L"Веб-интерфейс готов",L"Web console ready");}
        return L"Exoboot Connect";
    }
    std::wstring phase_detail()const{
        switch(view_.phase){
        case Phase::Ready:return view_.show_frame_wait?tr(L"Gateway подтвердил рабочую сессию. Первый кадр ещё ожидается. Открытие заново проверит эту сессию.",L"The gateway reports a live session. The first frame is still pending. Opening rechecks this session."):
            tr(L"Доступная сессия Exoboot уже обслуживается локальным gateway. Откройте её в браузере.",L"The local gateway already owns the available Exoboot session. Open it in your browser.");
        case Phase::GuestObservation:return tr(L"Доступно только состояние. Открытие управляющего Web-интерфейса в гостевом режиме запрещено.",L"Status is available. Guest mode does not open the Web interface that can control the console.");
        case Phase::GatewayUnavailable:return tr(L"Укажите адрес уже работающего gateway. Connect не запускает Python, не создаёт второй USB-сеанс и не меняет ключи.",L"Enter the address of an existing gateway. Connect does not launch Python, create a second USB session or change credentials.");
        case Phase::AccessDenied:return tr(L"Отказ получен от локального HTTP gateway. Это не подтверждение результата сопряжения на консоли.",L"The local HTTP gateway rejected this request. This does not establish a console-pairing outcome.");
        case Phase::WaitingForSession:return tr(L"Локальный сервис отвечает, но рабочая сессия ещё не подтверждена. Причина gateway приведена ниже.",L"The local service responds, but no live session is confirmed. Its exact explanation is shown below.");
        case Phase::Reconnecting:return tr(L"Connect продолжает только читать состояние. Переподключением владеет gateway; предыдущие команды не повторяются.",L"Connect only continues status reads. The gateway owns reconnection; previous commands are not replayed.");
        case Phase::MultipleDevices:return tr(L"Обнаружено несколько интерфейсов. Выбор и авторизация принадлежат существующему gateway, не этому наблюдателю.",L"Several interfaces are present. Selection and authorization belong to the existing gateway, not this observer.");
        case Phase::Unsupported:return tr(L"Ответ не соответствует поддерживаемому API v1. Внешние адреса и перенаправления не открываются.",L"The response does not match supported API v1. External addresses and redirects are never opened.");
        case Phase::Demonstration:return tr(L"Источник помечен как demo. Это не физическая консоль; уведомление о готовой Switch не отправляется.",L"The source is marked demo. It is not a physical console; no Switch-ready notification is sent.");
        case Phase::OfflinePreview:return tr(L"Режим проверки интерфейса: без PnP-поиска, HTTP, браузера, трея, автозапуска и записи настроек.",L"UI validation mode: no PnP discovery, HTTP, browser, tray, startup changes or preference writes.");
        case Phase::Paused:return tr(L"Опрос и PnP-поиск остановлены. Работающий gateway и его USB-сеанс остаются у текущего владельца.",L"Polling and PnP discovery are paused. The existing gateway retains its USB session.");
        case Phase::GatewayError:return tr(L"Проверьте адрес и журнал gateway. Connect не повторяет операции управления.",L"Check the gateway address and log. Connect never retries control operations.");
        default:return tr(L"Обнаружение USB само по себе не означает авторизацию. Connect ожидает проверяемый статус существующего gateway.",L"USB presence does not establish authorization. Connect awaits a valid status from an existing gateway.");
        }
    }
    exv_id phase_icon()const{
        switch(view_.phase){case Phase::Ready:return EXV_CHECK;case Phase::AccessDenied:return EXV_LOCK;case Phase::Unsupported:return EXV_WARNING;case Phase::GatewayError:return EXV_ERROR;case Phase::Reconnecting:return EXV_SYNC;case Phase::GuestObservation:return EXV_SECURITY;default:return EXV_CONNECTIONS;}
    }
    unsigned phase_color()const{return high_contrast_?palette_.text:view_.phase==Phase::Ready?palette_.mint:view_.phase==Phase::AccessDenied||view_.phase==Phase::GatewayError?palette_.danger:view_.phase==Phase::Unsupported||view_.phase==Phase::Reconnecting?palette_.warning:palette_.accent;}
    void update_text(){
        // Receive continues to update the authoritative model and Open admission.
        // Rebinding HWNDs/font/layout while a native list is open cancels that list.
        if(combo_edits_[0].active||combo_edits_[1].active){update_tray();InvalidateRect(window_,nullptr,FALSE);return;}
        syncing_=true;
        SetWindowTextW(title_,L"Exoboot Connect");SetWindowTextW(subtitle_,tr(L"Связь с существующей сессией",L"A connection to your existing session"));
        const wchar_t* ru[]={L"Состояние",L"Устройства",L"Уведомления",L"Настройки"};const wchar_t* en[]={L"Status",L"Devices",L"Notifications",L"Settings"};
        for(int i=0;i<4;++i)SetWindowTextW(control(kNavHome+i),tr(ru[i],en[i]));
        SetWindowTextW(status_,phase_title().c_str());SetWindowTextW(description_,phase_detail().c_str());
        const auto count=std::to_wstring(inventory_.devices.size());SetWindowTextW(usb_,(std::wstring(tr(L"USB-интерфейсы Exoboot: ",L"Exoboot USB interfaces: "))+count).c_str());
        SetWindowTextW(gateway_,(L"Gateway: "+Wide(prefs_.endpoint.url())).c_str());
        std::wstring a=tr(L"Ключи остаются у gateway. Connect их не читает.",L"Credentials remain with the gateway. Connect never reads them.");
        if(view_.epoch)a=tr(L"Наблюдаемая сессия: ",L"Observed session: ")+std::to_wstring(view_.epoch)+L" · "+a;SetWindowTextW(access_,a.c_str());
        std::wstring detail=observation_.gateway?Wide(observation_.gateway->message):Wide(observation_.detail);
        if(!inventory_.error.empty())detail+=L"\r\nPnP: "+inventory_.error;
        if(detail.empty())detail=tr(L"Подробности появятся после ответа gateway.",L"Details will appear after the gateway responds.");SetWindowTextW(detail_,detail.c_str());
        SetWindowTextW(devices_label_,tr(L"Только сведения Windows. Эти интерфейсы не открываются и не выбираются для управления.",L"Windows metadata only. These interfaces are never opened or selected for control."));
        SetWindowTextW(control(kOpen),open_intent_?tr(L"Повторная проверка…",L"Rechecking…"):tr(L"Открыть Exoboot",L"Open Exoboot"));
        SetWindowTextW(control(kRefresh),tr(L"Обновить",L"Refresh"));SetWindowTextW(control(kHelp),tr(L"Как подключить",L"Connection help"));
        SetWindowTextW(control(kSaveUrl),tr(L"Применить",L"Apply"));SetWindowTextW(control(kClear),tr(L"Очистить историю",L"Clear history"));
        SetWindowTextW(url_label_,tr(L"Адрес существующего локального gateway",L"Existing local gateway address"));
        SetWindowTextW(control(kGuest),tr(L"Гостевой режим: только статус, без открытия управления",L"Guest mode: status only, without opening control"));
        SetWindowTextW(control(kNotifications),tr(L"Системные уведомления об изменении состояния",L"System notifications for state changes"));
        SetWindowTextW(control(kAutostart),tr(L"Запускать Connect при входе в Windows",L"Start Connect when I sign in to Windows"));
        SetWindowTextW(theme_label_,tr(L"Тема",L"Theme"));SetWindowTextW(language_label_,tr(L"Язык",L"Language"));
        SetWindowTextW(settings_note_,offline_?tr(L"Автономная проверка: настройки действуют только в этом окне. Закрытие завершает Connect; внешний доступ отключён.",L"Offline validation: settings apply to this window only. Closing exits Connect; external access is disabled."):
            tr(L"Стандартное уведомление Windows открывает Connect. Веб-интерфейс открывается отдельной кнопкой после проверки сессии. Закрытие окна оставляет Connect в трее.",L"Standard Windows notifications open Connect. A separate button opens the Web console after checking the session. Closing keeps Connect in the tray."));
        caption_names();
        if(accessibility_){
            const auto name=[&](int id,const wchar_t* text){accessibility_->SetHwndPropStr(control(id),OBJID_CLIENT,CHILDID_SELF,PROPID_ACC_NAME,text);};
            name(kUrl,tr(L"Адрес существующего локального gateway",L"Existing local gateway address"));name(kTheme,tr(L"Тема Connect",L"Connect theme"));name(kLanguage,tr(L"Язык Connect",L"Connect language"));
            accessibility_->SetHwndPropStr(device_list_,OBJID_CLIENT,CHILDID_SELF,PROPID_ACC_NAME,tr(L"Обнаруженные интерфейсы Exoboot",L"Discovered Exoboot interfaces"));
            accessibility_->SetHwndPropStr(history_list_,OBJID_CLIENT,CHILDID_SELF,PROPID_ACC_NAME,tr(L"История состояния Connect",L"Connect state history"));
        }
        SendMessageW(control(kGuest),BM_SETCHECK,prefs_.guest?BST_CHECKED:BST_UNCHECKED,0);SendMessageW(control(kNotifications),BM_SETCHECK,prefs_.notifications?BST_CHECKED:BST_UNCHECKED,0);SendMessageW(control(kAutostart),BM_SETCHECK,autostart_?BST_CHECKED:BST_UNCHECKED,0);
        SendMessageW(control(kTheme),CB_SETCURSEL,prefs_.theme==Theme::Dark?0:prefs_.theme==Theme::Light?1:2,0);SendMessageW(control(kLanguage),CB_SETCURSEL,prefs_.language==Language::Russian?0:1,0);
        SetWindowTextW(footer_label_,footer_.empty()?tr(L"Наблюдатель · без доступа к USB-командам",L"Observer · no access to USB commands"):footer_.c_str());
        syncing_=false;layout();update_tray();
    }
    void layout(){
        if(!window_||!title_)return;RECT r{};GetClientRect(window_,&r);width_=static_cast<float>(r.right)/scale_;height_=static_cast<float>(r.bottom)/scale_;
        // Status refreshes preserve focus/caret in visible native controls.
        for(auto& c:controls_)c.wanted=false;content_height_=0;
        place(title_,82,22,width_-230,38);place(subtitle_,82,62,width_-108,23);
        place(control(kMinimize),width_-138,12,40,40);place(control(kMaximize),width_-94,12,40,40);place(control(kClose),width_-50,12,40,40);
        const float nav=(width_-40)/4.f;for(int i=0;i<4;++i)place(control(kNavHome+i),20+nav*i,96,nav,44);
        const float inner=std::max(1.f,width_-48);place(footer_label_,24,height_-28,inner,22);
        // A native list must fit the outer viewport: clipping a taller HWND
        // hides rows that its own keyboard scrolling still considers visible.
        const float list_viewport=std::floor(body_height()*scale_)/scale_;
        const auto text=[&](HWND item,float& y,float minimum){const float h=text_height(item,inner,minimum);place_body(item,24,y,inner,h);y+=h;};
        if(page_==0){
            float y=9;const float status_height=text_height(status_,width_-92,32);place_body(status_,68,y,width_-92,status_height);y+=status_height+16;
            text(description_,y,60);y+=14;text(usb_,y,24);y+=10;text(gateway_,y,24);y+=12;text(access_,y,40);y+=8;text(detail_,y,44);y+=14;
            const bool row=inner>=528;const float actions=row?44.f:148.f;y=std::max(y,body_height()-actions-10);
            if(row){place_body(control(kOpen),24,y,220,44,view_.may_open&&!open_intent_);place_body(control(kRefresh),256,y,120,44,!offline_&&!paused_);place_body(control(kHelp),388,y,inner-364,44);}
            else {place_body(control(kOpen),24,y,inner,44,view_.may_open&&!open_intent_);place_body(control(kRefresh),24,y+52,inner,44,!offline_&&!paused_);place_body(control(kHelp),24,y+104,inner,44);}
        }else if(page_==1){
            float y=6;text(devices_label_,y,60);y+=12;const bool row=inner>=326;const float actions=row?44.f:96.f;
            const float list_height=std::min(list_viewport,std::max(80.f,body_height()-y-actions-24));
            if(list_height>=1.f)place_body(device_list_,24,y,inner,list_height);y+=list_height+14;
            if(row){place_body(control(kRefresh),24,y,150,44,!offline_&&!paused_);place_body(control(kHelp),width_-188,y,164,44);}
            else {place_body(control(kRefresh),24,y,inner,44,!offline_&&!paused_);place_body(control(kHelp),24,y+52,inner,44);}
        }else if(page_==2){
            const float list_height=std::min(list_viewport,std::max(120.f,body_height()-80));
            if(list_height>=1.f)place_body(history_list_,24,12,inner,list_height);
            place_body(control(kClear),24,list_height+26,std::min(inner,210.f),44,!history_.empty());
        }else{
            float y=6;text(url_label_,y,22);y+=6;
            if(inner>=400){place_body(control(kUrl),24,y+3,inner-132,38);place_body(control(kSaveUrl),width_-144,y,120,44);y+=56;}
            else {place_body(control(kUrl),24,y,inner,38);y+=46;place_body(control(kSaveUrl),24,y,inner,44);y+=56;}
            for(int id:{kGuest,kNotifications,kAutostart}){const float h=text_height(control(id),std::max(1.f,inner-64),40);place_body(control(id),24,y,inner,h,id!=kAutostart||(!offline_&&!prefs_.guest));y+=h+4;}y+=8;
            if(inner>=440){const float half=(inner-16)/2;place_body(theme_label_,24,y,half,22);place_body(language_label_,40+half,y,half,22);y+=28;place_body(control(kTheme),24,y,half,160);place_body(control(kLanguage),40+half,y,half,120);y+=46;}
            else {for(const auto pair:{std::pair{theme_label_,control(kTheme)},std::pair{language_label_,control(kLanguage)}}){text(pair.first,y,22);y+=6;place_body(pair.second,24,y,inner,160);y+=46;}}
            text(settings_note_,y,62);y+=12;y=std::max(y,body_height()-54);place_body(control(kHelp),24,y,std::min(inner,190.f),44);
        }
        finish_layout();
        InvalidateRect(window_,nullptr,FALSE);
    }
    void list_inventory(){
        SendMessageW(device_list_,LB_RESETCONTENT,0,0);
        for(const auto& d:inventory_.devices)SendMessageW(device_list_,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(d.name.c_str()));
        if(inventory_.devices.empty())SendMessageW(device_list_,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(tr(L"Подходящие интерфейсы не обнаружены",L"No matching interfaces found")));
    }
    void history(std::wstring text){
        SYSTEMTIME now{};GetLocalTime(&now);wchar_t time[16]{};swprintf(time,16,L"%02u:%02u:%02u  ",now.wHour,now.wMinute,now.wSecond);
        history_.push_front({std::wstring(time)+std::move(text),view_.phase});if(history_.size()>100)history_.pop_back();
        SendMessageW(history_list_,LB_RESETCONTENT,0,0);for(const auto& line:history_)SendMessageW(history_list_,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(line.text.c_str()));
    }
    void receive(){
        auto result=observer_.take();if(!result||result->configuration!=configuration_)return;
        const bool changed_inventory=inventory_.devices!=result->inventory.devices;
        inventory_=std::move(result->inventory);observation_=std::move(result->observation);serial_=result->serial;
        auto current_inputs=inputs();view_=Reduce(current_inputs,observation_);
        if(observation_.gateway&&observation_.gateway->source!=Source::Demo&&observation_.gateway->connected)previously_online_=true;
        const auto key=NotificationKey(current_inputs,view_);
        if(!notified_||*notified_!=key){history(phase_title());
            if(ShouldNotify(notified_?&*notified_:nullptr,key,prefs_.notifications,prefs_.guest,offline_))balloon();notified_=key;}
        if(open_intent_&&result->ticket>=open_intent_->request_ticket){const auto intent=*open_intent_;open_intent_.reset();
            if(CanCompleteOpen(intent,inputs(),observation_,result->ticket)){
                std::wstring error;if(!OpenBrowser(intent.endpoint,error))footer_=error;
                else {footer_=tr(L"Открыт проверенный локальный адрес",L"Opened the verified local address");history(footer_);}
            }else footer_=tr(L"Сессия изменилась или недоступна. Открытие отменено.",L"The session changed or is unavailable. Opening was cancelled.");}
        if(changed_inventory)list_inventory();update_text();
    }
    void request_open(){
        view_=Reduce(inputs(),observation_);
        if(!view_.may_open||open_intent_){show();return;}
        OpenIntent intent{prefs_.endpoint,configuration_,view_.epoch};
        intent.request_ticket=observer_.request();open_intent_=intent;footer_=tr(L"Проверяем текущую сессию перед открытием…",L"Rechecking the current session before opening…");update_text();
    }
    void reset_observation(){
        ++configuration_;open_intent_.reset();remove_balloon();observation_={};previously_online_=false;view_=Reduce(inputs(),observation_);observer_.configure(prefs_.endpoint,configuration_,paused_);update_text();
    }
    void save(){std::wstring error;if(!SavePreferences(prefs_,offline_,error))footer_=error;else footer_=offline_?tr(L"Изменение только для автономной проверки",L"Change applies to offline validation only"):tr(L"Настройки Connect сохранены",L"Connect preferences saved");}
    void help(){
        MessageBoxW(window_,tr(
            L"Connect читает сведения Windows и состояние уже работающего gateway.\n\nУкажите его адрес http://127.0.0.1:PORT/. Gateway должен владеть единственным USB-сеансом и существующим ключом MEAPI. Не запускайте второй клиент управления той же консолью.\n\nConnect не устанавливает драйверы, не запускает Python и не выполняет сопряжение. Если gateway отсутствует, этот компонент требуется подготовить отдельно. В гостевом режиме доступен только статус.\n\nСистемное уведомление открывает Connect. Кнопка «Открыть Exoboot» заново проверяет текущую сессию. В обычном режиме закрытие окна оставляет трей. Выход завершает только Connect.",
            L"Connect reads Windows metadata and the status of an existing gateway.\n\nEnter its http://127.0.0.1:PORT/ address. The gateway must own the single USB session and an existing MEAPI key. Do not run a second control client for that console.\n\nConnect installs no driver, launches no Python and performs no pairing. If no gateway is available, that component must be prepared separately. Guest mode provides status only.\n\nA system notification opens Connect. The Open Exoboot button rechecks the current session. In normal mode, closing keeps the tray. Exit stops only Connect."),L"Exoboot Connect",MB_OK|MB_ICONINFORMATION);
    }
    void commit_combo(int id,LRESULT value){
        if(id==kTheme&&value>=0&&value<=2){
            const Theme next=value==0?Theme::Dark:value==1?Theme::Light:Theme::System;
            if(next==prefs_.theme)return;prefs_.theme=next;save();theme();update_text();
        }else if(id==kLanguage&&value>=0&&value<=1){
            const Language next=value==0?Language::Russian:Language::English;
            if(next==prefs_.language)return;prefs_.language=next;save();list_inventory();update_text();
        }
    }
    void finish_combo_edits(){
        for(int i=0;i<2;++i)if(combo_edits_[i].active&&SendMessageW(control(i==0?kTheme:kLanguage),CB_GETDROPPEDSTATE,0,0))return;
        const ComboEdit edits[]={combo_edits_[0],combo_edits_[1]};
        combo_edits_[0]={};combo_edits_[1]={};
        for(int i=0;i<2;++i)if(edits[i].active&&edits[i].accepted)commit_combo(i==0?kTheme:kLanguage,edits[i].value);
        update_text();
    }
    void command(int id,int code){
        if(syncing_)return;
        if(id==kTheme||id==kLanguage){
            auto& edit=combo_edits_[id==kTheme?0:1];
            if(code==CBN_DROPDOWN){edit={true,false,CB_ERR};return;}
            if(code==CBN_SELENDOK){
                if(edit.active){edit.accepted=true;edit.value=SendMessageW(control(id),CB_GETCURSEL,0,0);}
                else commit_combo(id,SendMessageW(control(id),CB_GETCURSEL,0,0));
                PostMessageW(window_,kComboCloseMessage,0,0);return;
            }
            if(code==CBN_SELENDCANCEL){edit.accepted=false;return;}
            // SELCHANGE may arrive after CLOSEUP: keep the transaction until
            // this posted message runs, so a cancelled draft cannot be saved.
            if(code==CBN_CLOSEUP){PostMessageW(window_,kComboCloseMessage,0,0);return;}
            if(code==CBN_SELCHANGE&&!edit.active)commit_combo(id,SendMessageW(control(id),CB_GETCURSEL,0,0));
            return;
        }
        if(id>=kNavHome&&id<=kNavSettings&&code==BN_CLICKED){page_=static_cast<unsigned>(id-kNavHome);scroll_=0;update_text();return;}
        switch(id){
        case kOpen:if(code==BN_CLICKED)request_open();break;case kRefresh:if(code==BN_CLICKED&&!offline_&&!paused_)observer_.request();break;
        case kHelp:if(code==BN_CLICKED)help();break;
        case kSaveUrl:if(code==BN_CLICKED){wchar_t text[100]{};GetWindowTextW(control(kUrl),text,100);std::string error;auto endpoint=ParseEndpoint(Utf8(text),error);
            if(!endpoint)footer_=tr(L"Нужен адрес http://127.0.0.1:PORT/ без пути и параметров.",L"Use http://127.0.0.1:PORT/ without paths or query parameters.");
            else {prefs_.endpoint=*endpoint;save();SetWindowTextW(control(kUrl),Wide(prefs_.endpoint.url()).c_str());reset_observation();}update_text();}break;
        case kGuest:if(code==BN_CLICKED){prefs_.guest=SendMessageW(control(kGuest),BM_GETCHECK,0,0)==BST_CHECKED;save();reset_observation();}break;
        case kNotifications:if(code==BN_CLICKED){prefs_.notifications=SendMessageW(control(kNotifications),BM_GETCHECK,0,0)==BST_CHECKED;save();if(!prefs_.notifications)remove_balloon();update_text();}break;
        case kAutostart:if(code==BN_CLICKED){if(offline_||prefs_.guest){update_text();break;}const bool enabled=SendMessageW(control(kAutostart),BM_GETCHECK,0,0)==BST_CHECKED;std::wstring error;
            if(!WriteAutostart(enabled,error))footer_=error;autostart_=ReadAutostart();update_text();}break;
        case kClear:if(code==BN_CLICKED){history_.clear();SendMessageW(history_list_,LB_RESETCONTENT,0,0);update_text();}break;
        case kMinimize:if(code==BN_CLICKED){if(flyout_)show();ShowWindow(window_,SW_MINIMIZE);}break;
        case kMaximize:if(code==BN_CLICKED){if(flyout_)show();ShowWindow(window_,IsZoomed(window_)?SW_RESTORE:SW_MAXIMIZE);update_text();}break;
        case kClose:if(code==BN_CLICKED)SendMessageW(window_,WM_CLOSE,0,0);break;
        }
    }
    HICON make_icon(unsigned pixels){
        // Destination-size D2D rendering of the canonical SVG-derived geometry.
        if(!pixels||pixels>1024)return nullptr;
        std::vector<std::uint8_t> mask_bits(((pixels+15)/16)*2*pixels,0);
        HDC dc=CreateCompatibleDC(nullptr);if(!dc)return nullptr;
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=static_cast<LONG>(pixels);info.bmiHeader.biHeight=-static_cast<LONG>(pixels);info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        void* bits{};HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        HBITMAP mask=CreateBitmap(static_cast<int>(pixels),static_cast<int>(pixels),1,1,mask_bits.data());
        if(!bitmap||!mask){if(bitmap)DeleteObject(bitmap);if(mask)DeleteObject(mask);DeleteDC(dc);return nullptr;}
        std::fill_n(static_cast<std::uint32_t*>(bits),pixels*pixels,0u);auto previous=SelectObject(dc,bitmap);
        ID2D1DCRenderTarget* target{};ID2D1SolidColorBrush* brush{};
        auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        HRESULT hr=factory_->CreateDCRenderTarget(&properties,&target);
        RECT area{0,0,static_cast<LONG>(pixels),static_cast<LONG>(pixels)};
        if(SUCCEEDED(hr))hr=target->BindDC(dc,&area);if(SUCCEEDED(hr))hr=target->CreateSolidColorBrush(Color(palette_.accent),&brush);
        if(SUCCEEDED(hr)){target->BeginDraw();target->Clear(D2D1::ColorF(0,0.f));const auto drawn=painter_.Draw(target,EXV_BRAND_CONNECT_APP,D2D1::RectF(0,0,static_cast<float>(pixels),static_cast<float>(pixels)),Color(palette_.accent),brush);hr=target->EndDraw();if(FAILED(drawn))hr=drawn;}
        Release(brush);Release(target);SelectObject(dc,previous);DeleteDC(dc);HICON result{};
        if(SUCCEEDED(hr)){ICONINFO item{};item.fIcon=TRUE;item.hbmColor=bitmap;item.hbmMask=mask;result=CreateIconIndirect(&item);}DeleteObject(mask);DeleteObject(bitmap);return result;
    }
    void refresh_icons(){
        HICON small=make_icon(static_cast<unsigned>(GetSystemMetricsForDpi(SM_CXSMICON,dpi_)));
        HICON large=make_icon(static_cast<unsigned>(GetSystemMetricsForDpi(SM_CXICON,dpi_)));
        if(!small||!large){if(small)DestroyIcon(small);if(large)DestroyIcon(large);throw std::runtime_error("Cannot render the Connect application icon");}
        SendMessageW(window_,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(small));SendMessageW(window_,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(large));
        const auto old_small=icon_,old_large=large_icon_;icon_=small;large_icon_=large;
        if(tray_){NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;data.uFlags=NIF_ICON;data.hIcon=icon_;Shell_NotifyIconW(NIM_MODIFY,&data);}
        if(old_small)DestroyIcon(old_small);if(old_large)DestroyIcon(old_large);
    }
    void add_tray(){
        if(offline_||tray_)return;NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;data.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP|NIF_SHOWTIP;data.hIcon=icon_;data.uCallbackMessage=kTrayMessage;lstrcpynW(data.szTip,L"Exoboot Connect",128);
        tray_=Shell_NotifyIconW(NIM_ADD,&data)!=FALSE;if(tray_){data.uVersion=NOTIFYICON_VERSION_4;Shell_NotifyIconW(NIM_SETVERSION,&data);}
    }
    void remove_tray()noexcept{if(!tray_)return;NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;Shell_NotifyIconW(NIM_DELETE,&data);tray_=false;}
    void update_tray(){if(!tray_)return;NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;data.uFlags=NIF_TIP;const auto text=L"Exoboot Connect — "+phase_title();lstrcpynW(data.szTip,text.c_str(),128);Shell_NotifyIconW(NIM_MODIFY,&data);}
    void remove_balloon(){if(!tray_)return;NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;data.uFlags=NIF_INFO;Shell_NotifyIconW(NIM_MODIFY,&data);}
    void balloon(){
        if(!tray_)return;NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;data.uFlags=NIF_INFO|NIF_REALTIME;
        lstrcpynW(data.szInfoTitle,phase_title().c_str(),64);const auto body=view_.may_open?tr(L"Веб-интерфейс доступен. Щёлкните, чтобы открыть Connect.",L"The Web console is available. Click to open Connect."):phase_detail();lstrcpynW(data.szInfo,body.c_str(),256);
        data.dwInfoFlags=view_.phase==Phase::AccessDenied?NIIF_WARNING:NIIF_INFO;
        Shell_NotifyIconW(NIM_MODIFY,&data);
    }
    void show(){
        if(flyout_){flyout_=false;page_=normal_page_;scroll_=0;const RECT bounds=fit_bounds(normal_bounds_);SetWindowPos(window_,nullptr,bounds.left,bounds.top,bounds.right-bounds.left,bounds.bottom-bounds.top,SWP_NOACTIVATE|SWP_NOZORDER);update_text();}
        ShowWindow(window_,IsIconic(window_)?SW_RESTORE:SW_SHOW);SetForegroundWindow(window_);
    }
    static RECT fit_bounds(RECT bounds){
        MONITORINFO info{sizeof(info)};if(GetMonitorInfoW(MonitorFromRect(&bounds,MONITOR_DEFAULTTONEAREST),&info)){
            const LONG width=std::min(bounds.right-bounds.left,info.rcWork.right-info.rcWork.left),height=std::min(bounds.bottom-bounds.top,info.rcWork.bottom-info.rcWork.top);
            bounds.left=std::clamp(bounds.left,info.rcWork.left,info.rcWork.right-width);bounds.top=std::clamp(bounds.top,info.rcWork.top,info.rcWork.bottom-height);bounds.right=bounds.left+width;bounds.bottom=bounds.top+height;
        }return bounds;
    }
    void show_flyout(){
        // Reuse the live panel: no second observer or duplicate status state.
        if(offline_){show();return;}
        if(!flyout_&&(IsWindowVisible(window_)||IsIconic(window_)||IsZoomed(window_))){show();return;}
        if(!flyout_){if(!GetWindowRect(window_,&normal_bounds_)){show();return;}normal_page_=page_;flyout_=true;page_=0;scroll_=0;}
        NOTIFYICONIDENTIFIER identity{};identity.cbSize=sizeof(identity);identity.hWnd=window_;identity.uID=1;
        RECT anchor{};const bool have_anchor=SUCCEEDED(Shell_NotifyIconGetRect(&identity,&anchor));
        const HMONITOR monitor=have_anchor?MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST):MonitorFromWindow(window_,MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{sizeof(info)};
        if(GetMonitorInfoW(monitor,&info)){
            const auto position=[&](int width,int height){
                width=std::min(width,static_cast<int>(info.rcWork.right-info.rcWork.left));height=std::min(height,static_cast<int>(info.rcWork.bottom-info.rcWork.top));
                const int gap=std::max(4,static_cast<int>(8*scale_));
                int x=have_anchor?anchor.right-width:info.rcWork.right-width-gap;
                int y=have_anchor?anchor.top-height-gap:info.rcWork.bottom-height-gap;
                x=std::max(static_cast<int>(info.rcWork.left),std::min(x,static_cast<int>(info.rcWork.right)-width));
                y=std::max(static_cast<int>(info.rcWork.top),std::min(y,static_cast<int>(info.rcWork.bottom)-height));
                SetWindowPos(window_,nullptr,x,y,width,height,SWP_NOACTIVATE|SWP_NOZORDER);
            };
            position(static_cast<int>(680*scale_),static_cast<int>(620*scale_));
            // A cross-monitor move may synchronously change DPI and physical size.
            RECT actual{};if(GetWindowRect(window_,&actual))position(actual.right-actual.left,actual.bottom-actual.top);
        }
        update_text();ShowWindow(window_,SW_SHOW);SetForegroundWindow(window_);SetFocus(control(view_.may_open?kOpen:kNavHome));
    }
    void tray_menu(){
        HMENU menu=CreatePopupMenu();if(!menu)return;
        AppendMenuW(menu,MF_STRING,kTrayShow,tr(L"Открыть Connect",L"Open Connect"));AppendMenuW(menu,MF_STRING|(view_.may_open?0:MF_GRAYED),kTrayOpen,tr(L"Открыть Exoboot",L"Open Exoboot"));
        AppendMenuW(menu,MF_STRING,kTraySettings,tr(L"Настройки",L"Settings"));AppendMenuW(menu,MF_STRING|(offline_?MF_GRAYED:0),kTrayPause,paused_?tr(L"Возобновить наблюдение",L"Resume observation"):tr(L"Приостановить наблюдение",L"Pause observation"));AppendMenuW(menu,MF_STRING,kTrayExit,tr(L"Выход",L"Exit"));
        NOTIFYICONIDENTIFIER identity{};identity.cbSize=sizeof(identity);identity.hWnd=window_;identity.uID=1;
        RECT anchor{};POINT p{};
        if(tray_&&SUCCEEDED(Shell_NotifyIconGetRect(&identity,&anchor))&&anchor.right>anchor.left&&anchor.bottom>anchor.top)
            p={anchor.left,anchor.bottom};
        else GetCursorPos(&p);
        SetForegroundWindow(window_);int choice=static_cast<int>(TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,p.x,p.y,window_,nullptr));DestroyMenu(menu);PostMessageW(window_,WM_NULL,0,0);
        if(choice==kTrayShow)show();else if(choice==kTrayOpen)request_open();else if(choice==kTraySettings){show();page_=3;scroll_=0;update_text();}
        else if(choice==kTrayPause&&!offline_){paused_=!paused_;reset_observation();}else if(choice==kTrayExit){quitting_=true;DestroyWindow(window_);}
    }
    void draw(){
        PAINTSTRUCT ps{};BeginPaint(window_,&ps);
        if(!target_){RECT area{};GetClientRect(window_,&area);HRESULT hr=factory_->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),D2D1::HwndRenderTargetProperties(window_,D2D1::SizeU(static_cast<UINT32>(area.right),static_cast<UINT32>(area.bottom))),&target_);
            if(SUCCEEDED(hr)){target_->SetDpi(static_cast<float>(dpi_),static_cast<float>(dpi_));hr=target_->CreateSolidColorBrush(Color(palette_.accent),&brush_);}if(FAILED(hr)){Release(brush_);Release(target_);FillRect(ps.hdc,&ps.rcPaint,background_brush_);EndPaint(window_,&ps);return;}}
        target_->BeginDraw();target_->Clear(Color(palette_.base));brush_->SetColor(Color(palette_.border));
        target_->DrawLine(D2D1::Point2F(20,144),D2D1::Point2F(width_-20,144),brush_);
        target_->DrawLine(D2D1::Point2F(24,height_-36),D2D1::Point2F(width_-24,height_-36),brush_);
        painter_.Draw(target_,EXV_BRAND_CONNECT_APP,D2D1::RectF(22,20,70,78),Color(palette_.accent),brush_);
        if(page_==0&&body_height()>0){target_->PushAxisAlignedClip(D2D1::RectF(0,kBodyTop,width_-24,height_-kFooterSpace),D2D1_ANTIALIAS_MODE_ALIASED);painter_.Draw(target_,phase_icon(),D2D1::RectF(24,162-scroll_,52,190-scroll_),Color(phase_color()),brush_);target_->PopAxisAlignedClip();}
        if(scroll_max_>0){brush_->SetColor(Color(palette_.border));target_->FillRectangle(scroll_track(),brush_);brush_->SetColor(Color(palette_.accent,dragging_?1.f:.7f));target_->FillRectangle(scroll_thumb(),brush_);}
        const auto hr=target_->EndDraw();if(hr==D2DERR_RECREATE_TARGET){Release(brush_);Release(target_);}EndPaint(window_,&ps);
    }
    void discard_control_target() noexcept {Release(control_brush_);Release(control_target_);}
    bool paint_semantic(const DRAWITEMSTRUCT& item) noexcept {
        const int id=static_cast<int>(item.CtlID);
        const bool combo=id==kTheme||id==kLanguage;
        const bool toggle=id==kGuest||id==kNotifications||id==kAutostart;
        if((!combo&&!toggle)||!item.hDC||item.rcItem.right<=item.rcItem.left||item.rcItem.bottom<=item.rcItem.top)return false;
        const bool enabled=IsWindowEnabled(control(id))&&(item.itemState&ODS_DISABLED)==0;
        const bool popup=combo&&item.CtlType==ODT_COMBOBOX&&(item.itemState&ODS_COMBOBOXEDIT)==0;
        const bool selected=popup&&(item.itemState&ODS_SELECTED);
        const bool checked=toggle&&SendMessageW(control(id),BM_GETCHECK,0,0)==BST_CHECKED;
        const unsigned background=selected?palette_.active:combo?palette_.surface:palette_.base;
        const float width=static_cast<float>(item.rcItem.right-item.rcItem.left)/scale_;
        const float height=static_cast<float>(item.rcItem.bottom-item.rcItem.top)/scale_;
        bool drawn=false;
        if(!high_contrast_){
            if(!control_target_){
                const auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),static_cast<float>(dpi_),static_cast<float>(dpi_));
                HRESULT hr=factory_->CreateDCRenderTarget(&properties,&control_target_);
                if(SUCCEEDED(hr))hr=control_target_->CreateSolidColorBrush(Color(palette_.text),&control_brush_);
                if(FAILED(hr))discard_control_target();
            }
            if(control_target_){
                control_target_->SetDpi(static_cast<float>(dpi_),static_cast<float>(dpi_));
                if(FAILED(control_target_->BindDC(item.hDC,&item.rcItem)))discard_control_target();
                else {
                    control_target_->SetTransform(D2D1::Matrix3x2F::Identity());control_target_->BeginDraw();control_target_->Clear(Color(background));
                    HRESULT icon_result=S_OK;
                    if(toggle){
                        const float y=(height-18.f)/2.f;
                        control_brush_->SetColor(Color(enabled&&checked?palette_.accent:enabled&&(item.itemState&ODS_HOTLIGHT)?palette_.muted:palette_.border));
                        control_target_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(8.f,y,40.f,y+18.f),9.f,9.f),control_brush_);
                        control_brush_->SetColor(Color(enabled?checked?palette_.base:palette_.text:palette_.muted));
                        control_target_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(checked?31.f:17.f,y+9.f),6.f,6.f),control_brush_);
                    }else if(!popup){
                        control_brush_->SetColor(Color(enabled?palette_.border:palette_.muted));
                        control_target_->DrawLine(D2D1::Point2F(8.f,height-1.f),D2D1::Point2F(width-8.f,height-1.f),control_brush_);
                        icon_result=painter_.Draw(control_target_,EXV_CHEVRON_DOWN,D2D1::RectF(width-27.f,(height-18.f)/2.f,width-9.f,(height+18.f)/2.f),Color(enabled?palette_.text:palette_.muted),control_brush_);
                    }
                    const HRESULT ended=control_target_->EndDraw();drawn=SUCCEEDED(ended)&&SUCCEEDED(icon_result);
                    if(FAILED(ended))discard_control_target();
                }
            }
        }
        if(!drawn){
            // Text remains readable during target recreation and in high contrast.
            HBRUSH fill=CreateSolidBrush(high_contrast_?GetSysColor(selected?COLOR_HIGHLIGHT:COLOR_WINDOW):Gdi(background));
            if(fill){FillRect(item.hDC,&item.rcItem,fill);DeleteObject(fill);}
            if(toggle)return false; // The native checkbox draws its HC/failure state.
        }
        wchar_t text[512]{};
        if(combo){
            const LRESULT index=item.CtlType==ODT_COMBOBOX&&item.itemID!=static_cast<UINT>(-1)?static_cast<LRESULT>(item.itemID):SendMessageW(control(id),CB_GETCURSEL,0,0);
            const LRESULT length=index>=0?SendMessageW(control(id),CB_GETLBTEXTLEN,static_cast<WPARAM>(index),0):CB_ERR;
            if(length>=0&&length<static_cast<LRESULT>(std::size(text)))SendMessageW(control(id),CB_GETLBTEXT,static_cast<WPARAM>(index),reinterpret_cast<LPARAM>(text));
        }else GetWindowTextW(control(id),text,static_cast<int>(std::size(text)));
        const int saved=SaveDC(item.hDC);
        SetBkMode(item.hDC,TRANSPARENT);
        SetTextColor(item.hDC,high_contrast_?GetSysColor(!enabled?COLOR_GRAYTEXT:selected?COLOR_HIGHLIGHTTEXT:COLOR_WINDOWTEXT):Gdi(enabled?palette_.text:palette_.muted));
        const auto previous=SelectObject(item.hDC,font_?reinterpret_cast<HGDIOBJ>(font_):GetStockObject(DEFAULT_GUI_FONT));
        RECT label=item.rcItem;label.left+=static_cast<LONG>((toggle?52.f:12.f)*scale_);label.right-=static_cast<LONG>((combo&&!popup?36.f:10.f)*scale_);
        if(toggle){RECT measured=label;DrawTextW(item.hDC,text,-1,&measured,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);label.top+=std::max(0L,((label.bottom-label.top)-(measured.bottom-measured.top))/2);}
        DrawTextW(item.hDC,text,-1,&label,DT_NOPREFIX|(toggle?DT_WORDBREAK:DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS));
        if(previous&&previous!=HGDI_ERROR)SelectObject(item.hDC,previous);
        if((item.itemState&ODS_FOCUS)&&!(item.itemState&ODS_NOFOCUSRECT)){RECT focus=item.rcItem;InflateRect(&focus,-static_cast<int>(3*scale_),-static_cast<int>(3*scale_));DrawFocusRect(item.hDC,&focus);}
        if(saved)RestoreDC(item.hDC,saved);
        return true;
    }
    void caption_names(){
        if(!control(kMinimize))return;
        // Native UIA's button provider reads HWND text, not every MSAA override.
        // Keep semantic text on the real control and paint its symbol separately.
        SetWindowTextW(control(kMinimize),tr(L"Свернуть окно",L"Minimize window"));
        SetWindowTextW(control(kMaximize),IsZoomed(window_)?tr(L"Восстановить окно",L"Restore window"):tr(L"Развернуть окно",L"Maximize window"));
        SetWindowTextW(control(kClose),offline_||!tray_?tr(L"Закрыть Connect",L"Close Connect"):tr(L"Скрыть в трей",L"Hide to tray"));
    }
    LRESULT custom_draw(NMCUSTOMDRAW* draw){
        const int id=GetDlgCtrlID(draw->hdr.hwndFrom);
        const bool caption=id==kMinimize||id==kMaximize||id==kClose;
        if(high_contrast_&&!caption)return CDRF_DODEFAULT;
        if(draw->dwDrawStage!=CDDS_PREPAINT)return CDRF_DODEFAULT;
        const bool nav=id>=kNavHome&&id<=kNavSettings;const bool selected=nav&&static_cast<unsigned>(id-kNavHome)==page_;
        const bool enabled=IsWindowEnabled(draw->hdr.hwndFrom)!=FALSE;unsigned bg=selected?palette_.active:(draw->uItemState&CDIS_HOT)?palette_.surface:palette_.base;
        HBRUSH fill=CreateSolidBrush(Gdi(bg));FillRect(draw->hdc,&draw->rc,fill);DeleteObject(fill);
        SetBkMode(draw->hdc,TRANSPARENT);SetTextColor(draw->hdc,Gdi(enabled?palette_.text:palette_.muted));auto previous=SelectObject(draw->hdc,font_);
        wchar_t text[256]{};GetWindowTextW(draw->hdr.hwndFrom,text,256);
        const wchar_t* visual=id==kMinimize?L"−":id==kMaximize?(IsZoomed(window_)?L"❐":L"□"):id==kClose?L"×":text;
        RECT area=draw->rc;InflateRect(&area,-6,-3);DrawTextW(draw->hdc,visual,-1,&area,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);SelectObject(draw->hdc,previous);
        if(selected||id==kOpen){HPEN pen=CreatePen(PS_SOLID,selected?2:1,Gdi(enabled?palette_.accent:palette_.border));auto old=SelectObject(draw->hdc,pen);MoveToEx(draw->hdc,draw->rc.left+6,draw->rc.bottom-2,nullptr);LineTo(draw->hdc,draw->rc.right-6,draw->rc.bottom-2);SelectObject(draw->hdc,old);DeleteObject(pen);}
        if(draw->uItemState&CDIS_FOCUS){InflateRect(&area,-2,-2);DrawFocusRect(draw->hdc,&area);}return CDRF_SKIPDEFAULT;
    }
    LRESULT handle(UINT message,WPARAM w,LPARAM l){
        if(message==show_message_&&show_message_){show();return 0;}if(message==taskbar_created_&&taskbar_created_){tray_=false;add_tray();update_tray();caption_names();return 0;}
        switch(message){
        case WM_NCCREATE:return DefWindowProcW(window_,message,w,l);
        case WM_CREATE:{
            dpi_=GetDpiForWindow(window_);scale_=static_cast<float>(dpi_)/96.f;create_controls();theme();
            CoCreateInstance(CLSID_AccPropServices,nullptr,CLSCTX_INPROC_SERVER,IID_IAccPropServices,reinterpret_cast<void**>(&accessibility_));
            refresh_icons();
            taskbar_created_=RegisterWindowMessageW(L"TaskbarCreated");show_message_=RegisterWindowMessageW(L"ExobootConnect.Show.R02");add_tray();
            if(!offline_){DEV_BROADCAST_DEVICEINTERFACE_W filter{};filter.dbcc_size=sizeof(filter);filter.dbcc_devicetype=DBT_DEVTYP_DEVICEINTERFACE;filter.dbcc_classguid=kMeapiInterface;devices_notify_=RegisterDeviceNotificationW(window_,&filter,DEVICE_NOTIFY_WINDOW_HANDLE);if(!devices_notify_)warning_=tr(L"Уведомления PnP недоступны; используется периодический поиск.",L"PnP notifications are unavailable; periodic discovery remains active.");}
            observer_.start(window_,offline_,prefs_.endpoint);view_=Reduce(inputs(),observation_);footer_=warning_;update_text();list_inventory();SetTimer(window_,kUiTimer,500,nullptr);return 0;}
        case WM_NCCALCSIZE:if(w)return 0;break;
        case WM_GETMINMAXINFO:{auto* m=reinterpret_cast<MINMAXINFO*>(l);m->ptMinTrackSize={static_cast<LONG>(620*scale_),static_cast<LONG>(620*scale_)};
            MONITORINFO monitor{sizeof(monitor)};if(GetMonitorInfoW(MonitorFromWindow(window_,MONITOR_DEFAULTTONEAREST),&monitor)){m->ptMaxPosition={monitor.rcWork.left-monitor.rcMonitor.left,monitor.rcWork.top-monitor.rcMonitor.top};m->ptMaxSize={monitor.rcWork.right-monitor.rcWork.left,monitor.rcWork.bottom-monitor.rcWork.top};m->ptMinTrackSize.x=std::min(m->ptMinTrackSize.x,m->ptMaxSize.x);m->ptMinTrackSize.y=std::min(m->ptMinTrackSize.y,m->ptMaxSize.y);}return 0;}
        case WM_NCHITTEST:{
            auto original=DefWindowProcW(window_,message,w,l);if(original!=HTCLIENT)return original;POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(window_,&p);
            if(!IsZoomed(window_)){const int edge=std::max(5,static_cast<int>(6*scale_));RECT r{};GetClientRect(window_,&r);const bool left=p.x<edge,right=p.x>=r.right-edge,top=p.y<edge,bottom=p.y>=r.bottom-edge;
                if(top&&left)return HTTOPLEFT;if(top&&right)return HTTOPRIGHT;if(bottom&&left)return HTBOTTOMLEFT;if(bottom&&right)return HTBOTTOMRIGHT;if(left)return HTLEFT;if(right)return HTRIGHT;if(top)return HTTOP;if(bottom)return HTBOTTOM;}
            if(p.y<static_cast<int>(90*scale_)&&p.x<static_cast<int>((width_-144)*scale_))return HTCAPTION;return HTCLIENT;}
        case WM_SIZE:if(w!=SIZE_MINIMIZED){caption_names();if(dragging_){dragging_=false;if(GetCapture()==window_)ReleaseCapture();}if(target_)target_->Resize(D2D1::SizeU(LOWORD(l),HIWORD(l)));layout();reveal(GetFocus());}return 0;
        case WM_DPICHANGED:{dpi_=HIWORD(w);scale_=static_cast<float>(dpi_)/96.f;const RECT r=fit_bounds(*reinterpret_cast<RECT*>(l));SetWindowPos(window_,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE|SWP_NOZORDER);theme();refresh_icons();layout();reveal(GetFocus());return 0;}
        case WM_MOUSEWHEEL:if(scroll_max_>0){set_scroll(scroll_-static_cast<float>(GET_WHEEL_DELTA_WPARAM(w))*36.f/WHEEL_DELTA);return 0;}break;
        case WM_LBUTTONDOWN:if(scroll_max_>0){const float x=GET_X_LPARAM(l)/scale_,y=GET_Y_LPARAM(l)/scale_;const auto track=scroll_track(),thumb=scroll_thumb();
            if(x>=track.left&&x<track.right&&y>=track.top&&y<track.bottom){if(y>=thumb.top&&y<thumb.bottom){drag_offset_=y-thumb.top;SetCapture(window_);dragging_=GetCapture()==window_;InvalidateRect(window_,nullptr,FALSE);}else set_scroll(scroll_+(y<thumb.top?-1.f:1.f)*std::max(44.f,body_height()-44.f));return 0;}}break;
        case WM_MOUSEMOVE:if(dragging_&&GetCapture()==window_){const auto track=scroll_track(),thumb=scroll_thumb();const float travel=(track.bottom-track.top)-(thumb.bottom-thumb.top);if(travel>0)set_scroll((GET_Y_LPARAM(l)/scale_-drag_offset_-track.top)*scroll_max_/travel);return 0;}break;
        case WM_LBUTTONUP:if(dragging_){dragging_=false;if(GetCapture()==window_)ReleaseCapture();InvalidateRect(window_,nullptr,FALSE);return 0;}break;
        case WM_CAPTURECHANGED:dragging_=false;InvalidateRect(window_,nullptr,FALSE);break;
        case WM_CANCELMODE:dragging_=false;if(GetCapture()==window_)ReleaseCapture();InvalidateRect(window_,nullptr,FALSE);break;
        case WM_SETTINGCHANGE:case WM_THEMECHANGED:theme();update_text();return 0;
        case WM_ERASEBKGND:return 1;case WM_PAINT:draw();return 0;
        case WM_CTLCOLORSTATIC:{HDC dc=reinterpret_cast<HDC>(w);SetBkColor(dc,Gdi(palette_.base));SetTextColor(dc,Gdi(reinterpret_cast<HWND>(l)==status_?phase_color():reinterpret_cast<HWND>(l)==description_||reinterpret_cast<HWND>(l)==footer_label_?palette_.muted:palette_.text));return reinterpret_cast<LRESULT>(background_brush_);}
        case WM_CTLCOLORBTN:{HDC dc=reinterpret_cast<HDC>(w);SetBkColor(dc,Gdi(palette_.base));SetTextColor(dc,Gdi(palette_.text));return reinterpret_cast<LRESULT>(background_brush_);}
        case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{HDC dc=reinterpret_cast<HDC>(w);SetBkColor(dc,Gdi(palette_.surface));SetTextColor(dc,Gdi(palette_.text));return reinterpret_cast<LRESULT>(field_brush_);}
        case WM_MEASUREITEM:{auto* item=reinterpret_cast<MEASUREITEMSTRUCT*>(l);
            if(item&&item->CtlType==ODT_COMBOBOX&&(item->CtlID==kTheme||item->CtlID==kLanguage)){item->itemHeight=static_cast<UINT>(32.f*scale_);return TRUE;}break;}
        case WM_DRAWITEM:{auto* item=reinterpret_cast<DRAWITEMSTRUCT*>(l);
            if(item&&item->CtlType==ODT_COMBOBOX&&control(static_cast<int>(item->CtlID))==item->hwndItem)
                return paint_semantic(*item)?TRUE:FALSE;break;}
        case WM_NOTIFY:{auto* header=reinterpret_cast<NMHDR*>(l);if(header&&header->code==NM_CUSTOMDRAW){const int id=GetDlgCtrlID(header->hwndFrom);
            const bool push=(id>=kNavHome&&id<=kNavSettings)||id==kOpen||id==kRefresh||id==kHelp||id==kSaveUrl||id==kClear||id==kMinimize||id==kMaximize||id==kClose;
            const bool toggle=id==kGuest||id==kNotifications||id==kAutostart;
            if(toggle&&!high_contrast_&&control(id)==header->hwndFrom){const auto* draw=reinterpret_cast<NMCUSTOMDRAW*>(l);
                if(draw->dwDrawStage!=CDDS_PREPAINT)return CDRF_DODEFAULT;
                DRAWITEMSTRUCT item{};item.CtlType=ODT_BUTTON;item.CtlID=static_cast<UINT>(id);item.hwndItem=header->hwndFrom;item.hDC=draw->hdc;item.rcItem=draw->rc;
                if(!IsWindowEnabled(item.hwndItem)||(draw->uItemState&CDIS_DISABLED))item.itemState|=ODS_DISABLED;
                if(GetFocus()==item.hwndItem||(draw->uItemState&CDIS_FOCUS))item.itemState|=ODS_FOCUS;
                if(draw->uItemState&CDIS_HOT)item.itemState|=ODS_HOTLIGHT;
                if(SendMessageW(item.hwndItem,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)item.itemState|=ODS_NOFOCUSRECT;
                return paint_semantic(item)?CDRF_SKIPDEFAULT:CDRF_DODEFAULT;}
            if(push&&control(id)==header->hwndFrom)return custom_draw(reinterpret_cast<NMCUSTOMDRAW*>(l));}break;}
        case WM_COMMAND:{const int id=LOWORD(w);if(l&&control(id)==reinterpret_cast<HWND>(l))command(id,HIWORD(w));return 0;}
        case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE&&flyout_){DWORD next_process{};if(l)GetWindowThreadProcessId(reinterpret_cast<HWND>(l),&next_process);
            if(next_process!=GetCurrentProcessId()){open_intent_.reset();ShowWindow(window_,SW_HIDE);}}break;
        case WM_DEVICECHANGE:if(!offline_&&(w==DBT_DEVICEARRIVAL||w==DBT_DEVICEREMOVECOMPLETE||w==DBT_DEVNODES_CHANGED))observer_.request();return TRUE;
        case kResultMessage:receive();return 0;
        case kFocusMessage:if(GetFocus()==reinterpret_cast<HWND>(w))reveal(reinterpret_cast<HWND>(w));return 0;
        case kComboCloseMessage:finish_combo_edits();return 0;
        case WM_TIMER:if(w==kUiTimer){const auto before=view_.phase;view_=Reduce(inputs(),observation_);if(before!=view_.phase)update_text();}return 0;
        case kTrayMessage:{const UINT event=LOWORD(l);if(event==WM_CONTEXTMENU||event==WM_RBUTTONUP)tray_menu();else if(event==NIN_BALLOONUSERCLICK){show();if(!offline_&&!paused_)observer_.request();}else if(event==NIN_SELECT||event==NIN_KEYSELECT||event==WM_LBUTTONUP)show_flyout();return 0;}
        case WM_CLOSE:open_intent_.reset();if(tray_&&!quitting_&&!offline_){ShowWindow(window_,SW_HIDE);return 0;}DestroyWindow(window_);return 0;
        case WM_QUERYENDSESSION:return TRUE;case WM_ENDSESSION:if(w){quitting_=true;DestroyWindow(window_);}return 0;
        case WM_DESTROY:KillTimer(window_,kUiTimer);observer_.stop();remove_tray();if(devices_notify_){UnregisterDeviceNotification(devices_notify_);devices_notify_=nullptr;}PostQuitMessage(0);return 0;
        case WM_NCDESTROY:{HWND old=window_;SetWindowLongPtrW(old,GWLP_USERDATA,0);const auto value=DefWindowProcW(old,message,w,l);window_=nullptr;return value;}
        }return DefWindowProcW(window_,message,w,l);
    }
};
}
int Run(HINSTANCE instance,bool offline,bool background){App app(instance,offline,background);return app.run();}
} // namespace exoboot::connect

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int){
    using namespace exoboot::connect;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(com))return 1;
    int result=1;HANDLE mutex{};
    try{
        int count{};LPWSTR* arguments=CommandLineToArgvW(GetCommandLineW(),&count);if(!arguments)throw std::runtime_error("Cannot read process arguments");
        struct Arguments{LPWSTR* p;~Arguments(){LocalFree(p);}} cleanup{arguments};bool offline=false,background=false;
        for(int i=1;i<count;++i){if(!std::wcscmp(arguments[i],L"--offline"))offline=true;else if(!std::wcscmp(arguments[i],L"--background"))background=true;else throw std::runtime_error("Supported arguments: --background, --offline");}
        const auto name=L"Local\\ExobootConnect.R02."+UserSid()+(offline?L".Offline":L"");
        mutex=CreateMutexW(nullptr,FALSE,name.c_str());if(!mutex)throw std::runtime_error("Cannot acquire the current-user singleton");
        if(GetLastError()==ERROR_ALREADY_EXISTS){
            HWND window{};for(unsigned attempt=0;attempt<40&&!window;++attempt){window=FindWindowW(offline?L"ExobootConnect.R02.Offline.Window":L"ExobootConnect.R02.Window",nullptr);if(!window)Sleep(25);}
            if(window){const auto message=RegisterWindowMessageW(L"ExobootConnect.Show.R02");SendNotifyMessageW(window,message,0,0);}result=0;
        }else {INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES};if(!InitCommonControlsEx(&controls))throw std::runtime_error("Cannot initialize native controls");result=Run(instance,offline,background);}
    }catch(const std::exception& e){try{MessageBoxW(nullptr,Wide(e.what()).c_str(),L"Exoboot Connect",MB_OK|MB_ICONERROR);}catch(...){}}
    catch(...){MessageBoxW(nullptr,L"Unexpected Connect startup failure",L"Exoboot Connect",MB_OK|MB_ICONERROR);}
    if(mutex)CloseHandle(mutex);CoUninitialize();return result;
}
