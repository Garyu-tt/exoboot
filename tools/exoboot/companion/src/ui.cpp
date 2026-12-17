#include "companion/ui.hpp"
#include "companion/platform.hpp"
#include "companion/vector_icons.hpp"
#include "exoboot_ui/windows/vector_d2d.hpp"
#include "exoboot_ui/generated/presentation.h"
#include "exoboot_ui/generated/tokens.h"
#include "exo_ui/catalog.h"
#include "exo_ui/setup_catalog.h"
#include "exo_ui/theme.h"
#include "../resources/upstream/bdk/exo_ui_theme.h"

#include <windowsx.h>
#include <winver.h>
#include <commctrl.h>
#include <shellapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <oleacc.h>
#include <xinput.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <climits>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cwchar>
#include <limits>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

namespace companion {
namespace {

constexpr wchar_t kWindowClass[] = L"ExobootCompanion.NativeWindow";
constexpr UINT kTrayMessage = WM_APP + 41;
constexpr UINT_PTR kPollTimer = 1;
constexpr UINT_PTR kAnimationTimer = 2;
constexpr UINT_PTR kGamepadTimer = 3;
constexpr unsigned kPageCount = static_cast<unsigned>(UiPage::Count);
constexpr float kStatusHeight=32.f;
constexpr float kContentTop=120.f;
constexpr float kLogicalTop=148.f;
constexpr float kContentShift=kLogicalTop-kContentTop;
constexpr float kFooterHeight=38.f;
constexpr int kNavBase = 1000;
constexpr int kSectionBase = 1050;
constexpr unsigned kSectionCount=5;
static_assert(EXUI_VISIBLE_ITEMS==5,"Shared navigation exposes at most five entries");

UiPage page_for_view(unsigned view) noexcept {
    switch(view){
    case EXUI_VIEW_DASHBOARD:return UiPage::Dashboard;
    case EXUI_VIEW_CONNECTIONS:return UiPage::Connections;
    case EXUI_VIEW_MEAPI:return UiPage::Meapi;
    case EXUI_VIEW_IPMI:return UiPage::Ipmi;
    case EXUI_VIEW_UPDATES:return UiPage::Updates;
    case EXUI_VIEW_PAIRING:return UiPage::Pairing;
    case EXUI_VIEW_BOOT:return UiPage::Boot;
    case EXUI_VIEW_FILES:return UiPage::Files;
    case EXUI_VIEW_DIAGNOSTICS:return UiPage::Diagnostics;
    case EXUI_VIEW_MODULES:return UiPage::Modules;
    case EXUI_VIEW_NOTIFICATIONS:return UiPage::Notifications;
    case EXUI_VIEW_SETTINGS:return UiPage::Settings;
    case EXUI_VIEW_THEME:return UiPage::ThemeEditor;
    case EXUI_VIEW_ZEPHYR:return UiPage::Zephyr;
    default:return UiPage::Generic;
    }
}

std::wstring utf16(const char* input){
    if(!input||!*input)return {};
    const int size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,input,-1,nullptr,0);
    if(size<=1)return {};
    std::wstring out(static_cast<std::size_t>(size),L'\0');
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,input,-1,out.data(),size))return {};
    out.resize(static_cast<std::size_t>(size-1));return out;
}
constexpr int kDashConnect = 2000, kDashRefresh = 2001, kDashDiagnostics = 2002;
constexpr int kUsbDevices = 2100, kUsbRefresh = 2101, kUsbConnect = 2102;
constexpr int kDisconnect = 2103, kWifiAddress = 2104, kWifiConnect = 2105;
constexpr int kGuestMode = 2106;
constexpr int kGatewayAddress = 2110, kGatewayConnect = 2111;
constexpr int kMeapiCaps = 2200, kMeapiStorage = 2201, kMeapiSlots = 2202;
constexpr int kMeapiTelemetry = 2203, kMeapiOutput = 2204;
constexpr int kIpmiAddress = 2300, kIpmiOpen = 2301;
constexpr int kIpmiConnect = 2302;
constexpr int kUpdateChoose = 2400, kUpdateCheck = 2401, kUpdateInstall = 2402;
constexpr int kUpdateRisk = 2403;
constexpr int kKeyImport = 2500, kKeyClear = 2501;
constexpr int kBootProfiles = 2600, kBootRefresh = 2601, kBootSelect = 2602;
constexpr int kFilePath = 2700, kFilesRefresh = 2701, kFileList = 2702;
constexpr int kFileDownload = 2703, kFileUpload = 2704, kFileDelete = 2705;
constexpr int kDiagRefresh = 2800, kDiagExport = 2801, kLogOutput = 2802, kDiagReadings = 2803;
constexpr int kModuleList = 2900, kModulesRefresh = 2901;
constexpr int kModuleInstall = 2902, kModuleRemove = 2903;
constexpr int kNotificationList = 3000, kNotificationsClear = 3001;
constexpr int kThemeSelect = 3100, kLanguageSelect = 3101;
constexpr int kAutostart = 3102, kReconnect = 3103, kMinimizeTray = 3104;
constexpr int kThemeSync = 3105;
constexpr int kConsoleThemeRefresh = 3200, kThemePreset = 3201, kThemePresetApply = 3202;
constexpr int kThemeAccent = 3203, kThemeAccentApply = 3204, kThemeField = 3205;
constexpr int kThemeValue = 3206, kThemeValueApply = 3207;
constexpr int kThemeSave = 3208, kThemeCancel = 3209, kThemeRestore = 3210;
constexpr int kParameterRead = 3300, kParameterValue = 3301, kParameterChoice = 3302;
constexpr int kParameterToggle = 3303, kParameterApply = 3304, kParameterSlider = 3305;
constexpr int kWindowBack = 9000, kWindowMinimize = 9001, kWindowMaximize = 9002, kWindowClose = 9003;
constexpr int kHeaderZephyr=9004,kHeaderWifi=9005,kHeaderBluetooth=9006,kHeaderIpmi=9007,kHeaderStatus=9008;
constexpr int kInspectorOpen=9200,kShadeBase=9100,kShadeClose=9104,kShadeOpen=9105;
constexpr bool shade_control(int id) noexcept {return id>=kShadeBase&&id<=kShadeOpen;}
constexpr int kTrayShow = 4000, kTrayConnections = 4001;
constexpr int kTrayNotifications = 4002, kTrayQuit = 4003;
constexpr std::array<unsigned,18> kOriginalHues{0,4,13,23,33,43,54,66,89,124,167,187,200,208,231,261,291,341};
bool rgb_field(unsigned field) noexcept {
    return field<14||field==EXUI_THEME_GRAPH_LINE||field==EXUI_THEME_GRAPH_FILL||field==EXUI_THEME_LEGACY_BG;
}
std::wstring rgb_text(std::uint32_t value) {
    wchar_t out[8]{};swprintf(out,std::size(out),L"#%06X",static_cast<unsigned>(value&0xffffffu));return out;
}
std::optional<std::uint64_t> unsigned_text(std::wstring_view value,unsigned base=10) {
    if(value.empty())return std::nullopt;
    std::uint64_t result=0;
    for(wchar_t c:value){
        const unsigned digit=c>=L'0'&&c<=L'9'?static_cast<unsigned>(c-L'0'):
            c>=L'a'&&c<=L'f'?static_cast<unsigned>(c-L'a'+10):c>=L'A'&&c<=L'F'?static_cast<unsigned>(c-L'A'+10):base;
        if(digit>=base||result>(UINT64_MAX-digit)/base)return std::nullopt;
        result=result*base+digit;
    }
    return result;
}
std::wstring owner_argument(std::uint64_t epoch,std::uint64_t revision,const std::wstring& payload) {
    return std::to_wstring(epoch)+L"/"+std::to_wstring(revision)+L"|"+payload;
}

constexpr bool quick_control(int id) noexcept { return id == kGuestMode || id == kThemeSync; }
constexpr bool root_control(int id) noexcept {
    return id >= kSectionBase && id < kSectionBase+static_cast<int>(kSectionCount);
}

template <class T> void release(T*& value) noexcept {
    if (value) { value->Release(); value = nullptr; }
}

struct Box {
    float x{}, y{}, w{}, h{};
    D2D1_RECT_F rect() const noexcept { return D2D1::RectF(x, y, x + w, y + h); }
    bool contains(float px,float py) const noexcept {
        return w>0.f&&h>0.f&&px>=x&&px<x+w&&py>=y&&py<y+h;
    }
};

struct Palette {
    D2D1_COLOR_F background, sidebar, surface, raised, text, muted, border;
    D2D1_COLOR_F lavender, mint, blue, peach, accent, success, warning, danger;
    D2D1_COLOR_F disabled, disabled_text;
};

D2D1_COLOR_F color(unsigned rgb, float alpha = 1.0f) noexcept {
    return D2D1::ColorF(rgb, alpha);
}

Palette palette(bool dark, bool high_contrast) {
    if (high_contrast) {
        const auto native = [](int index) {
            COLORREF c = GetSysColor(index);
            return D2D1::ColorF(GetRValue(c) / 255.f, GetGValue(c) / 255.f,
                              GetBValue(c) / 255.f);
        };
        auto bg = native(COLOR_WINDOW), fg = native(COLOR_WINDOWTEXT);
        auto hi = native(COLOR_HIGHLIGHT);
        return {bg, bg, bg, bg, fg, fg, fg, bg, bg, bg, bg, hi, fg, fg, fg,
                bg,native(COLOR_GRAYTEXT)};
    }
    // Exact pinned Exoboot Obsidian tokens. This local theme choice does not
    // imply that a connected console has reported or synchronized its theme.
    if (dark) return {
        color(EXO_BASE), color(EXO_CHROME), color(EXO_SURFACE), color(EXO_RAISED),
        color(EXO_TEXT), color(EXO_MUTED), color(EXO_BORDER),
        color(exd_obsidian.active), color(exd_obsidian.mint), color(EXO_ACTIVE), color(exd_obsidian.warning),
        color(EXO_ACCENT), color(exd_obsidian.mint), color(exd_obsidian.warning), color(exd_obsidian.danger),
        color(EXO_DISABLED), color(EXO_DISABLED_TEXT)
    };
    // Desktop light adaptation; the firmware source defines only Obsidian.
    return {
        color(exd_daylight.base), color(exd_daylight.chrome), color(exd_daylight.surface), color(0xf7f9fc),
        color(exd_daylight.text), color(exd_daylight.muted), color(exd_daylight.border),
        color(exd_daylight.active), color(exd_daylight.mint), color(exd_daylight.active), color(exd_daylight.warning),
        color(exd_daylight.accent), color(exd_daylight.mint), color(exd_daylight.warning), color(exd_daylight.danger),
        color(0xe4ebf2), color(0x54687b)
    };
}

COLORREF native_color(D2D1_COLOR_F c) noexcept {
    return RGB(static_cast<BYTE>(std::clamp(c.r, 0.f, 1.f) * 255.f),
               static_cast<BYTE>(std::clamp(c.g, 0.f, 1.f) * 255.f),
               static_cast<BYTE>(std::clamp(c.b, 0.f, 1.f) * 255.f));
}

std::uint32_t tint_key(D2D1_COLOR_F c) noexcept {
    const auto component = [](float v) {return static_cast<std::uint32_t>(std::clamp(v,0.f,1.f)*255.f+0.5f);};
    return (component(c.a)<<24) | (component(c.r)<<16) | (component(c.g)<<8) | component(c.b);
}

std::array<std::uint32_t,17> palette_key(const Palette& p) noexcept {
    return {tint_key(p.background),tint_key(p.sidebar),tint_key(p.surface),tint_key(p.raised),
        tint_key(p.text),tint_key(p.muted),tint_key(p.border),tint_key(p.lavender),tint_key(p.mint),
        tint_key(p.blue),tint_key(p.peach),tint_key(p.accent),tint_key(p.success),tint_key(p.warning),
        tint_key(p.danger),tint_key(p.disabled),tint_key(p.disabled_text)};
}

D2D1_COLOR_F blend(D2D1_COLOR_F a, D2D1_COLOR_F b, float t) noexcept {
    t = std::clamp(t, 0.f, 1.f);
    return {a.r + (b.r-a.r)*t, a.g + (b.g-a.g)*t,
            a.b + (b.b-a.b)*t, a.a + (b.a-a.a)*t};
}

std::wstring number(double value, int digits = 0) {
    if (!std::isfinite(value)) return L"—";
    wchar_t buffer[96]{};
    std::swprintf(buffer, std::size(buffer), digits ? L"%.1f" : L"%.0f", value);
    return buffer;
}

std::wstring bytes_text(std::uint64_t bytes) {
    static constexpr const wchar_t* units[] = {L"B", L"KiB", L"MiB", L"GiB", L"TiB"};
    double value = static_cast<double>(bytes);
    unsigned u = 0;
    while (value >= 1024.0 && u < 4) { value /= 1024.0; ++u; }
    return number(value, u ? 1 : 0) + L" " + units[u];
}

// Every Windows surface uses the transparent two-tone Companion resource.
HICON load_brand_icon(HINSTANCE instance,int size) {
    return static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(201),IMAGE_ICON,size,size,0));
}

std::wstring loaded_application_version() {
    std::wstring path(32768,L'\0');
    const DWORD length=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!length||length>=path.size())return L"";
    path.resize(length);DWORD ignored=0;
    const DWORD bytes=GetFileVersionInfoSizeW(path.c_str(),&ignored);
    if(!bytes||bytes>1024u*1024u)return L"";
    std::vector<std::uint8_t> data(bytes);
    if(!GetFileVersionInfoW(path.c_str(),0,bytes,data.data()))return L"";
    wchar_t* value=nullptr;UINT count=0;
    if(!VerQueryValueW(data.data(),L"\\StringFileInfo\\040904b0\\FileVersion",reinterpret_cast<void**>(&value),&count)||!value||count<1)return L"";
    return std::wstring(value,count&&value[count-1]==L'\0'?count-1:count);
}

enum class ControlKind { Nav, Primary, Secondary, Danger, Edit, Combo, Check, List, Slider, Chrome };
struct Control {
    HWND hwnd{};
    int id{};
    UiPage page{UiPage::Count};
    ControlKind kind{};
    Box box{};
    bool available{}, placed{};
    RECT native_rect{};
    bool positioned{};
};

class UiHost final {
public:
    UiHost(HINSTANCE instance, UiCallbacks callbacks)
        : instance_(instance), callbacks_(std::move(callbacks)) {}
    ~UiHost();
    int run(int show_command);
private:
    HINSTANCE instance_{};
    UiCallbacks callbacks_;
    HWND window_{}, tooltip_{};
    HICON icon_{}, small_icon_{};
    HFONT font_{}, semibold_font_{};
    HBRUSH surface_brush_{}, sidebar_brush_{};
    ID2D1Factory* factory_{};
    ID2D1HwndRenderTarget* target_{};
    ID2D1SolidColorBrush* brush_{};
    ID2D1StrokeStyle* round_stroke_{};
    IDWriteFactory* write_{};
    IAccPropServices* accessibility_{};
    exv::D2dPainter vectors_;
    ID2D1DCRenderTarget* control_target_{};
    ID2D1SolidColorBrush* control_brush_{};
    std::array<IDWriteTextFormat*, 6> formats_{};
    std::vector<Control> controls_;
    UiState state_;
    UiPage page_{UiPage::Dashboard};
    exui_registry registry_{};
    exui_router router_{};
    std::array<const exui_route*,kSectionCount> root_routes_{},middle_routes_{};
    const exui_route* hierarchy_{};
    const exui_route* preview_route_{};
    bool inspecting_{},selecting_{},shade_open_{};
    unsigned shade_section_{};
    HWND shade_previous_focus_{};
    float preview_saved_scroll_{};
    std::wstring application_version_;
    unsigned clock_minute_{60};
    unsigned nav_section_{},middle_count_{};
    std::size_t middle_start_{},middle_total_{};
    Palette colors_{palette(false, false)};
    float dpi_{96.f}, scale_{1.f}, width_{1180.f}, height_{800.f};
    float rail_{120.f}, middle_{244.f}, sidebar_{364.f}, padding_{24.f};
    float scroll_{}, content_height_{}, viewport_height_{}, middle_items_y_{132.f}, middle_item_h_{54.f}, quick_y_{};
    float scroll_grab_offset_{};
    bool scroll_dragging_{}, scroll_hot_{};
    std::array<Box,5> panels_{};
    std::array<Box,4> metrics_{};
    Box note_box_{};
    float page_fade_{1.f};
    bool dark_{}, high_contrast_{}, reduce_motion_{}, animating_{};
    bool tray_added_{}, quitting_{}, webview_closed_{}, syncing_{};
    bool controls_failed_{};
    UINT taskbar_created_{};
    int hot_control_{-1};
    std::map<int, float> hover_;
    LARGE_INTEGER frequency_{}, last_frame_{};
    ULONGLONG toast_until_{};
    std::wstring latest_toast_, local_error_, selected_device_;
    UiSeverity toast_severity_{UiSeverity::Info};
    std::optional<UiPlatformTheme> shown_theme_;
    std::optional<UiParameter> shown_parameter_;
    std::string parameter_route_;
    bool theme_dirty_{}, theme_pending_{}, parameter_dirty_{}, parameter_pending_{};
    bool editors_populated_{};
    UiLanguage editors_language_{UiLanguage::English};
    std::uint64_t theme_fields_mask_{UINT64_MAX};
    unsigned theme_field_{EXUI_THEME_ACCENT}, theme_preset_{};
    std::uint64_t editor_session_{};
    std::uint64_t theme_dispatch_revision_{}, parameter_dispatch_revision_{};
    std::uint64_t theme_dispatch_receipt_{}, parameter_dispatch_receipt_{};
    std::uint64_t theme_dispatch_session_{}, parameter_dispatch_session_{};
    std::uint64_t theme_draft_edition_{}, parameter_draft_edition_{};
    std::uint64_t theme_sent_edition_{}, parameter_sent_edition_{};
    HMODULE xinput_{};
    using XInputRead = DWORD (WINAPI*)(DWORD, XINPUT_STATE*);
    XInputRead xinput_read_{};
    DWORD gamepad_index_{XUSER_MAX_COUNT};
    WORD gamepad_buttons_{};
    int gamepad_direction_{-1};
    ULONGLONG gamepad_repeat_{};
    bool gamepad_baseline_{};
    ULONGLONG gamepad_hold_since_{};
    int editing_control_{};
    LRESULT editing_value_{};
    std::wstring editing_text_;
    bool editing_dirty_{};
    void finish_control_edit(bool accept);

    const wchar_t* tr(const wchar_t* en, const wchar_t* ru) const noexcept {
        return state_.language == UiLanguage::Russian ? ru : en;
    }
    std::wstring page_name(UiPage page) const;
    std::wstring section_name(unsigned section) const;
    std::wstring route_name(const exui_route* route) const;
    std::wstring route_short_description(const exui_route* route) const;
    std::wstring route_details(const exui_route* route) const;
    std::wstring control_description(int id) const;
    assets::Icon navigation_icon(int id) const;
    int quick_id() const noexcept;
    bool home_workspace() const noexcept;
    void sync_navigation();
    void select_preview(int id);
    void toggle_shade(bool open);
    void draw_inspector();
    void draw_shade();
    Box shade_bounds() const noexcept;
    void open_route(const char* id,bool focus_middle=true);
    void restore_route(bool focus_middle);
    void navigate(exui_input_intent intent);
    void activate_focused();
    void poll_gamepad();
    const exui_feature* current_feature() const;
    bool theme_current() const;
    bool theme_editable() const;
    bool parameter_current() const;
    bool parameter_editable() const;
    void sync_editors(bool reload=false);
    void read_parameter();
    void submit_parameter();
    void submit_theme(UiAction action,const std::wstring& payload=L"");
    std::wstring theme_field_label(unsigned field) const;
    std::wstring parameter_description(const exui_feature*) const;
    std::wstring parameter_choice(const exui_feature*,unsigned) const;
    std::vector<int> navigation_ids(bool root = false) const;
    std::vector<int> column_controls(unsigned column) const;
    void open_section(unsigned section, bool focus = true);
    void focus_navigation(bool root = false);
    void focus_column(unsigned column);
    void focus_control(int id,float inset=6.f);
    HWND focused_control_before_resize();
    void reveal_focus_after_resize(HWND focused);
    float content_x() const noexcept { return sidebar_+padding_; }
    float content_width() const noexcept { return std::max(1.f,width_-sidebar_-2.f*padding_); }
    std::wstring page_subtitle(UiPage page) const;
    std::wstring connection_text() const;
    bool console_theme_applied() const noexcept;
    std::uint32_t applied_theme_value(unsigned field,std::uint32_t fallback) const noexcept;
    unsigned animation_ms_{140};
    std::wstring theme_status(bool concise = false) const;
    std::wstring control_text(int id) const;
    HWND control(int id) const;
    Control* control_info(int id);
    bool initialize();
    bool create_formats();
    bool ensure_target();
    void discard_target() noexcept;
    void clear_icon_cache() noexcept;
    void create_controls();
    void add_control(int id, UiPage page, ControlKind kind,
                     const wchar_t* class_name = L"BUTTON", DWORD extra_style = 0);
    void refresh_snapshot(bool initial = false);
    void sync_controls(const UiState& previous, bool initial);
    void apply_theme(bool refresh_fonts = false);
    void update_fonts();
    void layout();
    void position(int id, Box box, bool enabled = true);
    void notify_webview(bool close = false);
    void select_page(UiPage page, bool focus_navigation = false);
    void dispatch(UiAction action, const std::wstring& argument = L"");
    void on_command(int id, int event);
    void choose_file(UiAction action, const wchar_t* en, const wchar_t* ru,
                     const std::vector<platform::FileFilter>& filters);
    void message(const std::wstring& text, bool error = false);
    std::wstring edit_text(int id) const;
    std::wstring selected_file() const;
    std::wstring selected_module() const;
    void refresh_page();
    void begin_animation();
    void animate();
    float max_scroll() const noexcept { return std::max(0.f,content_height_-viewport_height_); }
    Box scroll_track() const noexcept;
    Box scroll_thumb() const noexcept;
    void finish_scroll_drag() noexcept;
    void set_scroll(float position);
    void paint();
    void draw_sidebar();
    void draw_header();
    void draw_footer();
    void draw_scrollbar();
    void draw_page();
    void draw_dashboard();
    void draw_connections();
    void draw_meapi();
    void draw_ipmi();
    void draw_updates();
    void draw_pairing();
    void draw_boot();
    void draw_files();
    void draw_diagnostics();
    void draw_modules();
    void draw_notifications();
    void draw_settings();
    void draw_theme_editor();
    void draw_generic();
    void draw_zephyr();
    void draw_toast();
    void text(std::wstring_view value, Box box, unsigned format = 1,
              D2D1_COLOR_F ink = color(0), bool wrap = false,
              DWRITE_TEXT_ALIGNMENT alignment = DWRITE_TEXT_ALIGNMENT_LEADING);
    void rectangle(Box box, D2D1_COLOR_F fill, float radius = 0.f);
    void outline(Box box, D2D1_COLOR_F stroke, float radius = 0.f, float weight = 1.f);
    void line(float x1, float y1, float x2, float y2, D2D1_COLOR_F ink, float weight = 1.f);
    void brand(Box box, D2D1_COLOR_F ink);
    void icon(unsigned index, Box box, D2D1_COLOR_F ink);
    void draw_asset(assets::Icon icon, Box box, D2D1_COLOR_F ink);
    void section_rule(Box box, D2D1_COLOR_F fill);
    void empty_state(Box box, std::wstring_view title, std::wstring_view description,
                     unsigned symbol = 0);
    void metric_row(Box box, std::wstring_view label, std::wstring_view value,
                std::wstring_view note, unsigned symbol, D2D1_COLOR_F fill);
    void graph(Box box, const std::vector<double>& samples, std::wstring_view title,
               std::wstring_view unit, D2D1_COLOR_F accent);
    bool draw_button(const DRAWITEMSTRUCT& item);
    void update_window_icons();
    void setup_list(int id, const std::vector<std::wstring>& headings);
    void add_list_row(int id, const std::vector<std::wstring>& values, LPARAM data);
    void fill_list(int id, const UiState& previous);
    void add_tray();
    void remove_tray() noexcept;
    void tray_menu();
    void tray_balloon(const UiRecord& record);
    void show_window();
    void close_window();
    bool pre_translate(const MSG& message);
    LRESULT handle(UINT message, WPARAM wparam, LPARAM lparam);
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK child_procedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
};

UiHost::~UiHost() {
    if(window_ && IsWindow(window_)) {
        try { notify_webview(true); } catch(...) { }
        DestroyWindow(window_);
    }
    remove_tray();
    discard_target();
    for (auto*& item : formats_) release(item);
    release(round_stroke_);
    release(write_);
    release(accessibility_);
    vectors_.Reset();
    release(factory_);
    if (font_) DeleteObject(font_);
    if (xinput_) FreeLibrary(xinput_);
    if (semibold_font_) DeleteObject(semibold_font_);
    if (surface_brush_) DeleteObject(surface_brush_);
    if (sidebar_brush_) DeleteObject(sidebar_brush_);
    if (icon_) DestroyIcon(icon_);
    if (small_icon_) DestroyIcon(small_icon_);
}

std::wstring UiHost::page_name(UiPage page) const {
    static constexpr const wchar_t* en[] = {
        L"Dashboard", L"Connections", L"MEAPI", L"IPMI", L"Updates", L"Pairing",
        L"Boot profiles", L"Files", L"Diagnostics", L"Modules", L"Notifications", L"Settings",
        L"Function", L"Theme Editor", L"Zephyr"
    };
    static constexpr const wchar_t* ru[] = {
        L"Обзор", L"Подключения", L"MEAPI", L"IPMI", L"Обновления", L"Сопряжение",
        L"Профили загрузки", L"Файлы", L"Диагностика", L"Модули", L"Уведомления", L"Настройки",
        L"Функция", L"Редактор темы", L"Zephyr"
    };
    unsigned index = static_cast<unsigned>(page);
    if (index >= kPageCount) return L"Exoboot Companion";
    return state_.language == UiLanguage::Russian ? ru[index] : en[index];
}

std::wstring UiHost::route_name(const exui_route* route) const {
    if(!route)return {};
    return utf16(state_.language==UiLanguage::Russian?route->label_ru:route->label_en);
}

std::wstring UiHost::route_short_description(const exui_route* route) const {
    if(!route)return {};
    if(const auto* copy=ExvPresentation(route->id,route->legacy_page))
        return utf16(state_.language==UiLanguage::Russian?copy->short_ru:copy->short_en);
    if(route->feature_id)if(const auto* feature=exui_find_feature(&registry_,route->feature_id))return parameter_description(feature);
    return page_subtitle(page_for_view(route->renderer_view));
}

std::wstring UiHost::route_details(const exui_route* route) const {
    if(!route)return {};
    if(const auto* copy=ExvPresentation(route->id,route->legacy_page))
        return utf16(state_.language==UiLanguage::Russian?copy->details_ru:copy->details_en);
    if(route->feature_id)if(const auto* feature=exui_find_feature(&registry_,route->feature_id)){
        auto result=parameter_description(feature);
        if(feature->type==EXUI_INT||feature->type==EXUI_RGB)result+=tr(L" Range: ",L" Диапазон: ")+
            std::to_wstring(feature->validation.minimum)+L"–"+std::to_wstring(feature->validation.maximum)+L".";
        if(feature->write_permissions&EXUI_PERM_LOCAL)result+=tr(L" Changes require local console confirmation.",L" Изменение требует подтверждения на консоли.");
        return result;
    }
    return route_short_description(route)+tr(L" Open the controls to inspect availability. Selection alone sends no console command.",
        L" Откройте элементы управления для проверки доступности. Выбор строки не отправляет команду консоли.");
}

std::wstring UiHost::control_description(int id) const {
    switch(id){
    case kUsbRefresh:return tr(L"Find supported USB devices",L"Найти поддерживаемые USB-устройства");
    case kUsbConnect:return tr(L"Open the selected session",L"Открыть выбранный сеанс");
    case kDisconnect:return tr(L"Release this connection",L"Закрыть это соединение");
    case kGatewayConnect:case kIpmiConnect:return tr(L"Use the existing IPMI gateway",L"Через штатный шлюз IPMI");
    case kIpmiOpen:return tr(L"Inside Companion",L"Внутри Companion");
    case kUpdateChoose:return tr(L"Select an archive on this PC",L"Архив на этом компьютере");
    case kUpdateCheck:return tr(L"Integrity and compatibility",L"Целостность и совместимость");
    case kUpdateInstall:return tr(L"Explicitly install the checked archive",L"Установить проверенный архив");
    case kKeyImport:return tr(L"Choose an existing owner key",L"Выбрать имеющийся ключ владельца");
    case kKeyClear:return tr(L"Remove this PC's stored key",L"Удалить ключ с этого ПК");
    case kDiagExport:return tr(L"Save the available report",L"Сохранить доступный отчёт");
    case kParameterApply:case kThemeValueApply:case kThemeAccentApply:case kThemePresetApply:return tr(L"Use the displayed owner version",L"С учётом показанной версии");
    case kThemeSave:return tr(L"Persist the console preview",L"Сохранить просмотр на консоли");
    case kThemeCancel:return tr(L"Cancel your preview",L"Отменить свой просмотр");
    case kThemeRestore:return tr(L"Restore the previous saved theme",L"Вернуть предыдущую сохранённую тему");
    default:return {};
    }
}

std::wstring UiHost::section_name(unsigned section) const {
    return section<root_routes_.size()?route_name(root_routes_[section]):std::wstring{};
}

assets::Icon UiHost::navigation_icon(int id) const {
    const exui_route* route=nullptr;
    if(root_control(id))route=root_routes_[static_cast<unsigned>(id-kSectionBase)];
    else if(id>=kNavBase&&id<kNavBase+static_cast<int>(middle_count_))route=middle_routes_[static_cast<unsigned>(id-kNavBase)];
    return route?assets::MenuIcon(route->icon):assets::Icon::Brand;
}

int UiHost::quick_id() const noexcept {
    const auto* root=nav_section_<root_routes_.size()?root_routes_[nav_section_]:nullptr;
    if(!root)return 0;
    if(std::strcmp(root->id,"exoboot/connections")==0)return kGuestMode;
    if(std::strcmp(root->id,"exoboot/settings")==0)return kThemeSync;
    return 0;
}

bool UiHost::home_workspace() const noexcept {
    const auto* current=exui_current(&router_,&registry_);
    // Hardware and A/B slots reuse Dashboard but keep their own hierarchy.
    return current&&std::strcmp(current->id,"exoboot/home")==0;
}

void UiHost::sync_navigation(){
    const auto* current=exui_current(&router_,&registry_);
    if(!current)return;
    root_routes_={};std::size_t roots=0;
    exui_children(&registry_,current->context,0,root_routes_.data(),root_routes_.size(),&roots);
    nav_section_=0;
    const auto* ancestor=current;
    for(unsigned guard=0;ancestor&&guard<registry_.route_count;++guard){
        auto found=std::find(root_routes_.begin(),root_routes_.end(),ancestor);
        if(found!=root_routes_.end()){nav_section_=static_cast<unsigned>(found-root_routes_.begin());break;}
        ancestor=exui_find_route(&registry_,ancestor->parent);
    }
    hierarchy_=exui_hierarchy(&router_,&registry_);
    middle_routes_={};middle_count_=0;middle_total_=0;
    auto* view=exui_current_view(&router_);
    if(hierarchy_&&view){
        // A quick switch occupies one of the five visible middle entries.
        // Slice the shared child ordinal, not a second independently sorted tree.
        const unsigned capacity=quick_id()?4u:5u;
        std::array<const exui_route*,EXUI_VISIBLE_ITEMS> chunk{};
        exui_children(&registry_,hierarchy_->id,0,chunk.data(),chunk.size(),&middle_total_);
        if(view->selected_child==EXUI_NONE||view->selected_child>=middle_total_)view->selected_child=0;
        const auto selected=view->selected_child;
        middle_start_=static_cast<std::size_t>(selected/capacity)*capacity;
        for(unsigned i=0;i<capacity;++i){
            const auto index=middle_start_+i;
            const auto count=exui_children(&registry_,hierarchy_->id,index/EXUI_VISIBLE_ITEMS,chunk.data(),chunk.size(),&middle_total_);
            if(index>=middle_total_||index%EXUI_VISIBLE_ITEMS>=count)break;
            middle_routes_[middle_count_++]=chunk[index%EXUI_VISIBLE_ITEMS];
        }
    }
    page_=page_for_view(current->renderer_view);
    if(current->renderer_view==EXUI_VIEW_SETTINGS&&(current->flags&EXUI_ROUTE_FOLDER))page_=UiPage::Generic;
    for(const auto& c:controls_){
        if(c.kind!=ControlKind::Nav)continue;
        auto name=control_text(c.id);
        const auto* route=root_control(c.id)?root_routes_[static_cast<unsigned>(c.id-kSectionBase)]:
            c.id>=kNavBase&&c.id<kNavBase+static_cast<int>(middle_count_)?middle_routes_[static_cast<unsigned>(c.id-kNavBase)]:nullptr;
        if(route==current||(root_control(c.id)&&c.id==kSectionBase+static_cast<int>(nav_section_)))name+=tr(L" — selected",L" — открыт");
        SetWindowTextW(c.hwnd,name.c_str());
        if(accessibility_&&route){auto description=route_short_description(route);accessibility_->SetHwndPropStr(c.hwnd,OBJID_CLIENT,CHILDID_SELF,PROPID_ACC_DESCRIPTION,description.c_str());}
    }
}

void UiHost::select_preview(int id) {
    if(selecting_)return;
    if(shade_open_){
        if(id>=kShadeBase&&id<kShadeBase+4&&shade_section_!=static_cast<unsigned>(id-kShadeBase)){
            shade_section_=static_cast<unsigned>(id-kShadeBase);
            for(int item=kShadeBase;item<kShadeBase+4;++item)InvalidateRect(control(item),nullptr,FALSE);
            InvalidateRect(window_,nullptr,FALSE);
        }
        return;
    }
    selecting_=true;
    struct Guard{bool& value;~Guard(){value=false;}} guard{selecting_};
    if(root_control(id)){
        const auto index=static_cast<unsigned>(id-kSectionBase);
        if(index!=nav_section_)open_section(index,false);
        return;
    }
    if(id<kNavBase||id>=kNavBase+static_cast<int>(middle_count_))return;
    const auto* route=middle_routes_[static_cast<unsigned>(id-kNavBase)];
    if(inspecting_&&preview_route_==route)return;
    finish_control_edit(false);
    finish_scroll_drag();
    if(!inspecting_)preview_saved_scroll_=scroll_;
    preview_route_=route;inspecting_=true;scroll_=0.f;
    if(auto* view=exui_current_view(&router_))view->selected_child=static_cast<uint16_t>(middle_start_+static_cast<unsigned>(id-kNavBase));
    layout();
    for(int item:navigation_ids()){
        auto name=control_text(item);if(item==id)name+=tr(L" — selected",L" — выбран");SetWindowTextW(control(item),name.c_str());
        InvalidateRect(control(item),nullptr,FALSE);
    }
    InvalidateRect(window_,nullptr,FALSE);
}

Box UiHost::shade_bounds() const noexcept {
    return {rail_+1.f,kStatusHeight,std::max(1.f,width_-rail_-1.f),std::max(220.f,std::min(440.f,height_-kStatusHeight-12.f))};
}

void UiHost::toggle_shade(bool open) {
    if(open==shade_open_)return;
    finish_scroll_drag();
    if(open){finish_control_edit(false);shade_previous_focus_=GetFocus();}
    shade_open_=open;layout();InvalidateRect(window_,nullptr,FALSE);
    if(open)SetFocus(control(kShadeBase+static_cast<int>(shade_section_)));
    else if(shade_previous_focus_&&IsWindow(shade_previous_focus_)&&IsWindowVisible(shade_previous_focus_)&&IsWindowEnabled(shade_previous_focus_))SetFocus(shade_previous_focus_);
    else focus_navigation(true);
}

void UiHost::restore_route(bool focus_middle){
    finish_control_edit(false);
    finish_scroll_drag();
    inspecting_=false;preview_route_=nullptr;
    const auto* current=exui_current(&router_,&registry_);
    if(!current)return;
    sync_navigation();
    sync_editors();
    auto* view=exui_current_view(&router_);
    scroll_=view?static_cast<float>(view->scroll_y):0.f;
    page_fade_=reduce_motion_?1.f:0.f;
    layout();
    if(focus_middle)focus_column((current->flags&EXUI_ROUTE_FOLDER)&&middle_count_?1u:2u);
    begin_animation();InvalidateRect(window_,nullptr,FALSE);
    if(const auto* feature=current_feature();feature&&parameter_route_!=feature->id)read_parameter();
}

void UiHost::open_route(const char* id,bool focus_middle){
    if(id&&(!std::strcmp(id,"exoboot/system/zephyr")||!std::strncmp(id,"zephyr",6))){toggle_shade(true);return;}
    if(inspecting_){scroll_=preview_saved_scroll_;inspecting_=false;preview_route_=nullptr;}
    if(!inspecting_)if(auto* view=exui_current_view(&router_))view->scroll_y=static_cast<int32_t>(scroll_);
    const auto result=exui_open(&router_,&registry_,id);
    if(result!=EXUI_OK){local_error_=utf16(exui_result_text(result));InvalidateRect(window_,nullptr,FALSE);return;}
    restore_route(focus_middle);
}

std::vector<int> UiHost::navigation_ids(bool root) const {
    std::vector<int> ids;ids.reserve(5);
    if(root){for(unsigned i=0;i<root_routes_.size();++i)if(root_routes_[i])ids.push_back(kSectionBase+static_cast<int>(i));}
    else if(!home_workspace())for(unsigned i=0;i<middle_count_;++i)ids.push_back(kNavBase+static_cast<int>(i));
    return ids;
}

std::vector<int> UiHost::column_controls(unsigned column) const {
    if(shade_open_){std::vector<int> result;for(int id=kShadeBase;id<=kShadeOpen;++id)if(IsWindowVisible(control(id))&&IsWindowEnabled(control(id)))result.push_back(id);return column==2?result:std::vector<int>{};}
    if (column == 0) return navigation_ids(true);
    if (column == 1) {
        if(home_workspace())return {};
        auto ids = navigation_ids();
        const int quick=quick_id();
        if (quick && IsWindowEnabled(control(quick))) ids.push_back(quick);
        return ids;
    }
    if(inspecting_)return {kInspectorOpen};
    std::vector<const Control*> candidates;
    for (const auto& c : controls_)
        if (c.page == page_ && c.kind != ControlKind::Nav && !quick_control(c.id) && c.placed && c.available)
            candidates.push_back(&c);
    std::stable_sort(candidates.begin(),candidates.end(),[](const Control* a,const Control* b) {
        return a->box.y == b->box.y ? a->box.x < b->box.x : a->box.y < b->box.y;
    });
    std::vector<int> ids;
    for (const auto* c : candidates) ids.push_back(c->id);
    return ids;
}

void UiHost::focus_control(int id,float inset) {
    const auto* c = control_info(id);
    if (!c || !c->available) return;
    if (c->kind != ControlKind::Nav && c->kind != ControlKind::Chrome && !quick_control(id)) {
        if(c->box.y-scroll_-kContentShift<kContentTop+inset)set_scroll(c->box.y-kLogicalTop-inset);
        else if(c->box.y+c->box.h-scroll_-kContentShift>height_-kFooterHeight-inset)
            set_scroll(c->box.y+c->box.h-kContentShift-height_+kFooterHeight+inset);
    }
    if(IsWindowVisible(c->hwnd)&&IsWindowEnabled(c->hwnd)){
        if(auto* view=exui_current_view(&router_)){
            view->focus_region=root_control(id)?0u:(c->kind==ControlKind::Nav||quick_control(id))?1u:2u;
            if(c->kind==ControlKind::Nav&&!root_control(id))view->selected_child=static_cast<uint16_t>(middle_start_+static_cast<unsigned>(id-kNavBase));
        }
        SetFocus(c->hwnd);
    }
}

HWND UiHost::focused_control_before_resize() {
    const HWND focused=GetFocus();
    const auto* c=focused?control_info(GetDlgCtrlID(focused)):nullptr;
    return c&&c->hwnd==focused&&c->placed&&c->available&&
        IsWindowVisible(focused)&&IsWindowEnabled(focused)?focused:nullptr;
}

void UiHost::reveal_focus_after_resize(HWND focused) {
    if(!focused||!IsWindowVisible(window_)||IsIconic(window_)||GetForegroundWindow()!=window_)return;
    const auto* c=control_info(GetDlgCtrlID(focused));
    if(!c||c->hwnd!=focused||!c->placed||!c->available||!IsWindowEnabled(focused))return;
    // Fixed navigation and shade controls do not belong to the detail scroll.
    // Do not revive a control obscured by another presentation or force focus
    // into a control that cannot fit even after scrolling this work area.
    const float viewport=std::max(0.f,height_-kContentTop-kFooterHeight);
    if(c->kind==ControlKind::Nav||c->kind==ControlKind::Chrome||quick_control(c->id)||shade_control(c->id)||
       shade_open_||(inspecting_&&c->id!=kInspectorOpen)||c->box.h>viewport)return;
    focus_control(c->id,std::min(6.f,(viewport-c->box.h)/2.f));
}

void UiHost::focus_navigation(bool root) {
    if(root){focus_control(kSectionBase+static_cast<int>(nav_section_));return;}
    if(home_workspace()){focus_column(2);return;}
    auto* view=exui_current_view(&router_);
    const auto selected=view&&view->selected_child!=EXUI_NONE?view->selected_child:0u;
    const auto row=selected>=middle_start_?selected-middle_start_:0u;
    if(middle_count_)focus_control(kNavBase+static_cast<int>(std::min<std::size_t>(row,middle_count_-1)));
    else if(const int quick=quick_id())focus_control(quick);
    else focus_column(2);
}

void UiHost::focus_column(unsigned column) {
    if(column<2){
        if(column==1&&(home_workspace()||(!middle_count_&&!quick_id()))){
            const auto controls=column_controls(2);
            if(!controls.empty()){focus_control(controls.front());return;}
            focus_navigation(true);return;
        }
        focus_navigation(column==0);return;
    }
    const auto controls=column_controls(2);
    if(!controls.empty())focus_control(controls.front());
    else{if(auto* view=exui_current_view(&router_))view->focus_region=2;SetFocus(window_);InvalidateRect(window_,nullptr,FALSE);}
}

void UiHost::open_section(unsigned section,bool focus) {
    if(section<root_routes_.size()&&root_routes_[section])open_route(root_routes_[section]->id,focus);
}

void UiHost::finish_control_edit(bool accept) {
    if(!editing_control_)return;
    const int id=editing_control_;editing_control_=0;
    const auto* control_value=control_info(id);if(!control_value)return;
    if(control_value->kind==ControlKind::Combo){
        if(!accept)SendMessageW(control_value->hwnd,CB_SETCURSEL,editing_value_,0);
        SendMessageW(control_value->hwnd,CB_SHOWDROPDOWN,FALSE,0);
        if(accept)on_command(id,CBN_SELCHANGE);
    }else if(control_value->kind==ControlKind::Slider&&!accept){
        const bool previous=syncing_;syncing_=true;
        SendMessageW(control_value->hwnd,TBM_SETPOS,TRUE,editing_value_);
        SetWindowTextW(control(kParameterValue),editing_text_.c_str());
        parameter_dirty_=editing_dirty_;++parameter_draft_edition_;syncing_=previous;
    }
    InvalidateRect(control_value->hwnd,nullptr,FALSE);InvalidateRect(window_,nullptr,FALSE);
}

void UiHost::activate_focused() {
    HWND focused=GetFocus();const auto* c=control_info(GetDlgCtrlID(focused));
    if(!c||c->hwnd!=focused||!c->available||!IsWindowVisible(focused)||!IsWindowEnabled(focused))return;
    if(c->kind==ControlKind::Combo||c->kind==ControlKind::Slider){
        if(editing_control_==c->id){finish_control_edit(true);return;}
        finish_control_edit(false);editing_control_=c->id;
        editing_value_=SendMessageW(focused,c->kind==ControlKind::Combo?CB_GETCURSEL:TBM_GETPOS,0,0);
        editing_dirty_=parameter_dirty_;editing_text_=edit_text(kParameterValue);
        if(c->kind==ControlKind::Combo)SendMessageW(focused,CB_SHOWDROPDOWN,TRUE,0);
        InvalidateRect(window_,nullptr,FALSE);return;
    }
    if(c->kind==ControlKind::Edit||c->kind==ControlKind::List||c->kind==ControlKind::Slider)return;
    SendMessageW(focused,BM_CLICK,0,0);
}

void UiHost::navigate(exui_input_intent intent) {
    if(editing_control_){
        if(intent==EXUI_INPUT_BACK){finish_control_edit(false);return;}
        if(intent==EXUI_INPUT_ACTIVATE){finish_control_edit(true);return;}
    }
    if(shade_open_){
        if(intent==EXUI_INPUT_BACK){toggle_shade(false);return;}
        if(intent==EXUI_INPUT_ACTIVATE){activate_focused();return;}
        if(intent==EXUI_INPUT_RIGHT){SetFocus(control(kShadeOpen));return;}
        if(intent==EXUI_INPUT_LEFT){SetFocus(control(kShadeBase+static_cast<int>(shade_section_)));return;}
        const int step=intent==EXUI_INPUT_UP||intent==EXUI_INPUT_PREV_SECTION?-1:1;
        const auto next=static_cast<unsigned>(std::clamp(static_cast<int>(shade_section_)+step,0,3));
        select_preview(kShadeBase+static_cast<int>(next));
        SetFocus(control(kShadeBase+static_cast<int>(shade_section_)));InvalidateRect(window_,nullptr,FALSE);return;
    }
    if(inspecting_&&intent==EXUI_INPUT_BACK){
        inspecting_=false;preview_route_=nullptr;scroll_=preview_saved_scroll_;layout();focus_navigation(true);InvalidateRect(window_,nullptr,FALSE);return;
    }
    auto* view=exui_current_view(&router_);if(!view)return;
    HWND focused=GetFocus();const auto* c=control_info(GetDlgCtrlID(focused));
    if(c&&c->hwnd!=focused)c=nullptr;
    const unsigned column=c?(root_control(c->id)?0u:(c->kind==ControlKind::Nav||quick_control(c->id))?1u:2u):view->focus_region;
    view->focus_region=static_cast<uint16_t>(column);
    if(intent==EXUI_INPUT_ACTIVATE){activate_focused();return;}
    if(intent==EXUI_INPUT_BACK&&c&&c->kind==ControlKind::Combo&&SendMessageW(focused,CB_GETDROPPEDSTATE,0,0)){
        SendMessageW(focused,CB_SHOWDROPDOWN,FALSE,0);return;
    }
    if(intent==EXUI_INPUT_BACK||intent==EXUI_INPUT_PREV_SECTION||intent==EXUI_INPUT_NEXT_SECTION){
        view->scroll_y=static_cast<int32_t>(scroll_);
        if(exui_navigate(&router_,&registry_,intent)==EXUI_OK)restore_route(true);
        return;
    }
    if(intent==EXUI_INPUT_LEFT||intent==EXUI_INPUT_RIGHT){
        exui_navigate(&router_,&registry_,intent);
        if(home_workspace()&&view->focus_region==1)exui_navigate(&router_,&registry_,intent);
        focus_column(view->focus_region);return;
    }
    if(intent!=EXUI_INPUT_UP&&intent!=EXUI_INPUT_DOWN)return;
    if(column==1){
        if(c&&quick_control(c->id)){
            if(intent==EXUI_INPUT_UP&&middle_total_){view->selected_child=static_cast<uint16_t>(middle_total_-1);sync_navigation();layout();focus_navigation();}
            return;
        }
        if(intent==EXUI_INPUT_DOWN&&middle_total_&&view->selected_child+1u>=middle_total_&&quick_id()&&IsWindowEnabled(control(quick_id()))){
            focus_control(quick_id());return;
        }
        exui_navigate(&router_,&registry_,intent);sync_navigation();layout();focus_navigation();return;
    }
    const auto ids=column_controls(column);
    if(ids.empty()){set_scroll(scroll_+(intent==EXUI_INPUT_DOWN?48.f:-48.f));return;}
    auto found=c?std::find(ids.begin(),ids.end(),c->id):ids.end();
    const auto index=found==ids.end()?0u:static_cast<unsigned>(found-ids.begin());
    const auto next=exui_focus_step(static_cast<unsigned>(ids.size()),index,intent);
    if(next<ids.size())focus_control(ids[next]);
}

void UiHost::poll_gamepad() {
    if(!xinput_read_||GetForegroundWindow()!=window_||!IsWindowVisible(window_)||IsIconic(window_)||!IsWindowEnabled(window_)){
        gamepad_baseline_=false;gamepad_direction_=-1;return;
    }
    XINPUT_STATE input{};bool connected=false;
    if(gamepad_index_<XUSER_MAX_COUNT)connected=xinput_read_(gamepad_index_,&input)==ERROR_SUCCESS;
    if(!connected){
        gamepad_baseline_=false;gamepad_index_=XUSER_MAX_COUNT;
        for(DWORD i=0;i<XUSER_MAX_COUNT;++i)if(xinput_read_(i,&input)==ERROR_SUCCESS){gamepad_index_=i;connected=true;break;}
    }
    if(!connected)return;
    const WORD buttons=input.Gamepad.wButtons;
    int direction=-1;
    if(buttons&XINPUT_GAMEPAD_DPAD_UP)direction=EXUI_INPUT_UP;
    else if(buttons&XINPUT_GAMEPAD_DPAD_DOWN)direction=EXUI_INPUT_DOWN;
    else if(buttons&XINPUT_GAMEPAD_DPAD_LEFT)direction=EXUI_INPUT_LEFT;
    else if(buttons&XINPUT_GAMEPAD_DPAD_RIGHT)direction=EXUI_INPUT_RIGHT;
    else {
        const int x=input.Gamepad.sThumbLX,y=input.Gamepad.sThumbLY;
        const int tx=gamepad_direction_==EXUI_INPUT_LEFT||gamepad_direction_==EXUI_INPUT_RIGHT?11000:16000;
        const int ty=gamepad_direction_==EXUI_INPUT_UP||gamepad_direction_==EXUI_INPUT_DOWN?11000:16000;
        if(std::abs(x)>std::abs(y)&&std::abs(x)>tx)direction=x<0?EXUI_INPUT_LEFT:EXUI_INPUT_RIGHT;
        else if(std::abs(y)>ty)direction=y<0?EXUI_INPUT_DOWN:EXUI_INPUT_UP;
    }
    const auto now=GetTickCount64();
    // Never turn an already held A/B button on activation or hotplug into an action.
    if(!gamepad_baseline_){gamepad_baseline_=true;gamepad_buttons_=buttons;gamepad_direction_=direction;gamepad_repeat_=now+350;return;}
    const WORD pressed=static_cast<WORD>(buttons&~gamepad_buttons_);gamepad_buttons_=buttons;
    if(pressed&XINPUT_GAMEPAD_A)navigate(EXUI_INPUT_ACTIVATE);
    else if(pressed&XINPUT_GAMEPAD_B)navigate(EXUI_INPUT_BACK);
    else if(pressed&XINPUT_GAMEPAD_LEFT_SHOULDER)navigate(EXUI_INPUT_PREV_SECTION);
    else if(pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER)navigate(EXUI_INPUT_NEXT_SECTION);
    if(direction>=0&&(direction!=gamepad_direction_||now>=gamepad_repeat_)){
        HWND focused=GetFocus();const auto* c=control_info(GetDlgCtrlID(focused));
        const bool native=c&&c->hwnd==focused&&c->available&&
            (c->kind==ControlKind::List||editing_control_==c->id);
        if(native&&!shade_open_){
            const WPARAM key=direction==EXUI_INPUT_UP?VK_UP:direction==EXUI_INPUT_DOWN?VK_DOWN:direction==EXUI_INPUT_LEFT?VK_LEFT:VK_RIGHT;
            SendMessageW(focused,WM_KEYDOWN,key,0);SendMessageW(focused,WM_KEYUP,key,0);
        }else navigate(static_cast<exui_input_intent>(direction));
        if(direction!=gamepad_direction_)gamepad_hold_since_=now;
        const auto held=now-gamepad_hold_since_;
        gamepad_repeat_=now+(direction!=gamepad_direction_?350u:held>1600u?60u:held>800u?85u:120u);
    }
    gamepad_direction_=direction;
}

const exui_feature* UiHost::current_feature() const {
    const auto* route=exui_current(&router_,&registry_);
    return route&&route->feature_id?exui_find_feature(&registry_,route->feature_id):nullptr;
}

bool UiHost::theme_current() const {
    return shown_theme_&&state_.platform_theme&&editor_session_==state_.session_epoch&&state_.session_epoch&&
        shown_theme_->epoch==state_.platform_theme->epoch&&shown_theme_->revision==state_.platform_theme->revision;
}
bool UiHost::theme_editable() const {
    return theme_current()&&state_.can_edit_theme&&!state_.busy&&!theme_pending_&&!state_.offline_mode&&
        !state_.guest_mode&&!state_.guest_transition&&state_.connection==UiConnection::Connected&&
        (!shown_theme_->editing_origin||state_.theme_edit_owned);
}
bool UiHost::parameter_current() const {
    const auto* feature=current_feature();
    return feature&&shown_parameter_&&state_.parameter&&shown_parameter_->id==feature->id&&state_.parameter->id==feature->id&&
        shown_parameter_->available&&state_.parameter->available&&state_.session_epoch&&
        shown_parameter_->session_epoch==state_.session_epoch&&state_.parameter->session_epoch==state_.session_epoch&&
        shown_parameter_->epoch==state_.parameter->epoch&&shown_parameter_->revision==state_.parameter->revision;
}
bool UiHost::parameter_editable() const {
    const auto* feature=current_feature();
    return feature&&parameter_current()&&shown_parameter_->writable&&state_.parameter->writable&&
        !(feature->write_permissions&EXUI_PERM_LOCAL)&&feature->type!=EXUI_ACTION&&feature->type!=EXUI_TEXT&&
        !state_.busy&&!parameter_pending_&&!state_.offline_mode&&!state_.guest_mode&&!state_.guest_transition&&
        state_.connection==UiConnection::Connected;
}

std::wstring UiHost::theme_field_label(unsigned field) const {
    static constexpr std::array<const wchar_t*,EXUI_THEME_FIELD_COUNT> en{
        L"Background",L"Navigation",L"Surface",L"Borders",L"Selection",L"Accent",L"Text",L"Secondary text",
        L"Disabled controls",L"Disabled text",L"Deep background",L"Raised surface",L"Medium accent",L"Dark accent",
        L"Font resource",L"Icon resource",L"Surface opacity",L"Text scale (%)",L"Spacing",L"Row height",
        L"Corner radius",L"Focus width",L"Animation time (ms)",L"Reduce motion",L"Wallpaper resource",
        L"Graph line",L"Graph fill",L"Original background",L"Original hue",L"Dark appearance"};
    static constexpr std::array<const wchar_t*,EXUI_THEME_FIELD_COUNT> ru{
        L"Фон",L"Навигация",L"Поверхность",L"Границы",L"Выделение",L"Акцент",L"Текст",L"Вторичный текст",
        L"Недоступные элементы",L"Недоступный текст",L"Глубокий фон",L"Приподнятая поверхность",L"Средний акцент",L"Тёмный акцент",
        L"Ресурс шрифта",L"Ресурс значков",L"Непрозрачность поверхности",L"Масштаб текста (%)",L"Отступы",L"Высота строки",
        L"Скругление",L"Толщина фокуса",L"Время анимации (мс)",L"Уменьшить движение",L"Ресурс обоев",
        L"Линия графика",L"Заливка графика",L"Исходный фон",L"Исходный оттенок",L"Тёмное оформление"};
    return field<en.size()?tr(en[field],ru[field]):L"";
}

std::wstring UiHost::parameter_choice(const exui_feature* feature,unsigned index) const {
    if(!feature||index>=feature->validation.choice_count)return {};
    if(state_.language==UiLanguage::Russian){
        if(!std::strcmp(feature->id,"interface.startup")){
            static constexpr const wchar_t* labels[]{L"Главное меню",L"Все конфигурации",L"Основные записи",L"Дополнительные записи"};
            if(index<std::size(labels))return labels[index];
        }
        if(!std::strcmp(feature->id,"storage.verification")){
            static constexpr const wchar_t* labels[]{L"Выключена",L"Выборочная",L"Полная",L"Полная с хешами"};
            if(index<std::size(labels))return labels[index];
        }
    }
    return feature->validation.choices?utf16(feature->validation.choices[index]):std::to_wstring(index);
}

std::wstring UiHost::parameter_description(const exui_feature* feature) const {
    if(!feature)return {};
    if(state_.language==UiLanguage::Russian){
        static constexpr std::pair<const char*,const wchar_t*> descriptions[]{
            {"boot.default",L"Выбор записи для автоматической загрузки выполняется в исходном меню консоли."},
            {"boot.delay",L"Задержка перед запуском в секундах. Удерживайте VOL− при загрузке, чтобы открыть меню."},
            {"boot.nogc",L"Автоматически применять NoGC, когда он необходим. Сохраняется вместе с параметрами загрузки."},
            {"boot.reboot_payload",L"Обновлять payload перезапуска HOS для поддерживаемых записей загрузки."},
            {"power.hos_shutdown",L"Выключать консоль после пробуждения, вызванного завершением работы HOS."},
            {"display.backlight",L"Подсветка меняется сразу. Для постоянного сохранения используйте штатное сохранение параметров на консоли."},
            {"interface.clock",L"Часовой сдвиг и летнее время настраиваются в исходном диалоге консоли."},
            {"interface.joycon_export",L"Штатный экспорт сопряжения Joy-Con для Linux и Android. Данные сопряжения остаются в локальном интерфейсе консоли."},
            {"interface.save",L"Сохранение nyx.ini выполняется штатным действием на консоли, отдельно от параметров загрузки."},
            {"interface.startup",L"Выберите главное меню или список источников загрузки при запуске."},
            {"interface.boot_density",L"Показывать 8 или 10 записей загрузки на странице."},
            {"storage.verification",L"Режим проверки данных при резервном копировании и восстановлении."},
            {"interface.behavior_save",L"Сохраните начальный экран и режим проверки штатным действием на консоли."},
            {"zephyr.audio.volume",L"Громкость доступна только при работающей Zephyr и зарегистрированном поставщике аудио."},
            {"zephyr.runtime.running",L"Состояние работающей Zephyr определяется ответом владельца; наличие раздела меню не подтверждает запуск ОС."}
        };
        for(const auto& [id,description]:descriptions)if(!std::strcmp(feature->id,id))return description;
    }
    return utf16(state_.language==UiLanguage::Russian?feature->view.description_ru:feature->view.description_en);
}

void UiHost::sync_editors(bool reload) {
    if(reload)finish_control_edit(false);
    const bool old_sync=syncing_;syncing_=true;
    struct Guard {bool& flag;bool previous;~Guard(){flag=previous;}} guard{syncing_,old_sync};
    const bool locale=!editors_populated_||editors_language_!=state_.language;
    const bool session_allowed=!state_.offline_mode&&!state_.guest_mode&&!state_.guest_transition&&
        state_.connection==UiConnection::Connected&&state_.session_epoch!=0;
    const auto set_edit=[&](int id,const std::wstring& value){
        if(edit_text(id)!=value)SetWindowTextW(control(id),value.c_str());
    };
    if(editor_session_!=state_.session_epoch||state_.offline_mode||state_.guest_transition||state_.guest_mode){
        shown_theme_.reset();shown_parameter_.reset();theme_dirty_=theme_pending_=parameter_dirty_=parameter_pending_=false;
        theme_dispatch_session_=parameter_dispatch_session_=0;
        if(editor_session_!=state_.session_epoch)parameter_route_.clear();
        editor_session_=state_.session_epoch;
    }
    if(reload){theme_dirty_=theme_pending_=parameter_dirty_=parameter_pending_=false;shown_theme_.reset();shown_parameter_.reset();
        theme_dispatch_session_=parameter_dispatch_session_=0;}
    // Owner revisions may belong to a different editor. Only a verified own
    // receipt can consume this draft, including a same-value accepted write.
    // Keep that receipt binding after an idle/conflict update; a late success
    // must not erase a newer draft typed in the meantime.
    if(theme_dispatch_session_&&state_.session_epoch==theme_dispatch_session_&&state_.theme_write_receipt>theme_dispatch_receipt_){
        if(theme_draft_edition_==theme_sent_edition_)theme_dirty_=false;
        theme_pending_=false;theme_dispatch_session_=0;
    }
    if(theme_pending_&&!state_.busy&&state_.revision>theme_dispatch_revision_)theme_pending_=false;
    if(!session_allowed){shown_theme_.reset();shown_parameter_.reset();}
    else if(!theme_dirty_&&!theme_pending_)shown_theme_=state_.platform_theme;
    const auto mask=shown_theme_?shown_theme_->supported_fields:0;
    if(locale||mask!=theme_fields_mask_){
        SendMessageW(control(kThemeField),CB_RESETCONTENT,0,0);
        for(unsigned field=0;field<EXUI_THEME_FIELD_COUNT;++field){
            auto label=theme_field_label(field);
            if(!(mask&(UINT64_C(1)<<field)))label+=tr(L" · unavailable",L" · недоступно");
            SendMessageW(control(kThemeField),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
        }
        SendMessageW(control(kThemeField),CB_SETCURSEL,theme_field_,0);theme_fields_mask_=mask;
    }
    if(locale){
        SendMessageW(control(kThemePreset),CB_RESETCONTENT,0,0);
        SendMessageW(control(kThemePreset),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Exoboot Obsidian"));
        for(auto hue:kOriginalHues){const auto label=tr(L"Original hue ",L"Исходный оттенок ")+std::to_wstring(hue);
            SendMessageW(control(kThemePreset),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));}
        SendMessageW(control(kThemePreset),CB_SETCURSEL,theme_preset_,0);
    }
    if(!theme_dirty_&&!theme_pending_){
        set_edit(kThemeAccent,shown_theme_?rgb_text(shown_theme_->values[EXUI_THEME_ACCENT]):L"");
        const auto value=shown_theme_?(rgb_field(theme_field_)?rgb_text(shown_theme_->values[theme_field_]):std::to_wstring(shown_theme_->values[theme_field_])):L"";
        set_edit(kThemeValue,value);
    }
    const auto* feature=current_feature();
    if(!feature){
        // Root hover may change presentation; it must not consume a draft.
        if(!parameter_dirty_&&!parameter_pending_){shown_parameter_.reset();parameter_route_.clear();parameter_dispatch_session_=0;}
    }
    else {
        const bool changed=!shown_parameter_||shown_parameter_->id!=feature->id;
        if(changed){parameter_dirty_=parameter_pending_=false;shown_parameter_.reset();parameter_dispatch_session_=0;}
        const bool received=state_.parameter&&state_.parameter->id==feature->id&&state_.parameter->session_epoch==state_.session_epoch&&
            (session_allowed||!state_.parameter->available);
        if(parameter_dispatch_session_&&state_.session_epoch==parameter_dispatch_session_&&state_.parameter_write_receipt>parameter_dispatch_receipt_){
            if(parameter_draft_edition_==parameter_sent_edition_)parameter_dirty_=false;
            parameter_pending_=false;parameter_dispatch_session_=0;
        }
        if(parameter_pending_&&!state_.busy&&state_.revision>parameter_dispatch_revision_)parameter_pending_=false;
        if(received&&!parameter_dirty_&&!parameter_pending_)shown_parameter_=state_.parameter;
        if(locale||changed){
            SendMessageW(control(kParameterChoice),CB_RESETCONTENT,0,0);
            for(unsigned i=0;i<feature->validation.choice_count;++i){const auto label=parameter_choice(feature,i);
                SendMessageW(control(kParameterChoice),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));}
            if(feature->validation.minimum>=LONG_MIN&&feature->validation.maximum<=LONG_MAX){
                SendMessageW(control(kParameterSlider),TBM_SETRANGEMIN,FALSE,static_cast<LPARAM>(feature->validation.minimum));
                SendMessageW(control(kParameterSlider),TBM_SETRANGEMAX,TRUE,static_cast<LPARAM>(feature->validation.maximum));
            }
        }
        if(!parameter_dirty_&&!parameter_pending_){
            const bool value=shown_parameter_&&shown_parameter_->available;
            set_edit(kParameterValue,value?std::to_wstring(shown_parameter_->number):L"");
            SendMessageW(control(kParameterToggle),BM_SETCHECK,value&&shown_parameter_->number?BST_CHECKED:BST_UNCHECKED,0);
            if(editing_control_!=kParameterChoice)
                SendMessageW(control(kParameterChoice),CB_SETCURSEL,value?static_cast<WPARAM>(shown_parameter_->number):static_cast<WPARAM>(-1),0);
            if(value&&editing_control_!=kParameterSlider)
                SendMessageW(control(kParameterSlider),TBM_SETPOS,TRUE,static_cast<LPARAM>(shown_parameter_->number));
        }
    }
    editors_language_=state_.language;editors_populated_=true;
}

void UiHost::read_parameter() {
    finish_control_edit(false);
    const auto* feature=current_feature();if(!feature)return;
    parameter_route_=feature->id;parameter_dirty_=parameter_pending_=false;shown_parameter_.reset();
    parameter_dispatch_session_=0;
    dispatch(UiAction::ReadParameter,utf16(feature->id));
}

void UiHost::submit_parameter() {
    const auto* feature=current_feature();if(!feature||!parameter_editable())return;
    exui_value value{};value.type=feature->type;
    if(feature->type==EXUI_BOOL)value.number=SendMessageW(control(kParameterToggle),BM_GETCHECK,0,0)==BST_CHECKED?1:0;
    else if(feature->type==EXUI_ENUM)value.number=SendMessageW(control(kParameterChoice),CB_GETCURSEL,0,0);
    else {
        auto input=edit_text(kParameterValue);bool negative=!input.empty()&&input.front()==L'-';
        if(negative)input.erase(input.begin());const auto magnitude=unsigned_text(input);
        if(!magnitude||*magnitude>static_cast<std::uint64_t>(INT64_MAX)){
            message(tr(L"Enter an integer within the displayed range.",L"Введите целое число в указанном диапазоне."),true);return;
        }
        value.number=negative?-static_cast<std::int64_t>(*magnitude):static_cast<std::int64_t>(*magnitude);
    }
    if(exui_validate(feature,&value)!=EXUI_OK){message(tr(L"This value is outside the console parameter's range.",L"Значение не соответствует диапазону параметра консоли."),true);return;}
    const auto argument=owner_argument(shown_parameter_->epoch,shown_parameter_->revision,utf16(feature->id)+L"="+std::to_wstring(value.number));
    parameter_dispatch_revision_=state_.revision;parameter_dispatch_receipt_=state_.parameter_write_receipt;
    parameter_dispatch_session_=state_.session_epoch;parameter_sent_edition_=parameter_draft_edition_;
    parameter_pending_=true;dispatch(UiAction::SetParameter,argument);layout();
}

void UiHost::submit_theme(UiAction action,const std::wstring& payload) {
    if(!theme_editable())return;
    if((action==UiAction::SaveConsoleTheme||action==UiAction::CancelConsoleTheme)&&!state_.theme_edit_owned)return;
    if(action==UiAction::SaveConsoleTheme&&theme_dirty_)return;
    const auto argument=owner_argument(shown_theme_->epoch,shown_theme_->revision,payload);
    theme_dispatch_revision_=state_.revision;theme_dispatch_receipt_=state_.theme_write_receipt;
    theme_dispatch_session_=state_.session_epoch;theme_sent_edition_=theme_draft_edition_;
    theme_pending_=true;dispatch(action,argument);layout();
}

std::wstring UiHost::page_subtitle(UiPage page) const {
    switch (page) {
    case UiPage::Dashboard: return tr(L"Your console, at a glance.", L"Всё важное о вашей консоли.");
    case UiPage::Connections: return tr(L"A clear path from your computer to your console.", L"Простое подключение компьютера к консоли.");
    case UiPage::Meapi: return tr(L"Read the information your firmware actually provides.", L"Информация, которую предоставляет ваша прошивка.");
    case UiPage::Ipmi: return tr(L"Your local IPMI gateway, right here.", L"Локальная панель IPMI прямо в приложении.");
    case UiPage::Updates: return tr(L"Check the package before changing anything.", L"Проверим пакет до внесения изменений.");
    case UiPage::Pairing: return tr(L"Keep access to your console under your control.", L"Доступ к консоли остаётся под вашим контролем.");
    case UiPage::Boot: return tr(L"Choose from profiles supported by your firmware.", L"Профили, которые поддерживает ваша прошивка.");
    case UiPage::Files: return tr(L"Your SD card through the console's supported interface.", L"SD-карта через поддерживаемый интерфейс консоли.");
    case UiPage::Diagnostics: return tr(L"Real measurements and a useful operation log.", L"Реальные измерения и понятный журнал операций.");
    case UiPage::Modules: return tr(L"Manage components supported by your firmware.", L"Компоненты, которые поддерживает ваша прошивка.");
    case UiPage::Notifications: return tr(L"A history of what happened and what needs attention.", L"История операций и важных событий.");
    case UiPage::Settings: return tr(L"Make Companion feel like home.", L"Настройте Companion под себя.");
    case UiPage::ThemeEditor:return tr(L"One console theme. Preview first, then save.",L"Единая тема консоли. Сначала предпросмотр, затем сохранение.");
    case UiPage::Generic:return current_feature()?tr(L"The console owns this setting.",L"Значением управляет сама консоль."):
        tr(L"Choose an item in the middle column.",L"Выберите пункт в средней колонке.");
    case UiPage::Zephyr:return tr(L"Availability comes from the running system.",L"Доступность определяется работающей системой.");
    default: return {};
    }
}

std::wstring UiHost::connection_text() const {
    if (state_.offline_mode) return tr(L"Offline mode", L"Офлайн-режим");
    if (state_.guest_transition) return tr(L"Changing access mode",L"Смена режима доступа");
    switch (state_.connection) {
    case UiConnection::Discovering: return tr(L"Searching", L"Поиск");
    case UiConnection::Connecting: return tr(L"Connecting", L"Подключение");
    case UiConnection::Connected: return state_.guest_mode?tr(L"Connected · guest",L"Подключено · гость"):tr(L"Connected", L"Подключено");
    case UiConnection::Error: return tr(L"Needs attention", L"Нужно внимание");
    default: return tr(L"Not connected", L"Не подключено");
    }
}

bool UiHost::console_theme_applied() const noexcept {
    if (high_contrast_ || state_.offline_mode || state_.guest_transition || !state_.sync_console_theme ||
        state_.theme_sync != UiThemeSync::Synced || state_.connection != UiConnection::Connected ||
        !state_.console_palette || !state_.session_epoch ||
        state_.console_palette->session_epoch != state_.session_epoch) return false;
    const auto& p=*state_.console_palette;
    const std::array<std::uint32_t,14> values{p.base,p.chrome,p.surface,p.border,p.active,p.accent,
        p.text,p.muted,p.disabled,p.disabled_text,p.deep,p.raised,p.accent_mid,p.accent_dark};
    return std::all_of(values.begin(),values.end(),[](auto rgb){return rgb<=0xFFFFFFu;});
}

std::uint32_t UiHost::applied_theme_value(unsigned field,std::uint32_t fallback) const noexcept {
    if(!console_theme_applied()||!state_.platform_theme||field>=EXUI_THEME_FIELD_COUNT||
       state_.platform_theme->revision!=state_.console_palette->revision||
       !(state_.platform_theme->supported_fields&(UINT64_C(1)<<field)))return fallback;
    const auto value=state_.platform_theme->values[field];
    return exui_theme_validate(field,value)==EXUI_OK?value:fallback;
}

std::wstring UiHost::theme_status(bool concise) const {
    if (high_contrast_) return tr(L"Windows high contrast",L"Контрастность Windows");
    if (console_theme_applied()) {
        if (concise) return tr(L"Console theme synced",L"Тема синхронизирована");
        const auto& name=state_.console_palette->name;
        return std::wstring(tr(L"Synchronized with the console",L"Синхронизировано с консолью"))+
            (name.empty()?L"":L" — "+name);
    }
    if (!state_.sync_console_theme || state_.theme_sync==UiThemeSync::Disabled)
        return concise?tr(L"Local theme",L"Локальная тема"):tr(L"Theme synchronization is off",L"Синхронизация темы выключена");
    switch (state_.theme_sync) {
    case UiThemeSync::Disconnected:return concise?tr(L"Theme: not connected",L"Тема: нет подключения"):tr(L"Waiting for a connection",L"Ожидание подключения");
    case UiThemeSync::Unsupported:return concise?tr(L"Theme not provided",L"Тема не передаётся"):tr(L"The console does not provide its theme",L"Консоль не передаёт свою тему");
    case UiThemeSync::Pending:return tr(L"Receiving console theme…",L"Получение темы консоли…");
    case UiThemeSync::Synced:return tr(L"Theme snapshot not confirmed",L"Тема не подтверждена");
    case UiThemeSync::Error:return tr(L"Console theme unavailable",L"Тема консоли недоступна");
    default:return tr(L"Local theme",L"Локальная тема");
    }
}

HWND UiHost::control(int id) const {
    auto it = std::find_if(controls_.begin(), controls_.end(),
                           [id](const Control& c) { return c.id == id; });
    return it == controls_.end() ? nullptr : it->hwnd;
}

Control* UiHost::control_info(int id) {
    auto it = std::find_if(controls_.begin(), controls_.end(),
                           [id](const Control& c) { return c.id == id; });
    return it == controls_.end() ? nullptr : &*it;
}

bool UiHost::initialize() {
    exui_registry_init(&registry_);exui_router_init(&router_);
    if(exui_register_platform(&registry_)!=EXUI_OK||exui_register_setup(&registry_)!=EXUI_OK||
       exui_open(&router_,&registry_,"exoboot/home")!=EXUI_OK)return false;
    if (callbacks_.snapshot) {
        try { state_ = callbacks_.snapshot(); }
        catch (...) { local_error_ = tr(L"Cannot read application state.", L"Не удалось получить состояние приложения."); }
    }
    INITCOMMONCONTROLSEX common{sizeof(common), ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&common);
    QueryPerformanceFrequency(&frequency_);
    QueryPerformanceCounter(&last_frame_);
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory_))) return false;
    if (FAILED(vectors_.Initialize(factory_))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                  reinterpret_cast<IUnknown**>(&write_)))) return false;
    // Native controls already provide keyboard/UIA support. Dynamic annotation
    // also gives input fields a localized accessible name when their visual
    // label is rendered in DirectWrite rather than a STATIC child window.
    CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER,
        IID_IAccPropServices, reinterpret_cast<void**>(&accessibility_));
    D2D1_STROKE_STYLE_PROPERTIES stroke = D2D1::StrokeStyleProperties();
    stroke.startCap = stroke.endCap = stroke.dashCap = D2D1_CAP_STYLE_ROUND;
    stroke.lineJoin = D2D1_LINE_JOIN_ROUND;
    if (FAILED(factory_->CreateStrokeStyle(stroke, nullptr, 0, &round_stroke_))) return false;
    if (!create_formats()) return false;
    application_version_=loaded_application_version();
    icon_ = load_brand_icon(instance_,GetSystemMetrics(SM_CXICON));
    small_icon_ = load_brand_icon(instance_,GetSystemMetrics(SM_CXSMICON));
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = procedure;
    wc.hInstance = instance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = icon_;wc.hIconSm = small_icon_;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
    window_ = CreateWindowExW(WS_EX_CONTROLPARENT, kWindowClass, L"Exoboot Companion",
        WS_POPUP | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1180, 800, nullptr, nullptr, instance_, this);
    if (!window_) return false;
    dpi_ = static_cast<float>(GetDpiForWindow(window_));
    if (dpi_ < 48.f) dpi_ = 96.f;
    scale_ = dpi_ / 96.f;
    update_window_icons();
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int work_width = static_cast<int>(work.right-work.left);
    const int work_height = static_cast<int>(work.bottom-work.top);
    const int desired_w = std::min(static_cast<int>(1180.f*scale_), work_width);
    const int desired_h = std::min(static_cast<int>(800.f*scale_), work_height);
    SetWindowPos(window_, nullptr,
        static_cast<int>(work.left) + std::max(0, (work_width-desired_w)/2),
        static_cast<int>(work.top) + std::max(0, (work_height-desired_h)/2),
        desired_w, desired_h, SWP_NOZORDER | SWP_NOACTIVATE);
    create_controls();
    if(controls_failed_)return false;
    sync_navigation();
    apply_theme(true);
    sync_controls(UiState{}, true);
    layout();
    taskbar_created_ = RegisterWindowMessageW(L"TaskbarCreated");
    add_tray();
    SetTimer(window_, kPollTimer, 250, nullptr);
    xinput_=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!xinput_)xinput_=LoadLibraryExW(L"xinput9_1_0.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(xinput_){const auto entry=GetProcAddress(xinput_,"XInputGetState");
        static_assert(sizeof(entry)==sizeof(xinput_read_));std::memcpy(&xinput_read_,&entry,sizeof(entry));}
    if(xinput_read_)SetTimer(window_,kGamepadTimer,50,nullptr);
    return true;
}

int UiHost::run(int show_command) {
    if (!initialize()) {
        MessageBoxW(nullptr,
            tr(L"Companion could not initialize its native graphics. Check Windows and the display driver.",
               L"Не удалось запустить графический интерфейс Companion. Проверьте Windows и драйвер экрана."),
            L"Exoboot Companion", MB_OK | MB_ICONERROR);
        if (window_) DestroyWindow(window_);
        return 1;
    }
    ShowWindow(window_, show_command == SW_HIDE ? SW_SHOWNORMAL : show_command);
    notify_webview();
    if(state_.busy&&!state_.progress)begin_animation();
    UpdateWindow(window_);
    MSG message{};
    BOOL result;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        if (!pre_translate(message) && !IsDialogMessageW(window_, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (result == -1 && window_) {
        quitting_ = true;
        try { notify_webview(true); } catch (...) { }
        DestroyWindow(window_);
    }
    return result == -1 ? 1 : static_cast<int>(message.wParam);
}

bool UiHost::create_formats() {
    for (auto*& item : formats_) release(item);
    static constexpr float sizes[]{12.f, 14.f, 17.f, 30.f, 28.f, 42.f};
    const wchar_t* locale = state_.language == UiLanguage::Russian ? L"ru-RU" : L"en-US";
    for (unsigned i = 0; i < formats_.size(); ++i) {
        if (FAILED(write_->CreateTextFormat(L"Segoe UI", nullptr,
            i >= 2 ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, sizes[i], locale,
            &formats_[i]))) return false;
        formats_[i]->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        IDWriteInlineObject* ellipsis = nullptr;
        if (SUCCEEDED(write_->CreateEllipsisTrimmingSign(formats_[i], &ellipsis))) {
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            formats_[i]->SetTrimming(&trim, ellipsis);
            release(ellipsis);
        }
    }
    return true;
}

bool UiHost::ensure_target() {
    if (target_ && brush_) return true;
    RECT client{};
    GetClientRect(window_, &client);
    if (client.right <= 0 || client.bottom <= 0) return false;
    auto properties = D2D1::RenderTargetProperties();
    properties.dpiX = properties.dpiY = dpi_;
    HRESULT hr = factory_->CreateHwndRenderTarget(properties,
        D2D1::HwndRenderTargetProperties(window_,
            D2D1::SizeU(static_cast<UINT32>(client.right), static_cast<UINT32>(client.bottom))),
        &target_);
    if (SUCCEEDED(hr)) hr = target_->CreateSolidColorBrush(colors_.text, &brush_);
    if (FAILED(hr)) { discard_target(); return false; }
    target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    return true;
}

void UiHost::discard_target() noexcept {
    clear_icon_cache();
    release(brush_);
    release(target_);
}

void UiHost::clear_icon_cache() noexcept {
    // Factory paths survive device loss; release target-dependent resources only.
    release(control_brush_);release(control_target_);
}

void UiHost::add_control(int id, UiPage page, ControlKind kind,
                         const wchar_t* class_name, DWORD extra_style) {
    DWORD style = WS_CHILD | WS_TABSTOP | extra_style;
    DWORD extended = 0;
    // Keep the native push-button role and Invoke provider. Visual styling is
    // supplied through NM_CUSTOMDRAW, not the owner-drawn accessibility role.
    if (kind == ControlKind::Nav || kind == ControlKind::Chrome || kind == ControlKind::Primary ||
        kind == ControlKind::Secondary || kind == ControlKind::Danger) style |= BS_PUSHBUTTON;
    if (kind == ControlKind::Combo) style |= CBS_OWNERDRAWFIXED | CBS_HASSTRINGS;
    HWND hwnd = CreateWindowExW(extended, class_name, L"", style, 0, 0, 0, 0,
        window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
    if (!hwnd) { controls_failed_=true; return; }
    controls_.push_back({hwnd, id, page, kind, {}, false, false, {}, false});
    if (kind == ControlKind::Nav || kind == ControlKind::Chrome || kind == ControlKind::Primary ||
        kind == ControlKind::Secondary || kind == ControlKind::Danger || kind == ControlKind::Combo ||
        kind == ControlKind::Slider || quick_control(id)) {
        SetWindowSubclass(hwnd, child_procedure, 1, reinterpret_cast<DWORD_PTR>(this));
    }
    if (kind == ControlKind::Edit) SendMessageW(hwnd, EM_SETLIMITTEXT, 65535, 0);
    if (kind == ControlKind::Combo) SendMessageW(hwnd,CB_SETITEMHEIGHT,static_cast<WPARAM>(-1),static_cast<LPARAM>(26.f*scale_));
    if (kind == ControlKind::List) {
        ListView_SetExtendedListViewStyle(hwnd, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    }
}

void UiHost::create_controls() {
    controls_.reserve(96);
    for (unsigned i=0; i<kSectionCount; ++i)
        add_control(kSectionBase + static_cast<int>(i), UiPage::Count, ControlKind::Nav);
    for(unsigned i=0;i<EXUI_VISIBLE_ITEMS;++i)
        add_control(kNavBase+static_cast<int>(i),UiPage::Count,ControlKind::Nav);
    add_control(kGuestMode, UiPage::Count, ControlKind::Check, L"BUTTON", BS_AUTOCHECKBOX | BS_MULTILINE);
    add_control(kThemeSync, UiPage::Count, ControlKind::Check, L"BUTTON", BS_AUTOCHECKBOX | BS_MULTILINE);
    add_control(kWindowBack,UiPage::Count,ControlKind::Chrome);
    add_control(kWindowMinimize,UiPage::Count,ControlKind::Chrome);
    add_control(kWindowMaximize,UiPage::Count,ControlKind::Chrome);
    add_control(kWindowClose,UiPage::Count,ControlKind::Chrome);
    for(int id:{kHeaderZephyr,kHeaderWifi,kHeaderBluetooth,kHeaderIpmi,kHeaderStatus})add_control(id,UiPage::Count,ControlKind::Chrome);
    add_control(kInspectorOpen,UiPage::Count,ControlKind::Primary);
    for(int id=kShadeBase;id<=kShadeOpen;++id)add_control(id,UiPage::Count,ControlKind::Secondary);
    add_control(kDashConnect, UiPage::Dashboard, ControlKind::Primary);
    add_control(kDashRefresh, UiPage::Dashboard, ControlKind::Secondary);
    add_control(kDashDiagnostics, UiPage::Dashboard, ControlKind::Secondary);
    add_control(kUsbDevices, UiPage::Connections, ControlKind::Combo, L"COMBOBOX", CBS_DROPDOWNLIST | WS_VSCROLL);
    add_control(kUsbRefresh, UiPage::Connections, ControlKind::Secondary);
    add_control(kUsbConnect, UiPage::Connections, ControlKind::Primary);
    add_control(kDisconnect, UiPage::Connections, ControlKind::Secondary);
    add_control(kWifiAddress, UiPage::Connections, ControlKind::Edit, L"EDIT", ES_AUTOHSCROLL);
    add_control(kWifiConnect, UiPage::Connections, ControlKind::Primary);
    add_control(kGatewayAddress,UiPage::Connections,ControlKind::Edit,L"EDIT",ES_AUTOHSCROLL);
    add_control(kGatewayConnect,UiPage::Connections,ControlKind::Primary);
    add_control(kMeapiCaps, UiPage::Meapi, ControlKind::Primary);
    add_control(kMeapiStorage, UiPage::Meapi, ControlKind::Secondary);
    add_control(kMeapiSlots, UiPage::Meapi, ControlKind::Secondary);
    add_control(kMeapiTelemetry, UiPage::Meapi, ControlKind::Secondary);
    add_control(kMeapiOutput, UiPage::Meapi, ControlKind::Edit, L"EDIT",
        ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL);
    add_control(kIpmiAddress, UiPage::Ipmi, ControlKind::Edit, L"EDIT", ES_AUTOHSCROLL);
    add_control(kIpmiOpen, UiPage::Ipmi, ControlKind::Primary);
    add_control(kIpmiConnect,UiPage::Ipmi,ControlKind::Secondary);
    add_control(kUpdateChoose, UiPage::Updates, ControlKind::Primary);
    add_control(kUpdateCheck, UiPage::Updates, ControlKind::Secondary);
    add_control(kUpdateRisk,UiPage::Updates,ControlKind::Check,L"BUTTON",BS_AUTOCHECKBOX|BS_MULTILINE);
    add_control(kUpdateInstall, UiPage::Updates, ControlKind::Primary);
    add_control(kKeyImport, UiPage::Pairing, ControlKind::Primary);
    add_control(kKeyClear, UiPage::Pairing, ControlKind::Danger);
    add_control(kBootProfiles, UiPage::Boot, ControlKind::Combo, L"COMBOBOX", CBS_DROPDOWNLIST | WS_VSCROLL);
    add_control(kBootRefresh, UiPage::Boot, ControlKind::Secondary);
    add_control(kBootSelect, UiPage::Boot, ControlKind::Primary);
    add_control(kFilePath, UiPage::Files, ControlKind::Edit, L"EDIT", ES_AUTOHSCROLL);
    add_control(kFilesRefresh, UiPage::Files, ControlKind::Secondary);
    add_control(kFileList, UiPage::Files, ControlKind::List, WC_LISTVIEWW,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS);
    add_control(kFileDownload, UiPage::Files, ControlKind::Secondary);
    add_control(kFileUpload, UiPage::Files, ControlKind::Primary);
    add_control(kFileDelete, UiPage::Files, ControlKind::Danger);
    add_control(kDiagRefresh, UiPage::Diagnostics, ControlKind::Secondary);
    add_control(kDiagExport, UiPage::Diagnostics, ControlKind::Primary);
    add_control(kDiagReadings, UiPage::Diagnostics, ControlKind::List, WC_LISTVIEWW,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER);
    add_control(kLogOutput, UiPage::Diagnostics, ControlKind::Edit, L"EDIT",
        ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_HSCROLL);
    add_control(kModuleList, UiPage::Modules, ControlKind::List, WC_LISTVIEWW,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS);
    add_control(kModulesRefresh, UiPage::Modules, ControlKind::Secondary);
    add_control(kModuleInstall, UiPage::Modules, ControlKind::Primary);
    add_control(kModuleRemove, UiPage::Modules, ControlKind::Danger);
    add_control(kNotificationList, UiPage::Notifications, ControlKind::List, WC_LISTVIEWW,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS);
    add_control(kNotificationsClear, UiPage::Notifications, ControlKind::Secondary);
    add_control(kThemeSelect, UiPage::Settings, ControlKind::Combo, L"COMBOBOX", CBS_DROPDOWNLIST | WS_VSCROLL);
    add_control(kLanguageSelect, UiPage::Settings, ControlKind::Combo, L"COMBOBOX", CBS_DROPDOWNLIST | WS_VSCROLL);
    add_control(kAutostart, UiPage::Settings, ControlKind::Check, L"BUTTON", BS_AUTOCHECKBOX | BS_MULTILINE);
    add_control(kReconnect, UiPage::Settings, ControlKind::Check, L"BUTTON", BS_AUTOCHECKBOX | BS_MULTILINE);
    add_control(kMinimizeTray, UiPage::Settings, ControlKind::Check, L"BUTTON", BS_AUTOCHECKBOX | BS_MULTILINE);
    add_control(kConsoleThemeRefresh,UiPage::ThemeEditor,ControlKind::Secondary);
    add_control(kThemePreset,UiPage::ThemeEditor,ControlKind::Combo,L"COMBOBOX",CBS_DROPDOWNLIST|WS_VSCROLL);
    add_control(kThemePresetApply,UiPage::ThemeEditor,ControlKind::Primary);
    add_control(kThemeAccent,UiPage::ThemeEditor,ControlKind::Edit,L"EDIT",ES_AUTOHSCROLL);
    add_control(kThemeAccentApply,UiPage::ThemeEditor,ControlKind::Primary);
    add_control(kThemeField,UiPage::ThemeEditor,ControlKind::Combo,L"COMBOBOX",CBS_DROPDOWNLIST|WS_VSCROLL);
    add_control(kThemeValue,UiPage::ThemeEditor,ControlKind::Edit,L"EDIT",ES_AUTOHSCROLL);
    add_control(kThemeValueApply,UiPage::ThemeEditor,ControlKind::Primary);
    add_control(kThemeSave,UiPage::ThemeEditor,ControlKind::Primary);
    add_control(kThemeCancel,UiPage::ThemeEditor,ControlKind::Secondary);
    add_control(kThemeRestore,UiPage::ThemeEditor,ControlKind::Secondary);
    add_control(kParameterRead,UiPage::Generic,ControlKind::Secondary);
    add_control(kParameterValue,UiPage::Generic,ControlKind::Edit,L"EDIT",ES_AUTOHSCROLL);
    add_control(kParameterChoice,UiPage::Generic,ControlKind::Combo,L"COMBOBOX",CBS_DROPDOWNLIST|WS_VSCROLL);
    add_control(kParameterToggle,UiPage::Generic,ControlKind::Check,L"BUTTON",BS_AUTOCHECKBOX|BS_MULTILINE);
    add_control(kParameterSlider,UiPage::Generic,ControlKind::Slider,TRACKBAR_CLASSW,TBS_HORZ|TBS_NOTICKS);
    add_control(kParameterApply,UiPage::Generic,ControlKind::Primary);
    SendMessageW(control(kThemeAccent),EM_SETLIMITTEXT,7,0);
    SendMessageW(control(kThemeValue),EM_SETLIMITTEXT,10,0);
    SendMessageW(control(kParameterValue),EM_SETLIMITTEXT,20,0);
    tooltip_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT,
        CW_USEDEFAULT, CW_USEDEFAULT, window_, nullptr, instance_, nullptr);
    if (tooltip_) {
        SendMessageW(tooltip_, TTM_SETMAXTIPWIDTH, 0, 360);
        for (const auto& c : controls_) {
            if (c.kind != ControlKind::Nav && c.kind != ControlKind::Chrome) continue;
            HWND child = c.hwnd;
            TOOLINFOW tool{};
            tool.cbSize = sizeof(tool);
            tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
            tool.hwnd = window_;
            tool.uId = reinterpret_cast<UINT_PTR>(child);
            tool.lpszText = LPSTR_TEXTCALLBACKW;
            SendMessageW(tooltip_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
        }
    }
}

std::wstring UiHost::control_text(int id) const {
    if(id>=kNavBase&&id<kNavBase+static_cast<int>(middle_count_))
        return route_name(middle_routes_[static_cast<unsigned>(id-kNavBase)]);
    if (id >= kSectionBase && id < kSectionBase + static_cast<int>(kSectionCount))
        return section_name(static_cast<unsigned>(id-kSectionBase));
    switch (id) {
    case kHeaderStatus:{
        SYSTEMTIME time{};GetLocalTime(&time);wchar_t clock[16]{};swprintf(clock,std::size(clock),L"%02u:%02u",static_cast<unsigned>(time.wHour),static_cast<unsigned>(time.wMinute));
        return tr(L"Battery: ",L"Заряд: ")+(state_.battery_percent?number(*state_.battery_percent)+L"%":tr(L"unavailable",L"недоступно"))+
            tr(L". Voltage: ",L". Напряжение: ")+(state_.battery_voltage_v?number(*state_.battery_voltage_v,2)+L" V":tr(L"unavailable",L"недоступно"))+
            tr(L". Temperature: ",L". Температура: ")+(state_.temperature_c?number(*state_.temperature_c,1)+L" °C":tr(L"unavailable",L"недоступно"))+
            tr(L". PC clock: ",L". Часы ПК: ")+clock;
    }
    case kHeaderZephyr:return tr(L"Zephyr quick settings",L"Быстрые настройки Zephyr");
    case kHeaderWifi:return tr(L"Wi-Fi — no radio observation",L"Wi-Fi — состояние радио не получено");
    case kHeaderBluetooth:return tr(L"Bluetooth — no radio observation",L"Bluetooth — состояние радио не получено");
    case kHeaderIpmi:return tr(L"IPMI — inspect the gateway session",L"IPMI — сведения о сеансе шлюза");
    case kInspectorOpen:case kShadeOpen:return tr(L"Open controls",L"Открыть управление");
    case kShadeClose:return tr(L"Close Zephyr shade",L"Закрыть шторку Zephyr");
    case kShadeBase:return tr(L"System",L"Система");
    case kShadeBase+1:return tr(L"Modules",L"Модули");
    case kShadeBase+2:return tr(L"Connections",L"Подключения");
    case kShadeBase+3:return tr(L"Settings",L"Настройки");
    case kWindowBack:return tr(L"Back",L"Назад");
    case kWindowMinimize:return tr(L"Minimize",L"Свернуть");
    case kWindowMaximize:return IsZoomed(window_)?tr(L"Restore window",L"Восстановить окно"):tr(L"Maximize",L"Развернуть");
    case kWindowClose:return tr(L"Close",L"Закрыть");
    case kDashConnect: return tr(L"Connections", L"Подключить");
    case kDashRefresh: case kDiagRefresh: return tr(L"Refresh readings", L"Обновить данные");
    case kDashDiagnostics: return tr(L"Diagnostics", L"Диагностика");
    case kUsbRefresh: return tr(L"Find devices", L"Найти устройства");
    case kUsbConnect: return tr(L"Connect USB", L"Подключить USB");
    case kDisconnect: return tr(L"Disconnect", L"Отключить");
    case kGuestMode: return tr(L"Guest mode",L"Гостевой режим");
    case kWifiConnect: return tr(L"Connect Wi-Fi", L"Подключить Wi-Fi");
    case kMeapiCaps: return tr(L"Capabilities", L"Возможности");
    case kMeapiStorage: return tr(L"Storage", L"Накопители");
    case kMeapiSlots: return tr(L"A/B slots", L"A/B-слоты");
    case kMeapiTelemetry: return tr(L"Telemetry", L"Телеметрия");
    case kIpmiOpen: return tr(L"Open panel", L"Открыть панель");
    case kGatewayConnect:case kIpmiConnect:return tr(L"Connect via IPMI",L"Подключить через IPMI");
    case kUpdateChoose: return tr(L"Choose archive…", L"Выбрать архив…");
    case kUpdateCheck: return tr(L"Check package", L"Проверить пакет");
    case kUpdateInstall: return tr(L"Install update", L"Установить");
    case kUpdateRisk:return tr(L"I understand that after the update the console may fail to boot or may freeze, and I am prepared to restart it myself",
        L"Я понимаю, что после обновления консоль может не загрузиться или зависнуть, и готов самостоятельно перезапустить её");
    case kConsoleThemeRefresh:return tr(L"Read / reload theme",L"Прочитать тему заново");
    case kThemePresetApply:return tr(L"Preview preset",L"Примерить палитру");
    case kThemeAccentApply:case kThemeValueApply:return tr(L"Preview",L"Применить временно");
    case kThemeSave:return tr(L"Save on console",L"Сохранить на консоли");
    case kThemeCancel:return tr(L"Cancel preview",L"Отменить изменения");
    case kThemeRestore:return tr(L"Restore previous theme",L"Вернуть прежнюю тему");
    case kParameterRead:return tr(L"Read value",L"Прочитать значение");
    case kParameterApply:return tr(L"Apply to console",L"Применить на консоли");
    case kParameterToggle:return tr(L"Enabled",L"Включено");
    case kKeyImport: return tr(L"Import access key…", L"Импортировать ключ…");
    case kKeyClear: return tr(L"Forget local key", L"Забыть ключ на ПК");
    case kBootRefresh: return tr(L"Refresh profiles", L"Обновить профили");
    case kBootSelect: return tr(L"Select profile", L"Выбрать профиль");
    case kFilesRefresh: case kModulesRefresh: return tr(L"Refresh", L"Обновить");
    case kFileDownload: return tr(L"Download…", L"Скачать…");
    case kFileUpload: return tr(L"Upload…", L"Загрузить…");
    case kFileDelete: return tr(L"Delete", L"Удалить");
    case kDiagExport: return tr(L"Export diagnostics…", L"Экспорт диагностики…");
    case kModuleInstall: return tr(L"Add module…", L"Добавить модуль…");
    case kModuleRemove: return tr(L"Remove", L"Удалить");
    case kNotificationsClear: return tr(L"Clear history", L"Очистить историю");
    case kAutostart: return tr(L"Start Companion when I sign in to Windows", L"Запускать Companion при входе в Windows");
    case kReconnect: return tr(L"Reconnect automatically after a USB interruption", L"Переподключаться при восстановлении USB");
    case kThemeSync: return tr(L"Sync console theme",L"Тема консоли");
    case kMinimizeTray: return tr(L"Keep Companion in the tray when I close the window", L"При закрытии окна оставлять Companion в трее");
    default: return {};
    }
}

void UiHost::update_fonts() {
    HFONT next = CreateFontW(-static_cast<int>(14.f*scale_), 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT next_semibold = CreateFontW(-static_cast<int>(14.f*scale_), 0, 0, 0, FW_SEMIBOLD,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    if (!next || !next_semibold) {
        if (next) DeleteObject(next);
        if (next_semibold) DeleteObject(next_semibold);
        return;
    }
    HFONT old = font_, old_semibold = semibold_font_;
    font_ = next;
    semibold_font_ = next_semibold;
    for (const auto& c : controls_) SendMessageW(c.hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    if (tooltip_) SendMessageW(tooltip_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    if (old) DeleteObject(old);
    if (old_semibold) DeleteObject(old_semibold);
}

void UiHost::apply_theme(bool refresh_fonts) {
    const auto old_palette=palette_key(colors_);
    const bool old_dark=dark_,old_contrast=high_contrast_;
    HIGHCONTRASTW contrast{};
    contrast.cbSize = sizeof(contrast);
    high_contrast_ = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0)
                     && (contrast.dwFlags & HCF_HIGHCONTRASTON);
    BOOL animation = TRUE;
    if (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animation, 0)) animation = TRUE;
    reduce_motion_ = high_contrast_ || !animation;
    dark_ = state_.theme == UiTheme::Dark ||
        (state_.theme == UiTheme::System && platform::SystemUsesDarkTheme());
    colors_ = palette(dark_, high_contrast_);
    if (console_theme_applied()) {
        const auto& p=*state_.console_palette;
        dark_=p.dark;
        colors_={color(p.base),color(p.chrome),color(p.surface),color(p.raised),
            color(p.text),color(p.muted),color(p.border),
            color(p.active),color(p.active),color(p.active),color(p.raised),
            color(p.accent),color(p.accent),color(p.accent_mid),color(p.text),
            color(p.disabled),color(p.disabled_text)};
    }
    animation_ms_=applied_theme_value(EXUI_THEME_ANIMATION_MS,140);
    reduce_motion_=reduce_motion_||applied_theme_value(EXUI_THEME_REDUCED_MOTION,0)!=0||animation_ms_==0;
    if(reduce_motion_){page_fade_=1.f;KillTimer(window_,kAnimationTimer);animating_=false;}
    const bool changed=old_palette!=palette_key(colors_)||old_dark!=dark_||old_contrast!=high_contrast_;
    if(!changed&&surface_brush_&&sidebar_brush_){
        if(refresh_fonts||!font_)update_fonts();
        return;
    }
    clear_icon_cache();
    if (surface_brush_) DeleteObject(surface_brush_);
    if (sidebar_brush_) DeleteObject(sidebar_brush_);
    surface_brush_ = CreateSolidBrush(native_color(colors_.surface));
    sidebar_brush_ = CreateSolidBrush(native_color(colors_.sidebar));
    if(refresh_fonts||!font_)update_fonts();
    BOOL dark_title = dark_ && !high_contrast_;
    constexpr DWORD use_immersive_dark_mode = 20;
    DwmSetWindowAttribute(window_, use_immersive_dark_mode, &dark_title, sizeof(dark_title));
    // Preserve the current Exoboot square chrome preference. Older Windows
    // ignores this non-client setting; the client area remains our renderer.
    constexpr DWORD window_corner_preference = 33;
    const DWORD round_corners = 1u;
    DwmSetWindowAttribute(window_, window_corner_preference, &round_corners, sizeof(round_corners));
    for (const auto& c : controls_) {
        if(c.kind == ControlKind::Check && (refresh_fonts || old_contrast != high_contrast_)) {
            // Settings checkboxes use the classic color path. The two middle
            // switches retain native checkbox semantics with custom painting;
            // high contrast falls back to the standard Windows checkbox.
            SetWindowTheme(c.hwnd,nullptr,nullptr);
        }
        if (c.kind == ControlKind::List) {
            ListView_SetBkColor(c.hwnd, native_color(colors_.surface));
            ListView_SetTextBkColor(c.hwnd, native_color(colors_.surface));
            ListView_SetTextColor(c.hwnd, native_color(colors_.text));
        }
        InvalidateRect(c.hwnd, nullptr, FALSE);
    }
    InvalidateRect(window_, nullptr, FALSE);
}

void UiHost::refresh_snapshot(bool initial) {
    if (!callbacks_.snapshot || quitting_) return;
    UiState next;
    try { next = callbacks_.snapshot(); }
    catch (...) {
        if (local_error_.empty()) {
            local_error_ = tr(L"Could not refresh the application state.", L"Не удалось обновить состояние приложения.");
            InvalidateRect(window_, nullptr, FALSE);
        }
        return;
    }
    if (!initial && next == state_) {
        if (toast_until_ && GetTickCount64() >= toast_until_) {
            toast_until_ = 0;
            InvalidateRect(window_, nullptr, FALSE);
        }
        return;
    }
    if(editing_control_){
        // A poll must not commit or overwrite a temporary controller selection.
        // Retire it against the old list before replacing authoritative input.
        bool replaced=next.session_epoch!=state_.session_epoch||next.connection!=state_.connection||
            next.offline_mode!=state_.offline_mode||next.guest_mode!=state_.guest_mode||
            next.guest_transition!=state_.guest_transition||next.language!=state_.language;
        const bool local_preference=editing_control_==kThemeSelect||editing_control_==kLanguageSelect;
        if(!local_preference&&next.busy&&!state_.busy)replaced=true;
        switch(editing_control_){
        case kUsbDevices:
            replaced=replaced||next.devices!=state_.devices||next.selected_device!=state_.selected_device;break;
        case kBootProfiles:
            replaced=replaced||next.boot_profiles!=state_.boot_profiles||
                next.selected_boot_profile!=state_.selected_boot_profile||next.can_boot!=state_.can_boot;break;
        case kThemeSelect:replaced=replaced||next.theme!=state_.theme;break;
        case kThemeField:case kThemePreset:
            replaced=replaced||next.platform_theme!=state_.platform_theme||
                next.can_edit_theme!=state_.can_edit_theme||next.theme_edit_owned!=state_.theme_edit_owned;break;
        case kParameterChoice:case kParameterSlider:{
            const auto& a=state_.parameter;const auto& b=next.parameter;
            replaced=replaced||a.has_value()!=b.has_value()||(a&&b&&
                (a->id!=b->id||a->number!=b->number||a->text!=b->text||a->epoch!=b->epoch||
                 a->revision!=b->revision||a->session_epoch!=b->session_epoch||a->type!=b->type||
                 a->available!=b->available||a->writable!=b->writable));break;
        }
        default:break;
        }
        if(replaced){
            finish_control_edit(false);
            local_error_=tr(L"The control's data changed. The unconfirmed adjustment was cancelled.",
                L"Данные элемента изменились. Неподтверждённое изменение отменено.");
        }
    }
    UiState previous = std::move(state_);
    state_ = std::move(next);
    if (!initial && !state_.notifications.empty() && state_.notifications != previous.notifications) {
        const auto& last = state_.notifications.back();
        if (previous.notifications.empty() || last != previous.notifications.back()) {
            latest_toast_ = last.title;
            toast_severity_ = last.severity;
            toast_until_ = GetTickCount64() + 5500;
            if (IsIconic(window_) || !IsWindowVisible(window_)) tray_balloon(last);
        }
    }
    if(initial||previous.language!=state_.language){create_formats();sync_navigation();}
    if (initial || previous.theme != state_.theme || previous.sync_console_theme != state_.sync_console_theme ||
        previous.theme_sync != state_.theme_sync || previous.console_palette != state_.console_palette ||
        previous.connection != state_.connection || previous.session_epoch != state_.session_epoch ||
        previous.offline_mode != state_.offline_mode || previous.guest_transition != state_.guest_transition ||
        previous.platform_theme != state_.platform_theme) apply_theme();
    sync_controls(previous, initial);
    if(initial||previous.language!=state_.language||previous.battery_percent!=state_.battery_percent||
       previous.battery_voltage_v!=state_.battery_voltage_v||previous.temperature_c!=state_.temperature_c){
        SetWindowTextW(control(kHeaderStatus),control_text(kHeaderStatus).c_str());InvalidateRect(control(kHeaderStatus),nullptr,FALSE);
    }
    layout();
    if (state_.busy && !state_.progress) begin_animation();
    InvalidateRect(window_, nullptr, FALSE);
    if(const auto* feature=current_feature();feature&&parameter_route_!=feature->id&&!state_.busy&&state_.connection==UiConnection::Connected)read_parameter();
}

void UiHost::sync_controls(const UiState& previous, bool initial) {
    syncing_ = true;
    struct SyncGuard {
        bool& active;
        ~SyncGuard() { active = false; }
    } sync_guard{syncing_};
    bool locale_changed = initial || previous.language != state_.language;
    if (locale_changed) {
        for (const auto& c : controls_) {
            if(c.kind==ControlKind::Nav||c.kind==ControlKind::Edit||c.kind==ControlKind::Combo||c.kind==ControlKind::List)continue;
            auto label = control_text(c.id);
            SetWindowTextW(c.hwnd, label.c_str());
        }
        auto combo = [&](int id, std::initializer_list<const wchar_t*> values) {
            SendMessageW(control(id), CB_RESETCONTENT, 0, 0);
            for (auto value : values) SendMessageW(control(id), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value));
        };
        combo(kThemeSelect, {tr(L"Light (Companion)", L"Светлая (Companion)"), L"Exoboot Obsidian", tr(L"Follow Windows", L"Как в Windows")});
        combo(kLanguageSelect, {L"English", L"Русский"});
        setup_list(kFileList, {tr(L"Name", L"Имя"), tr(L"Size", L"Размер"), tr(L"Path", L"Путь")});
        setup_list(kModuleList, {tr(L"Module", L"Модуль"), tr(L"State", L"Состояние")});
        setup_list(kNotificationList, {tr(L"Time", L"Время"), tr(L"Operation", L"Операция"), tr(L"Details", L"Подробности")});
        setup_list(kDiagReadings,{tr(L"Measurement",L"Показатель"),tr(L"Value or state",L"Значение или состояние")});
        SendMessageW(control(kWifiAddress), EM_SETCUEBANNER, TRUE,
            reinterpret_cast<LPARAM>(tr(L"Endpoint provided by your firmware", L"Адрес из настроек прошивки")));
        SendMessageW(control(kIpmiAddress), EM_SETCUEBANNER, TRUE,
            reinterpret_cast<LPARAM>(L"http://127.0.0.1:8765/"));
        if(accessibility_) {
            const std::pair<int,const wchar_t*> labels[]{
                {kUsbDevices,tr(L"USB console",L"USB-консоль")},
                {kWifiAddress,tr(L"Wi-Fi endpoint",L"Адрес Wi-Fi")},
                {kMeapiOutput,tr(L"Console response",L"Ответ консоли")},
                {kIpmiAddress,tr(L"Local IPMI gateway address",L"Адрес локального шлюза IPMI")},
                {kGatewayAddress,tr(L"IPMI connection endpoint",L"Шлюз подключения IPMI")},
                {kThemePreset,tr(L"Original Exoboot palette",L"Исходная палитра Exoboot")},
                {kThemeAccent,tr(L"Accent color, six hexadecimal digits",L"Акцент, шесть шестнадцатеричных цифр")},
                {kThemeField,tr(L"Console theme property",L"Свойство темы консоли")},
                {kThemeValue,tr(L"Theme property value",L"Значение свойства темы")},
                {kParameterValue,tr(L"Console parameter value",L"Значение параметра консоли")},
                {kParameterChoice,tr(L"Console parameter choice",L"Выбор значения параметра")},
                {kParameterSlider,tr(L"Console parameter range",L"Диапазон параметра консоли")},
                {kBootProfiles,tr(L"Boot profile",L"Профиль загрузки")},
                {kFilePath,tr(L"SD card directory",L"Каталог SD-карты")},
                {kFileList,tr(L"SD card files",L"Файлы SD-карты")},
                {kLogOutput,tr(L"Operation log",L"Журнал операций")},
                {kDiagReadings,tr(L"Current console readings",L"Текущие измерения консоли")},
                {kModuleList,tr(L"Installed modules",L"Установленные модули")},
                {kNotificationList,tr(L"Notification history",L"История уведомлений")},
                {kThemeSelect,tr(L"Theme",L"Тема оформления")},
                {kLanguageSelect,tr(L"Interface language",L"Язык интерфейса")}
            };
            for(const auto& [id,name]:labels)
                accessibility_->SetHwndPropStr(control(id),OBJID_CLIENT,CHILDID_SELF,PROPID_ACC_NAME,name);
        }
    }
    const auto sync_edit = [&](int id, const std::wstring& value, const std::wstring& old) {
        if (initial || (value != old && GetFocus() != control(id))) SetWindowTextW(control(id), value.c_str());
    };
    sync_edit(kWifiAddress, state_.wifi_endpoint, previous.wifi_endpoint);
    sync_edit(kIpmiAddress, state_.ipmi_url, previous.ipmi_url);
    sync_edit(kGatewayAddress,state_.ipmi_url,previous.ipmi_url);
    sync_edit(kFilePath, state_.file_path, previous.file_path);
    if (initial || state_.devices != previous.devices || state_.selected_device != previous.selected_device) {
        if (!state_.selected_device.empty()) selected_device_ = state_.selected_device;
        HWND combo = control(kUsbDevices);
        SendMessageW(combo, CB_RESETCONTENT, 0, 0);
        int selected = 0;
        for (std::size_t i=0; i<state_.devices.size(); ++i) {
            const auto& device = state_.devices[i];
            auto label = device.name + (device.detail.empty() ? L"" : L" · " + device.detail);
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
            if (device.id == selected_device_) selected = static_cast<int>(i);
        }
        SendMessageW(combo, CB_SETCURSEL, state_.devices.empty() ? -1 : selected, 0);
        if (!state_.devices.empty()) selected_device_ = state_.devices[static_cast<std::size_t>(selected)].id;
        else selected_device_.clear();
    }
    if (initial || locale_changed || state_.boot_profiles != previous.boot_profiles ||
        state_.selected_boot_profile != previous.selected_boot_profile) {
        HWND combo = control(kBootProfiles);
        SendMessageW(combo, CB_RESETCONTENT, 0, 0);
        int selected = 0;
        for (std::size_t i=0; i<state_.boot_profiles.size(); ++i) {
            const auto& item = state_.boot_profiles[i];
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.label.c_str()));
            if (item.id == state_.selected_boot_profile) selected = static_cast<int>(i);
        }
        SendMessageW(combo, CB_SETCURSEL, state_.boot_profiles.empty() ? -1 : selected, 0);
    }
    if(editing_control_!=kThemeSelect)SendMessageW(control(kThemeSelect), CB_SETCURSEL,
        state_.theme == UiTheme::Light ? 0 : state_.theme == UiTheme::Dark ? 1 : 2, 0);
    if(editing_control_!=kLanguageSelect)
        SendMessageW(control(kLanguageSelect), CB_SETCURSEL, state_.language == UiLanguage::English ? 0 : 1, 0);
    SendMessageW(control(kAutostart), BM_SETCHECK, state_.autostart ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(control(kReconnect), BM_SETCHECK, state_.auto_reconnect ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(control(kMinimizeTray), BM_SETCHECK, state_.minimize_to_tray ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(control(kThemeSync), BM_SETCHECK, state_.sync_console_theme ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(control(kGuestMode), BM_SETCHECK, state_.guest_mode ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(control(kUpdateRisk),BM_SETCHECK,state_.update_risk_acknowledged?BST_CHECKED:BST_UNCHECKED,0);
    if (initial || locale_changed || state_.meapi_result != previous.meapi_result || state_.capabilities != previous.capabilities) {
        auto result = state_.meapi_result.empty() ? state_.capabilities : state_.meapi_result;
        if (result.empty()) result = tr(L"No response yet. Connect a console and select a supported query.",
                                      L"Ответов пока нет. Подключите консоль и выберите поддерживаемый запрос.");
        SetWindowTextW(control(kMeapiOutput), result.c_str());
    }
    if (initial || locale_changed || state_.logs != previous.logs) {
        std::wstring log;
        auto begin = state_.logs.size() > 1000 ? state_.logs.size()-1000 : 0;
        for (std::size_t i=begin; i<state_.logs.size(); ++i) {
            for (wchar_t ch : state_.logs[i]) {
                if (ch == L'\n' && (log.empty() || log.back() != L'\r')) log += L'\r';
                log += ch;
            }
            log += L"\r\n";
        }
        if (log.empty()) log = tr(L"No operations have been recorded yet.", L"Журнал операций пока пуст.");
        if (log.size() > 250000) log.erase(0, log.size()-250000);
        HWND edit = control(kLogOutput);
        bool focused = GetFocus() == edit;
        LRESULT first_line = SendMessageW(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
        DWORD selection_start = 0, selection_end = 0;
        SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&selection_start), reinterpret_cast<LPARAM>(&selection_end));
        SetWindowTextW(edit, log.c_str());
        if (focused) {
            SendMessageW(edit, EM_SETSEL, selection_start, selection_end);
            SendMessageW(edit, EM_LINESCROLL, 0, first_line);
        } else {
            SendMessageW(edit, EM_SETSEL, static_cast<WPARAM>(-1), static_cast<LPARAM>(-1));
            SendMessageW(edit, EM_SCROLLCARET, 0, 0);
        }
    }
    if (initial || locale_changed || state_.files != previous.files) fill_list(kFileList, previous);
    if (initial || locale_changed || state_.modules != previous.modules) fill_list(kModuleList, previous);
    if (initial || locale_changed || state_.notifications != previous.notifications) fill_list(kNotificationList, previous);
    if (initial || locale_changed || state_.telemetry != previous.telemetry) fill_list(kDiagReadings, previous);
    sync_editors(initial);
}

void UiHost::setup_list(int id, const std::vector<std::wstring>& headings) {
    HWND hwnd = control(id);
    while (ListView_DeleteColumn(hwnd, 0)) {}
    for (std::size_t i=0; i<headings.size(); ++i) {
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        column.pszText = const_cast<wchar_t*>(headings[i].c_str());
        column.cx = static_cast<int>(180.f*scale_);
        column.iSubItem = static_cast<int>(i);
        SendMessageW(hwnd, LVM_INSERTCOLUMNW, i, reinterpret_cast<LPARAM>(&column));
    }
}

void UiHost::add_list_row(int id, const std::vector<std::wstring>& values, LPARAM data) {
    if (values.empty()) return;
    HWND hwnd = control(id);
    LVITEMW item{};
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.iItem = ListView_GetItemCount(hwnd);
    item.pszText = const_cast<wchar_t*>(values[0].c_str());
    item.lParam = data;
    int row = static_cast<int>(SendMessageW(hwnd, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&item)));
    for (std::size_t i=1; row >= 0 && i<values.size(); ++i) {
        LVITEMW sub{};
        sub.iSubItem = static_cast<int>(i);
        sub.pszText = const_cast<wchar_t*>(values[i].c_str());
        SendMessageW(hwnd, LVM_SETITEMTEXTW, row, reinterpret_cast<LPARAM>(&sub));
    }
}

void UiHost::fill_list(int id, const UiState& previous) {
    HWND hwnd = control(id);
    LVITEMW selected{};
    selected.mask = LVIF_PARAM;
    selected.iItem = ListView_GetNextItem(hwnd, -1, LVNI_SELECTED);
    const bool had_selection = selected.iItem >= 0 &&
        SendMessageW(hwnd, LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&selected));
    const auto old_index = had_selection && selected.lParam >= 0
        ? static_cast<std::size_t>(selected.lParam) : std::numeric_limits<std::size_t>::max();
    std::wstring selected_id;
    std::string selected_metric,top_metric;
    if(id==kDiagReadings) {
        if(old_index<previous.telemetry.size())selected_metric=previous.telemetry[old_index].id;
        const int top=ListView_GetTopIndex(hwnd);
        if(top>=0&&static_cast<std::size_t>(top)<previous.telemetry.size())top_metric=previous.telemetry[static_cast<std::size_t>(top)].id;
    }
    std::optional<UiRecord> selected_record;
    if (id == kFileList && old_index < previous.files.size()) selected_id = previous.files[old_index].path;
    if (id == kModuleList && old_index < previous.modules.size()) selected_id = previous.modules[old_index].id;
    if (id == kNotificationList && old_index < previous.notifications.size()) selected_record = previous.notifications[old_index];
    struct RedrawGuard {
        HWND hwnd;
        bool visible;
        ~RedrawGuard() {
            SendMessageW(hwnd, WM_SETREDRAW, TRUE, 0);
            if (!visible) ShowWindow(hwnd, SW_HIDE);
            InvalidateRect(hwnd, nullptr, TRUE);
        }
    } redraw{hwnd, IsWindowVisible(hwnd) != FALSE};
    SendMessageW(hwnd, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(hwnd);
    int restore = -1,restore_top=-1;
    if (id == kFileList) {
        for (std::size_t i=0; i<state_.files.size(); ++i) {
            const auto& f = state_.files[i];
            auto size = f.directory ? tr(L"Folder", L"Папка") : f.bytes ? bytes_text(*f.bytes) : L"—";
            add_list_row(id, {f.name, size, f.path}, static_cast<LPARAM>(i));
            if (!selected_id.empty() && f.path == selected_id) restore = static_cast<int>(i);
        }
    } else if (id == kModuleList) {
        for (std::size_t i=0; i<state_.modules.size(); ++i) {
            const auto& module = state_.modules[i];
            add_list_row(id, {module.label, module.detail}, static_cast<LPARAM>(i));
            if (!selected_id.empty() && module.id == selected_id) restore = static_cast<int>(i);
        }
    } else if(id==kDiagReadings) {
        for(std::size_t i=0;i<state_.telemetry.size();++i) {
            const auto& metric=state_.telemetry[i];
            add_list_row(id,{metric.label,metric.value+(metric.unit.empty()?L"":L" "+metric.unit)},static_cast<LPARAM>(i));
            if(!selected_metric.empty()&&metric.id==selected_metric)restore=static_cast<int>(i);
            if(!top_metric.empty()&&metric.id==top_metric)restore_top=static_cast<int>(i);
        }
        if(state_.telemetry.empty())add_list_row(id,{tr(L"No current observations",L"Нет текущих измерений"),L"—"},-1);
    } else if (id == kNotificationList) {
        for (std::size_t reverse=state_.notifications.size(); reverse>0; --reverse) {
            const auto& n = state_.notifications[reverse-1];
            add_list_row(id, {n.time, n.title, n.detail}, static_cast<LPARAM>(reverse-1));
            if (selected_record && n == *selected_record && restore < 0)
                restore = static_cast<int>(state_.notifications.size()-reverse);
        }
    }
    if (restore >= 0) {
        ListView_SetItemState(hwnd, restore, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(hwnd, restore, FALSE);
    }
    if(id==kDiagReadings&&restore_top>=0) {
        RECT row{};
        if(ListView_GetItemRect(hwnd,0,&row,LVIR_BOUNDS)&&row.bottom>row.top)
            ListView_Scroll(hwnd,0,(restore_top-ListView_GetTopIndex(hwnd))*(row.bottom-row.top));
    }
}

void UiHost::position(int id, Box box, bool enabled) {
    auto* c=control_info(id);
    if (!c) return;
    c->box=box;
    c->available=enabled;
    c->placed=true;
}

void UiHost::layout() {
    if (!window_) return;
    const float previous_content=content_height_,previous_viewport=viewport_height_;
    RECT client{}; GetClientRect(window_,&client);
    width_=static_cast<float>(client.right)/scale_;
    height_=static_cast<float>(client.bottom)/scale_;
    // Home uses the whole workspace beside the root rail. Other routes keep
    // both navigation columns while their detail forms reflow and scroll.
    const auto arrangement=exui_arrange(EXUI_LAYOUT_DESKTOP,static_cast<uint32_t>(std::max(1.f,width_)),static_cast<uint32_t>(std::max(1.f,height_)));
    rail_=static_cast<float>(arrangement.sections.width);
    middle_=static_cast<float>(arrangement.hierarchy.width);
    padding_=width_<980.f?16.f:24.f;
    sidebar_=rail_+(home_workspace()?0.f:middle_);
    const float x=content_x(),w=content_width(),inside=std::max(1.f,w-40.f);
    const bool narrow=w<520.f;
    viewport_height_=std::max(70.f,height_-kContentTop-kFooterHeight);
    panels_={}; metrics_={}; note_box_={};
    for (auto& c:controls_) {c.placed=false;c.available=false;}
    const bool idle=!state_.busy&&!state_.guest_transition;
    const bool guest_locked=state_.guest_mode||state_.guest_transition;
    const bool connected=state_.connection==UiConnection::Connected;
    const bool query=idle&&connected&&state_.can_query&&!state_.offline_mode;
    position(kWindowBack,{46.f,1.f,32.f,30.f},router_.history_position>0||
        (exui_current(&router_,&registry_)&&exui_current(&router_,&registry_)->parent));
    position(kWindowMinimize,{width_-108.f,1.f,36.f,30.f});
    position(kWindowMaximize,{width_-72.f,1.f,36.f,30.f});
    position(kWindowClose,{width_-36.f,1.f,36.f,30.f});

    position(kHeaderZephyr,{8.f,1.f,34.f,30.f});
    const bool compact_header=width_<620.f;
    position(kHeaderWifi,{compact_header?70.f:82.f,1.f,compact_header?22.f:30.f,30.f});
    position(kHeaderBluetooth,{compact_header?92.f:112.f,1.f,compact_header?22.f:30.f,30.f});
    position(kHeaderIpmi,{compact_header?114.f:142.f,1.f,compact_header?22.f:30.f,30.f});
    const float status_x=compact_header?142.f:std::max(178.f,width_-385.f);
    position(kHeaderStatus,{status_x,1.f,std::max(1.f,width_-108.f-status_x),30.f});
    const float root_top=kStatusHeight+10.f;
    const float root_step=std::max(24.f,(height_-root_top-12.f)/static_cast<float>(kSectionCount));
    for (unsigned i=0;i<kSectionCount;++i)
        position(kSectionBase+static_cast<int>(i),{8.f,root_top+static_cast<float>(i)*root_step,
                 rail_-16.f,std::max(18.f,root_step-6.f)});
    middle_items_y_=height_<430.f?86.f:104.f;
    middle_item_h_=height_<430.f?std::clamp((height_-middle_items_y_-94.f)/4.f,30.f,46.f):height_<560.f?54.f:66.f;
    const auto middle_ids=navigation_ids();
    for (std::size_t i=0;i<middle_ids.size();++i)
        position(middle_ids[i],{rail_+12.f,middle_items_y_+static_cast<float>(i)*middle_item_h_,middle_-24.f,middle_item_h_-6.f});
    const float middle_bottom=middle_items_y_+static_cast<float>(middle_ids.size())*middle_item_h_;
    quick_y_=std::max(middle_bottom+(height_<430.f?12.f:28.f),height_-204.f);
    // One contextual quick switch at most: 4 connection pages + Guest = 5.
    if(!home_workspace()){
        if(quick_id()==kGuestMode)position(kGuestMode,{rail_+12.f,quick_y_,middle_-24.f,48.f},idle);
        if(quick_id()==kThemeSync)position(kThemeSync,{rail_+12.f,quick_y_,middle_-24.f,48.f});
    }

    struct Action {int id;bool enabled;};
    const auto actions=[&](std::initializer_list<Action> items,float left,float top,float available,float minimum) {
        const auto count=static_cast<unsigned>(items.size());
        if (!count) return top;
        const auto columns=std::min(count,std::max(1u,static_cast<unsigned>(std::max(1.f,std::floor((available+12.f)/(minimum+12.f))))));
        const float cell=std::max(1.f,(available-12.f*static_cast<float>(columns-1))/static_cast<float>(columns));
        unsigned i=0;
        for (const auto& item:items) {
            position(item.id,{left+static_cast<float>(i%columns)*(cell+12.f),top+static_cast<float>(i/columns)*52.f,cell,40.f},item.enabled);
            ++i;
        }
        return top+static_cast<float>((count+columns-1)/columns)*52.f;
    };
    float bottom=160.f;
    switch(page_) {
    case UiPage::Dashboard: {
        panels_[0]={x,160.f,w,narrow?156.f:118.f};
        position(kDashConnect,{x+(narrow?0.f:w-176.f),narrow?260.f:186.f,narrow?std::min(210.f,w):176.f,40.f},idle);
        const float start=panels_[0].y+panels_[0].h+14.f;
        const float row_h=narrow?108.f:80.f;
        for(unsigned i=0;i<4;++i)metrics_[i]={x,start+static_cast<float>(i)*row_h,w,row_h};
        const float slots=start+row_h*4.f+14.f;
        panels_[1]={x,slots,w,narrow?132.f:90.f};
        bottom=actions({{kDashRefresh,query},{kDashDiagnostics,true}},x,slots+panels_[1].h+18.f,w,186.f);
        break;
    }
    case UiPage::Connections: {
        position(kUsbDevices,{x+20.f,270.f,inside,34.f},idle&&!state_.offline_mode&&!state_.devices.empty());
        float row=actions({{kUsbRefresh,idle&&!state_.offline_mode},{kUsbConnect,idle&&!state_.offline_mode&&!state_.devices.empty()},
            {kDisconnect,idle&&connected&&!state_.offline_mode}},x+20.f,322.f,inside,160.f);
        note_box_={x+20.f,row+8.f,inside,narrow?112.f:72.f};
        panels_[0]={x,160.f,w,note_box_.y+note_box_.h+20.f-160.f};
        const float wifi=panels_[0].y+panels_[0].h+22.f;
        panels_[1]={x,wifi,w,narrow?282.f:260.f};
        position(kWifiAddress,{x+20.f,wifi+146.f,inside,34.f},idle&&state_.can_wifi&&!state_.offline_mode);
        position(kWifiConnect,{x+20.f,wifi+198.f,std::min(210.f,inside),40.f},idle&&state_.can_wifi&&!state_.offline_mode);
        const float gateway=wifi+panels_[1].h+22.f;
        panels_[2]={x,gateway,w,narrow?292.f:258.f};
        position(kGatewayAddress,{x+20.f,gateway+148.f,inside,34.f},idle&&!guest_locked);
        position(kGatewayConnect,{x+20.f,gateway+200.f,std::min(260.f,inside),40.f},idle&&!state_.offline_mode&&!guest_locked);
        bottom=gateway+panels_[2].h;
        break;
    }
    case UiPage::Meapi: {
        float row=actions({{kMeapiCaps,query},{kMeapiStorage,query},{kMeapiSlots,query&&!guest_locked},
            {kMeapiTelemetry,query}},x,160.f,w,142.f);
        const float edit_h=std::clamp(viewport_height_-32.f,48.f,340.f);
        panels_[0]={x,row+12.f,w,edit_h+76.f};
        position(kMeapiOutput,{x+20.f,panels_[0].y+52.f,inside,edit_h});
        bottom=panels_[0].y+panels_[0].h;
        break;
    }
    case UiPage::Ipmi: {
        position(kIpmiAddress,{x,160.f,w,34.f},idle&&!guest_locked);
        const float row=actions({{kIpmiConnect,idle&&!guest_locked&&!state_.offline_mode},
            {kIpmiOpen,idle&&!guest_locked&&(!connected||state_.gateway_mode)}},x,208.f,w,190.f);
        note_box_={x,row+6.f,w,narrow?82.f:58.f};
        const float top=note_box_.y+note_box_.h+12.f;
        panels_[0]={x,top,w,std::max(250.f,height_-top-86.f)};
        bottom=panels_[0].y+panels_[0].h;
        break;
    }
    case UiPage::Updates: {
        panels_[0]={x,160.f,w,214.f};
        position(kUpdateChoose,{x+20.f,310.f,std::min(220.f,inside),40.f},idle);
        const float top=panels_[0].y+panels_[0].h+22.f;
        const float detail_h=narrow?150.f:108.f;
        const float row=actions({{kUpdateCheck,idle&&!state_.update_archive.empty()}},x+20.f,top+88.f+detail_h,inside,190.f);
        const float risk_h=inside<300.f?118.f:90.f;
        position(kUpdateRisk,{x+20.f,row+10.f,inside,risk_h},idle&&!guest_locked&&state_.update_validated&&
            !state_.update_archive.empty()&&!state_.update_archive_identity.empty());
        const float install=actions({{kUpdateInstall,idle&&!state_.offline_mode&&!guest_locked&&connected&&
            state_.can_install_update&&state_.update_validated&&state_.update_risk_acknowledged}},
            x+20.f,row+risk_h+32.f,inside,190.f);
        panels_[1]={x,top,w,install+12.f-top};
        note_box_={x+4.f,install+30.f,w-8.f,narrow?148.f:96.f};
        bottom=note_box_.y+note_box_.h;
        break;
    }
    case UiPage::Pairing: {
        const float detail_h=narrow?142.f:90.f;
        const float row=actions({{kKeyImport,idle&&!state_.offline_mode&&!guest_locked},
            {kKeyClear,idle&&!state_.offline_mode&&!guest_locked&&state_.key_imported}},x+20.f,270.f+detail_h,inside,220.f);
        panels_[0]={x,160.f,w,row+12.f-160.f};
        panels_[1]={x,row+34.f,w,narrow?258.f:194.f};
        bottom=panels_[1].y+panels_[1].h;
        break;
    }
    case UiPage::Boot: {
        position(kBootProfiles,{x+20.f,292.f,inside,34.f},idle&&state_.can_boot&&!state_.boot_profiles.empty());
        const float row=actions({{kBootRefresh,idle&&state_.can_boot},
            {kBootSelect,idle&&state_.can_boot&&!state_.boot_profiles.empty()}},x+20.f,346.f,inside,196.f);
        panels_[0]={x,160.f,w,row+12.f-160.f};
        panels_[1]={x,row+34.f,w,narrow?230.f:168.f};
        bottom=panels_[1].y+panels_[1].h;
        break;
    }
    case UiPage::Files: {
        const bool stacked=w<460.f;
        position(kFilePath,{x,160.f,stacked?w:w-148.f,34.f},idle&&state_.can_files);
        position(kFilesRefresh,{stacked?x:x+w-136.f,stacked?208.f:158.f,136.f,40.f},idle&&state_.can_files);
        const float row=actions({{kFileDownload,idle&&state_.can_files&&!state_.files.empty()},
            {kFileUpload,idle&&state_.can_files},{kFileDelete,idle&&state_.can_files&&!state_.files.empty()}},
            x,stacked?264.f:216.f,w,144.f);
        const float list_h=std::clamp(viewport_height_-32.f,48.f,350.f);
        panels_[0]={x,row+12.f,w,std::max(narrow?272.f:220.f,list_h+36.f)};
        if(state_.can_files)position(kFileList,{x+16.f,panels_[0].y+18.f,w-32.f,list_h});
        bottom=panels_[0].y+panels_[0].h;
        break;
    }
    case UiPage::Diagnostics: {
        const float row=actions({{kDiagRefresh,query},{kDiagExport,idle}},x,160.f,w,220.f);
        const bool stacked=w<640.f;
        const float graph_w=stacked?w:(w-16.f)/2.f;
        panels_[0]={x,row+12.f,graph_w,190.f};
        panels_[1]={stacked?x:x+graph_w+16.f,row+12.f+(stacked?208.f:0.f),graph_w,190.f};
        const float readings_y=panels_[1].y+panels_[1].h+20.f;
        const float list_h=std::clamp(viewport_height_-32.f,48.f,260.f);
        panels_[3]={x,readings_y,w,list_h+64.f};
        position(kDiagReadings,{x+18.f,readings_y+46.f,w-36.f,list_h});
        const float log_y=readings_y+panels_[3].h+20.f;
        const float edit_h=std::clamp(viewport_height_-32.f,48.f,280.f);
        panels_[2]={x,log_y,w,edit_h+66.f};
        position(kLogOutput,{x+18.f,log_y+46.f,w-36.f,edit_h});
        bottom=log_y+panels_[2].h;
        break;
    }
    case UiPage::Modules: {
        const float row=actions({{kModulesRefresh,idle&&state_.can_modules},{kModuleInstall,idle&&state_.can_modules},
            {kModuleRemove,idle&&state_.can_modules&&!state_.modules.empty()}},x,160.f,w,164.f);
        const float list_h=std::clamp(viewport_height_-32.f,48.f,350.f);
        panels_[0]={x,row+12.f,w,std::max(narrow?280.f:220.f,list_h+36.f)};
        if(state_.can_modules)position(kModuleList,{x+16.f,panels_[0].y+18.f,w-32.f,list_h});
        bottom=panels_[0].y+panels_[0].h;
        break;
    }
    case UiPage::Notifications: {
        position(kNotificationsClear,{x,194.f,std::min(220.f,w),40.f},!state_.notifications.empty());
        const float list_h=std::clamp(viewport_height_-32.f,48.f,350.f);
        panels_[0]={x,254.f,w,std::max(narrow?240.f:210.f,list_h+36.f)};
        if(!state_.notifications.empty())position(kNotificationList,{x+16.f,272.f,w-32.f,list_h});
        bottom=panels_[0].y+panels_[0].h;
        break;
    }
    case UiPage::Settings: {
        panels_[0]={x,160.f,w,narrow?316.f:288.f};
        position(kThemeSelect,{x+20.f,268.f,inside,34.f});
        const float language=panels_[0].y+panels_[0].h+22.f;
        panels_[1]={x,language,w,126.f};
        position(kLanguageSelect,{x+20.f,language+64.f,inside,34.f});
        const float behavior=language+148.f;
        panels_[2]={x,behavior,w,244.f};
        position(kAutostart,{x+20.f,behavior+30.f,inside,56.f},!state_.offline_mode&&!guest_locked);
        position(kReconnect,{x+20.f,behavior+100.f,inside,56.f},!guest_locked);
        position(kMinimizeTray,{x+20.f,behavior+170.f,inside,56.f});
        bottom=behavior+244.f;
        break;
    }
    case UiPage::ThemeEditor: {
        const bool edit=theme_editable();
        panels_[0]={x,160.f,w,narrow?240.f:194.f};
        position(kConsoleThemeRefresh,{x+20.f,panels_[0].y+panels_[0].h-58.f,std::min(270.f,inside),40.f},idle&&!state_.offline_mode&&!guest_locked&&connected);
        const float presets=panels_[0].y+panels_[0].h+18.f;
        position(kThemePreset,{x+20.f,presets+58.f,inside,34.f},edit);
        float row=actions({{kThemePresetApply,edit}},x+20.f,presets+106.f,inside,180.f);
        position(kThemeAccent,{x+20.f,row+34.f,inside,34.f},edit&&shown_theme_&&(shown_theme_->supported_fields&(UINT64_C(1)<<EXUI_THEME_ACCENT)));
        row=actions({{kThemeAccentApply,edit&&shown_theme_&&(shown_theme_->supported_fields&(UINT64_C(1)<<EXUI_THEME_ACCENT))}},
            x+20.f,row+82.f,inside,180.f);
        panels_[1]={x,presets,w,row+14.f-presets};
        const float properties=row+36.f;
        position(kThemeField,{x+20.f,properties+58.f,inside,34.f},!theme_pending_);
        const bool supported=shown_theme_&&(shown_theme_->supported_fields&(UINT64_C(1)<<theme_field_));
        position(kThemeValue,{x+20.f,properties+142.f,inside,34.f},edit&&supported);
        row=actions({{kThemeValueApply,edit&&supported}},x+20.f,properties+194.f,inside,180.f);
        panels_[2]={x,properties,w,row+14.f-properties};
        const float saving=row+36.f;
        row=actions({{kThemeSave,edit&&state_.theme_edit_owned&&!theme_dirty_},{kThemeCancel,edit&&state_.theme_edit_owned},
            {kThemeRestore,edit&&!shown_theme_->editing_origin}},x+20.f,saving+90.f,inside,180.f);
        panels_[3]={x,saving,w,row+14.f-saving};
        note_box_={x+20.f,row+34.f,inside,narrow?126.f:88.f};bottom=note_box_.y+note_box_.h;
        break;
    }
    case UiPage::Generic: {
        const auto* feature=current_feature();
        if(!feature){panels_[0]={x,160.f,w,narrow?250.f:190.f};bottom=panels_[0].y+panels_[0].h;break;}
        panels_[0]={x,160.f,w,narrow?290.f:220.f};
        position(kParameterRead,{x+20.f,panels_[0].y+panels_[0].h-56.f,std::min(220.f,inside),40.f},idle);
        const float edit_y=panels_[0].y+panels_[0].h+24.f;
        const bool edit=parameter_editable();
        float row=edit_y+86.f;
        if(feature->type==EXUI_BOOL){position(kParameterToggle,{x+20.f,row,inside,48.f},edit);row+=62.f;}
        else if(feature->type==EXUI_ENUM){position(kParameterChoice,{x+20.f,row,inside,34.f},edit);row+=52.f;}
        else if(feature->type==EXUI_INT||feature->type==EXUI_RGB){
            position(kParameterValue,{x+20.f,row,inside,34.f},edit);row+=52.f;
            if(feature->view.control==EXUI_SLIDER&&feature->validation.minimum>=LONG_MIN&&feature->validation.maximum<=LONG_MAX){
                position(kParameterSlider,{x+20.f,row,inside,34.f},edit);row+=52.f;
            }
        }
        row=actions({{kParameterApply,edit}},x+20.f,row,inside,190.f);
        panels_[1]={x,edit_y,w,row+16.f-edit_y};
        note_box_={x+20.f,row+30.f,inside,narrow?116.f:76.f};bottom=note_box_.y+note_box_.h;
        break;
    }
    case UiPage::Zephyr:panels_[0]={x,160.f,w,narrow?300.f:220.f};bottom=panels_[0].y+panels_[0].h;break;
    default:break;
    }
    if(inspecting_){
        const float details_h=content_width()<420.f?500.f:390.f;
        bottom=kLogicalTop+details_h+64.f;
        position(kInspectorOpen,{x,kLogicalTop+details_h,w,44.f},preview_route_!=nullptr);
    }
    if(shade_open_){
        const auto shade=shade_bounds();
        const float row=std::clamp((shade.h-100.f)/4.f,40.f,64.f);
        for(int i=0;i<4;++i)position(kShadeBase+i,{rail_+12.f,kStatusHeight+66.f+static_cast<float>(i)*row,middle_-24.f,row-4.f});
        position(kShadeClose,{width_-48.f,kStatusHeight+8.f,36.f,32.f});
        const float shade_x=rail_+middle_+padding_;
        position(kShadeOpen,{shade_x,kStatusHeight+shade.h-56.f,std::max(1.f,width_-shade_x-padding_),40.f});
    }
    content_height_=std::max(viewport_height_,bottom+24.f-kLogicalTop);
    scroll_=std::clamp(scroll_,0.f,max_scroll());
    if(!inspecting_)if(auto* view=exui_current_view(&router_))view->scroll_y=static_cast<int32_t>(scroll_);
    // An asynchronous result can change form height during a drag. Retire the
    // old grab geometry instead of moving a newly sized thumb unexpectedly.
    if(max_scroll()<=0.5f||(scroll_dragging_&&
       (std::abs(previous_content-content_height_)>0.5f||std::abs(previous_viewport-viewport_height_)>0.5f)))
        finish_scroll_drag();
    for (auto& c:controls_) {
        const auto style=GetWindowLongPtrW(c.hwnd,GWL_STYLE);
        const bool was_visible=(style&WS_VISIBLE)!=0;
        if (!c.placed) {if(was_visible)ShowWindow(c.hwnd,SW_HIDE);continue;}
        const bool chrome=c.kind==ControlKind::Chrome;
        const bool fixed=c.kind==ControlKind::Nav||quick_control(c.id)||chrome||shade_control(c.id);
        const float y=c.box.y-(fixed?0.f:scroll_+kContentShift);
        const bool obscured=(shade_open_&&!chrome&&!shade_control(c.id)&&!root_control(c.id))||
            (inspecting_&&!chrome&&c.kind!=ControlKind::Nav&&!quick_control(c.id)&&!shade_control(c.id)&&c.id!=kInspectorOpen);
        const bool visible=!obscured&&(chrome?true:fixed?(y>=kStatusHeight&&y+c.box.h<=height_):(y>=kContentTop&&y+c.box.h<=height_-kFooterHeight));
        const float child_h=c.kind==ControlKind::Combo?250.f:c.box.h;
        const RECT pixels{static_cast<LONG>(c.box.x*scale_),static_cast<LONG>(y*scale_),
            std::max(1L,static_cast<LONG>(c.box.w*scale_)),std::max(1L,static_cast<LONG>(child_h*scale_))};
        if(!c.positioned||pixels.left!=c.native_rect.left||pixels.top!=c.native_rect.top||
            pixels.right!=c.native_rect.right||pixels.bottom!=c.native_rect.bottom){
            SetWindowPos(c.hwnd,nullptr,pixels.left,pixels.top,pixels.right,pixels.bottom,SWP_NOZORDER|SWP_NOACTIVATE);
            c.native_rect=pixels;c.positioned=true;
        }
        const bool enabled=c.available&&(!shade_open_||shade_control(c.id)||chrome);
        if(((style&WS_DISABLED)==0)!=enabled)EnableWindow(c.hwnd,enabled);
        if(was_visible!=visible)ShowWindow(c.hwnd,visible?SW_SHOWNA:SW_HIDE);
    }
    for (int id:{kFileList,kModuleList,kNotificationList,kDiagReadings}) {
        HWND list=control(id);RECT rect{};GetClientRect(list,&rect);
        int available=std::max(100,static_cast<int>(rect.right));
        if(id==kDiagReadings) {
            ListView_SetColumnWidth(list,0,available*3/5);
            ListView_SetColumnWidth(list,1,available*2/5-4);
        } else if(id==kModuleList) {
            ListView_SetColumnWidth(list,0,available*2/5);
            ListView_SetColumnWidth(list,1,available*3/5-4);
        } else {
            ListView_SetColumnWidth(list,0,id==kNotificationList?available/5:available*2/5);
            ListView_SetColumnWidth(list,1,id==kNotificationList?available*3/10:available/6);
            ListView_SetColumnWidth(list,2,id==kNotificationList?available/2-4:available*13/30-4);
        }
    }
    notify_webview();
}

void UiHost::notify_webview(bool close) {
    if (!callbacks_.layout_webview || webview_closed_) return;
    if (close) {
        webview_closed_ = true;
        callbacks_.layout_webview(nullptr, RECT{}, false);
        return;
    }
    const auto& panel=panels_[0];
    const float top=std::max(kContentTop,panel.y+2.f-scroll_-kContentShift);
    const float bottom=std::min(height_-kFooterHeight,panel.y+panel.h-2.f-scroll_-kContentShift);
    RECT rect{static_cast<LONG>((panel.x+2.f)*scale_),static_cast<LONG>(top*scale_),
        static_cast<LONG>((panel.x+panel.w-2.f)*scale_),static_cast<LONG>(std::max(top+1.f,bottom)*scale_)};
    callbacks_.layout_webview(window_, rect,
        page_ == UiPage::Ipmi && !inspecting_ && !shade_open_ && !state_.guest_mode && !state_.guest_transition &&
        bottom>top+24.f && IsWindowVisible(window_) && !IsIconic(window_));
}

void UiHost::select_page(UiPage page,bool focus_navigation) {
    if(page==UiPage::Count)return;
    for(unsigned i=0;i<registry_.route_count;++i){
        const auto* route=registry_.routes[i];
        if(!(route->flags&EXUI_ROUTE_ALIAS)&&route->renderer_view!=EXUI_VIEW_FOLDER&&page_for_view(route->renderer_view)==page){
            open_route(route->id,focus_navigation);return;
        }
    }
}

Box UiHost::scroll_track() const noexcept {
    if(max_scroll()<=0.5f)return {};
    const float width=std::min(14.f,std::max(1.f,padding_-4.f));
    return {width_-padding_/2.f-width/2.f,kContentTop+4.f,width,
        std::max(0.f,height_-kFooterHeight-kContentTop-8.f)};
}

Box UiHost::scroll_thumb() const noexcept {
    const auto track=scroll_track();
    if(track.h<=0.f||content_height_<=0.f)return {};
    const float height=std::clamp(track.h*viewport_height_/content_height_,std::min(32.f,track.h),track.h);
    const float travel=track.h-height;
    return {track.x,track.y+travel*std::clamp(scroll_/max_scroll(),0.f,1.f),track.w,height};
}

void UiHost::finish_scroll_drag() noexcept {
    const bool captured=scroll_dragging_;
    const bool repaint=captured||scroll_hot_;
    scroll_dragging_=false;scroll_hot_=false;scroll_grab_offset_=0.f;
    // Clear state before releasing: Windows also sends WM_CAPTURECHANGED for
    // our own ReleaseCapture. Never release another control's capture.
    if(captured&&window_&&GetCapture()==window_)ReleaseCapture();
    if(repaint&&window_)InvalidateRect(window_,nullptr,FALSE);
}

void UiHost::set_scroll(float position_value) {
    float next = std::clamp(position_value, 0.f, max_scroll());
    if (std::abs(next-scroll_) < 0.01f) return;
    scroll_ = next;
    if(!inspecting_)if(auto* view=exui_current_view(&router_))view->scroll_y=static_cast<int32_t>(scroll_);
    layout();
    InvalidateRect(window_, nullptr, FALSE);
}

void UiHost::rectangle(Box box, D2D1_COLOR_F fill, float radius) {
    if (box.w <= 0.f || box.h <= 0.f) return;
    radius = high_contrast_?0.f:std::min(radius,std::min(box.w,box.h)/2.f);
    brush_->SetColor(fill);
    if (radius > 0.f) target_->FillRoundedRectangle(D2D1::RoundedRect(box.rect(), radius, radius), brush_);
    else target_->FillRectangle(box.rect(), brush_);
}


void UiHost::outline(Box box, D2D1_COLOR_F stroke, float radius, float weight) {
    if (box.w <= 0.f || box.h <= 0.f) return;
    radius = high_contrast_?0.f:std::min(radius,std::min(box.w,box.h)/2.f);
    brush_->SetColor(stroke);
    if (radius > 0.f) target_->DrawRoundedRectangle(D2D1::RoundedRect(box.rect(), radius, radius), brush_, weight);
    else target_->DrawRectangle(box.rect(), brush_, weight);
}

void UiHost::line(float x1, float y1, float x2, float y2, D2D1_COLOR_F ink, float weight) {
    brush_->SetColor(ink);
    target_->DrawLine(D2D1::Point2F(x1,y1), D2D1::Point2F(x2,y2), brush_, weight, round_stroke_);
}

void UiHost::text(std::wstring_view value, Box box, unsigned format,
                  D2D1_COLOR_F ink, bool wrap, DWRITE_TEXT_ALIGNMENT alignment) {
    if (value.empty() || box.w <= 0.f || box.h <= 0.f || format >= formats_.size() || !formats_[format]) return;
    if (ink.r == 0.f && ink.g == 0.f && ink.b == 0.f && ink.a == 1.f) ink = colors_.text;
    auto* f = formats_[format];
    f->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    f->SetTextAlignment(alignment);
    brush_->SetColor(ink);
    target_->DrawText(value.data(), static_cast<UINT32>(std::min<std::size_t>(value.size(), 262144)),
                      f, box.rect(), brush_, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void UiHost::brand(Box box, D2D1_COLOR_F ink) {
    draw_asset(assets::Icon::Brand,box,ink);
}

void UiHost::icon(unsigned index, Box box, D2D1_COLOR_F ink) {
    draw_asset(static_cast<assets::Icon>(index),box,ink);
}

void UiHost::draw_asset(assets::Icon icon_value, Box box, D2D1_COLOR_F ink) {
    if(target_ && brush_ && box.w>0.f && box.h>0.f)
        vectors_.Draw(target_,assets::GetVector(icon_value),box.rect(),ink,brush_);
}

void UiHost::section_rule(Box box, D2D1_COLOR_F fill) {
    // Hierarchical functional sections share one flat context surface. A thin
    // divider separates sections; there is no floating card or icon tile.
    (void)fill;
    line(box.x,box.y+box.h,box.x+box.w,box.y+box.h,colors_.border);
}

void UiHost::empty_state(Box box, std::wstring_view title,
                         std::wstring_view description, unsigned symbol) {
    const bool narrow=box.w<520.f;
    icon(symbol,{box.x+31.f,box.y+33.f,26.f,26.f},colors_.accent);
    text(title,{box.x+84.f,box.y+23.f,box.w-104.f,54.f},2,colors_.text,true);
    text(description,{box.x+(narrow?20.f:84.f),box.y+88.f,box.w-(narrow?40.f:104.f),std::max(50.f,box.h-110.f)},
        1,colors_.muted,true);
}

void UiHost::metric_row(Box box, std::wstring_view label, std::wstring_view value,
                    std::wstring_view note, unsigned symbol, D2D1_COLOR_F fill) {
    (void)fill;
    icon(symbol,{box.x+4.f,box.y+14.f,26.f,26.f},colors_.accent);
    const bool narrow=box.w<520.f;
    const float label_width=narrow?box.w-58.f:box.w*0.40f-46.f;
    text(label,{box.x+46.f,box.y+13.f,label_width,23.f},1,colors_.muted);
    text(value,{box.x+(narrow?46.f:box.w*0.42f),box.y+(narrow?40.f:12.f),
        narrow?box.w-58.f:box.w*0.58f-12.f,27.f},2,colors_.text);
    text(note,{box.x+46.f,box.y+(narrow?73.f:46.f),box.w-58.f,22.f},0,colors_.muted);
    line(box.x,box.y+box.h,box.x+box.w,box.y+box.h,colors_.border);
}

void UiHost::graph(Box box, const std::vector<double>& samples,
                   std::wstring_view title, std::wstring_view unit, D2D1_COLOR_F accent) {
    section_rule(box,colors_.surface);
    text(title,{box.x+18.f,box.y+16.f,box.w-36.f,25.f},1);
    std::vector<double> values;
    std::size_t start = samples.size() > 120 ? samples.size()-120 : 0;
    for(std::size_t i=start;i<samples.size();++i) if(std::isfinite(samples[i])) values.push_back(samples[i]);
    if(values.size()<2) {
        text(tr(L"Waiting for measurements",L"Ожидание измерений"),
             {box.x+18.f,box.y+78.f,box.w-36.f,44.f},1,colors_.muted,true);
        return;
    }
    auto extrema=std::minmax_element(values.begin(),values.end());
    double low=*extrema.first, high=*extrema.second;
    if(high-low<0.01){low-=1;high+=1;}
    const float left=box.x+20.f, top=box.y+76.f, pw=box.w-40.f, ph=box.h-114.f;
    for(int i=0;i<3;++i) line(left,top+static_cast<float>(i)*ph/2.f,left+pw,top+static_cast<float>(i)*ph/2.f,colors_.border);
    auto point=[&](std::size_t i){return D2D1::Point2F(left+pw*static_cast<float>(i)/static_cast<float>(values.size()-1),
        top+ph*(1.f-static_cast<float>((values[i]-low)/(high-low))));};
    if(console_theme_applied())accent=color(applied_theme_value(EXUI_THEME_GRAPH_LINE,tint_key(accent)&0xffffffu));
    // Only received samples generate a filled area. Empty graphs stay empty.
    ID2D1PathGeometry* area=nullptr;ID2D1GeometrySink* sink=nullptr;
    if(!high_contrast_&&SUCCEEDED(factory_->CreatePathGeometry(&area))&&SUCCEEDED(area->Open(&sink))){
        sink->BeginFigure(D2D1::Point2F(left,top+ph),D2D1_FIGURE_BEGIN_FILLED);
        for(std::size_t i=0;i<values.size();++i)sink->AddLine(point(i));
        sink->AddLine(D2D1::Point2F(left+pw,top+ph));sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if(SUCCEEDED(sink->Close())){brush_->SetColor(color(applied_theme_value(EXUI_THEME_GRAPH_FILL,tint_key(colors_.lavender)&0xffffffu),0.35f));target_->FillGeometry(area,brush_);}
    }
    release(sink);release(area);
    for(std::size_t i=1;i<values.size();++i){auto a=point(i-1),b=point(i);line(a.x,a.y,b.x,b.y,accent,2.f);}
    text(number(values.back(),1)+L" "+std::wstring(unit),{box.x+18.f,box.y+44.f,box.w-36.f,25.f},1,accent);
    auto count=std::to_wstring(values.size());
    text(tr(L"Recent samples: ",L"Последних измерений: ")+count,
        {box.x+20.f,box.y+box.h-28.f,box.w-40.f,20.f},0,colors_.muted);
}

void UiHost::draw_sidebar() {
    rectangle({0.f,kStatusHeight,rail_,height_-kStatusHeight},colors_.sidebar);
    if(!home_workspace())rectangle({rail_,kStatusHeight,middle_,height_-kStatusHeight},colors_.surface);
    line(rail_-0.5f,kStatusHeight,rail_-0.5f,height_,colors_.border);
    if(home_workspace())return;
    line(sidebar_-0.5f,kStatusHeight,sidebar_-0.5f,height_,colors_.border);
    text(route_name(hierarchy_),{rail_+18.f,48.f,middle_-36.f,40.f},2,colors_.text,true);
    if(quick_id()){
        line(rail_+18.f,quick_y_-12.f,sidebar_-18.f,quick_y_-12.f,colors_.border);
        const float available=std::max(0.f,height_-quick_y_-76.f);
        std::wstring description;
        if(quick_id()==kThemeSync)description=theme_status();
        else if(state_.guest_transition)description=tr(L"Closing the current session. Connect again when ready.",L"Текущая сессия закрывается. Затем подключитесь заново.");
        else if(state_.guest_mode)description=tr(L"Status reads without owner keys. No automatic reconnect.",L"Просмотр состояния без ключа владельца. Без автоподключения.");
        else description=tr(L"Enable to view console status without loading owner keys.",L"Включите для просмотра состояния без загрузки ключа владельца.");
        if(available>=40.f)text(description,{rail_+18.f,quick_y_+59.f,middle_-36.f,std::min(104.f,available)},0,colors_.muted,true);
    }
    if(height_>=650.f)text(tr(L"F6  Switch column",L"F6  Сменить колонку"),{rail_+18.f,height_-28.f,middle_-36.f,20.f},0,colors_.muted);
    if(middle_total_>middle_count_&&middle_count_)text(std::to_wstring(middle_start_+1)+L"–"+
        std::to_wstring(middle_start_+middle_count_)+L" / "+std::to_wstring(middle_total_)+tr(L"  ·  ↑ ↓",L"  ·  ↑ ↓"),
        {rail_+18.f,middle_items_y_-22.f,middle_-36.f,18.f},0,colors_.muted);
}

void UiHost::draw_header() {
    rectangle({0.f,0.f,width_,kStatusHeight},colors_.sidebar);
    line(0.f,kStatusHeight-0.5f,width_,kStatusHeight-0.5f,colors_.border);
    const auto signal=state_.connection==UiConnection::Connected&&!state_.offline_mode&&!state_.guest_transition?colors_.success:
        state_.connection==UiConnection::Error?colors_.warning:colors_.muted;
    const float metrics_x=std::max(178.f,width_-385.f);
    if(metrics_x>212.f)text(connection_text(),{180.f,8.f,metrics_x-190.f,20.f},0,signal);
    const float x=content_x(),w=content_width();
    const auto* route=inspecting_?preview_route_:exui_current(&router_,&registry_);
    text(route_name(route),{x,49.f,w,29.f},2);
    text(inspecting_?route_short_description(route):page_subtitle(page_),{x,84.f,w,30.f},0,colors_.muted,true);
    line(x,kContentTop-1.f,x+w,kContentTop-1.f,colors_.border);
}

void UiHost::draw_footer() {
    const float x=content_x(),w=content_width(),y=height_-kFooterHeight;
    rectangle({sidebar_,y,width_-sidebar_,kFooterHeight},colors_.background);
    line(sidebar_,y,width_,y,colors_.border);
    auto label=!local_error_.empty()?local_error_:state_.busy?state_.operation:state_.status;
    if(editing_control_)label=tr(L"Editing · A / Enter confirms · B / Esc cancels",L"Изменение · A / Enter — подтвердить · B / Esc — отменить");
    if(label.empty())label=connection_text();
    const auto ink=!local_error_.empty()?colors_.danger:colors_.muted;
    const float reserve=state_.busy?100.f:w>600.f?114.f:0.f;
    text(label,{x,y+11.f,std::max(1.f,w-reserve),22.f},0,ink);
    if(state_.busy){
        rectangle({sidebar_,y,width_-sidebar_,2.f},colors_.raised);
        if(state_.progress&&std::isfinite(*state_.progress)){
            const float ratio=std::clamp(static_cast<float>(*state_.progress),0.f,1.f);
            rectangle({sidebar_,y,(width_-sidebar_)*ratio,2.f},colors_.accent);
            text(number(ratio*100.f)+L"%",{x+w-90.f,y+10.f,90.f,22.f},0,colors_.accent,false,DWRITE_TEXT_ALIGNMENT_TRAILING);
        }else{
            const float phase=reduce_motion_?0.5f:static_cast<float>(GetTickCount64()%1600)/1600.f;
            const float length=(width_-sidebar_)*0.2f;
            rectangle({sidebar_+(width_-sidebar_-length)*phase,y,length,2.f},colors_.accent);
            text(tr(L"Working…",L"Выполняется…"),{x+w-100.f,y+11.f,100.f,22.f},0,colors_.accent,false,DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
    }else if(w>600.f)text(tr(L"F5  Refresh",L"F5  Обновить"),{x+w-110.f,y+11.f,110.f,22.f},0,colors_.muted,false,DWRITE_TEXT_ALIGNMENT_TRAILING);
}

void UiHost::draw_dashboard() {
    const auto& device=panels_[0];
    const bool narrow=device.w<520.f;
    const auto name=state_.device_name.empty()?tr(L"Your Exoboot console",L"Ваша консоль Exoboot"):state_.device_name;
    brand({device.x+2.f,device.y+8.f,62.f,48.f},colors_.accent);
    text(L"Exoboot Companion",{device.x+82.f,device.y+4.f,device.w-(narrow?90.f:278.f),48.f},2,colors_.text,true);
    text(application_version_,{device.x+82.f,device.y+54.f,device.w-90.f,20.f},0,colors_.muted);
    text(name+L" · "+connection_text(),{device.x+4.f,device.y+82.f,device.w-8.f,34.f},0,colors_.muted,true);
    section_rule(device,colors_.background);
    const auto absent=tr(L"No reading received yet",L"Значение ещё не получено");
    const std::array<std::wstring,4> labels{tr(L"Firmware",L"Прошивка"),tr(L"Battery",L"Заряд"),tr(L"Temperature",L"Температура"),tr(L"Storage",L"Накопители")};
    const std::array<std::wstring,4> values{state_.firmware.value_or(L"—"),state_.battery_percent?number(*state_.battery_percent)+L"%":L"—",
        state_.temperature_c?number(*state_.temperature_c,1)+L" °C":L"—",state_.storage.value_or(L"—")};
    const std::array<bool,4> has{state_.firmware.has_value(),state_.battery_percent.has_value(),state_.temperature_c.has_value(),state_.storage.has_value()};
    const std::array<assets::Icon,4> symbols{assets::Icon::Platform,assets::Icon::Charge,assets::Icon::Diagnostics,assets::Icon::StorageSd};
    for(unsigned i=0;i<4;++i)metric_row(metrics_[i],labels[i],values[i],has[i]?tr(L"Reported by the console",L"Получено от консоли"):absent,
        static_cast<unsigned>(symbols[i]),colors_.background);
    const auto& slot=panels_[1];section_rule(slot,colors_.background);
    text(L"A/B",{slot.x+4.f,slot.y+18.f,42.f,28.f},2,colors_.accent);
    text(tr(L"Active: ",L"Активный: ")+state_.active_slot.value_or(L"—"),{slot.x+62.f,slot.y+17.f,narrow?slot.w-74.f:slot.w*0.44f-62.f,25.f},1);
    text(tr(L"Inactive: ",L"Неактивный: ")+state_.inactive_slot.value_or(L"—"),{slot.x+62.f,slot.y+44.f,narrow?slot.w-74.f:slot.w*0.44f-62.f,23.f},0,colors_.muted);
    text(state_.slot_state.value_or(tr(L"Slot state has not been received",L"Состояние слотов ещё не получено")),
        {slot.x+(narrow?62.f:slot.w*0.49f),slot.y+(narrow?78.f:23.f),narrow?slot.w-74.f:slot.w*0.51f-12.f,42.f},0,colors_.muted,true);
}

void UiHost::draw_connections() {
    const auto& usb=panels_[0];section_rule(usb,colors_.surface);
    draw_asset(assets::Icon::Connection,{usb.x+20.f,usb.y+22.f,30.f,30.f},colors_.accent);
    text(tr(L"Connect with USB",L"Подключение по USB"),{usb.x+66.f,usb.y+22.f,usb.w-86.f,38.f},2,colors_.text,true);
    const auto detail=state_.devices.empty()?tr(L"Connect your console and enable its MEAPI USB interface.",L"Подключите консоль и включите штатный USB-интерфейс MEAPI."):
        tr(L"Choose the console you want to connect.",L"Выберите консоль для подключения.");
    text(detail,{usb.x+20.f,usb.y+68.f,usb.w-40.f,40.f},0,colors_.muted,true);
    const auto mode_note=state_.guest_transition?
        tr(L"Changing access mode. The current session is closing; connect again after the change finishes.",L"Меняется режим доступа. Текущая сессия закрывается; после завершения подключитесь заново."):
        state_.guest_mode?tr(L"Guest mode reads available status without owner keys. Device selection is not saved. Reconnect, IPMI and changing autostart are unavailable.",
            L"Гостевой режим показывает доступное состояние без ключа владельца. Консоль не запоминается; переподключение, IPMI и изменение автозапуска недоступны."):
        tr(L"Guest mode is available in the middle column for status reads without loading owner keys.",
            L"Для просмотра состояния без загрузки ключа владельца включите гостевой режим в средней колонке.");
    text(mode_note,note_box_,0,colors_.muted,true);
    const auto& wifi=panels_[1];section_rule(wifi,colors_.surface);
    draw_asset(assets::Icon::Connection,{wifi.x+20.f,wifi.y+24.f,30.f,30.f},state_.can_wifi?colors_.accent:colors_.muted);
    text(tr(L"Wireless connection",L"Беспроводное подключение"),{wifi.x+66.f,wifi.y+22.f,wifi.w-86.f,46.f},2,colors_.text,true);
    const auto note=state_.wifi_note.empty()?(state_.can_wifi?tr(L"Use the endpoint provided by the console.",L"Укажите адрес, предоставленный консолью."):
        tr(L"A supported network transport is not available in this firmware integration.",L"Поддерживаемый сетевой транспорт пока недоступен в этой интеграции прошивки.")):state_.wifi_note;
    text(note,{wifi.x+20.f,wifi.y+76.f,wifi.w-40.f,60.f},0,colors_.muted,true);
    const auto& gateway=panels_[2];section_rule(gateway,colors_.surface);
    draw_asset(assets::MenuIcon(7),{gateway.x+20.f,gateway.y+22.f,30.f,30.f},colors_.accent);
    text(tr(L"Through the IPMI gateway",L"Через шлюз IPMI"),{gateway.x+66.f,gateway.y+22.f,gateway.w-86.f,46.f},2,colors_.text,true);
    const auto gateway_note=state_.gateway_note.empty()?tr(L"Start the existing local gateway, then connect here to share its USB session with the embedded panel.",
        L"Запустите локальный шлюз, затем подключитесь здесь: приложение и встроенная панель будут использовать общий USB-сеанс."):state_.gateway_note;
    text(gateway_note,{gateway.x+20.f,gateway.y+76.f,gateway.w-40.f,66.f},0,colors_.muted,true);
}

void UiHost::draw_meapi() {
    const auto& panel=panels_[0];section_rule(panel,colors_.surface);
    text(tr(L"Console response",L"Ответ консоли"),{panel.x+20.f,panel.y+18.f,panel.w-40.f,28.f},2);
}

void UiHost::draw_ipmi() {
    const bool guest_locked=state_.guest_mode||state_.guest_transition;
    const auto hint=guest_locked?std::wstring(tr(L"IPMI is disabled for guest access.",L"IPMI отключён для гостевого доступа.")):
        state_.connection==UiConnection::Connected&&!state_.gateway_mode?tr(L"USB is in use by Companion. Choose Connect via IPMI to share the gateway session before opening the panel.",
            L"USB занят Companion. Для открытия панели сначала выберите «Подключить через IPMI»: будет использоваться общий сеанс шлюза."):
        state_.ipmi_status.empty()?tr(L"Enter a local gateway address: 127.0.0.1, localhost or ::1.",L"Укажите локальный шлюз: 127.0.0.1, localhost или ::1."):state_.ipmi_status;
    text(hint,note_box_,0,colors_.muted,true);
    const auto& panel=panels_[0];section_rule(panel,colors_.surface);
    if(guest_locked)empty_state(panel,tr(L"IPMI requires owner mode",L"IPMI доступен в режиме владельца"),
        tr(L"The current gateway has no supported read-only guest contract. Turn off Guest mode in the middle column to open the panel.",
            L"У текущего шлюза нет штатного режима гостевого чтения. Для открытия панели выключите гостевой режим в средней колонке."),3);
    else if(!state_.ipmi_ready)empty_state(panel,tr(L"IPMI stays inside Companion",L"IPMI открывается внутри Companion"),
        tr(L"Start your local Exoboot IPMI gateway, then choose Open panel. The embedded panel uses the Microsoft Edge WebView2 Runtime installed on Windows.",
            L"Запустите локальный шлюз IPMI Exoboot и нажмите «Открыть панель». Встроенная панель использует установленный в Windows Microsoft Edge WebView2 Runtime."),3);
}

void UiHost::draw_updates() {
    const auto& archive=panels_[0];section_rule(archive,colors_.surface);
    icon(4,{archive.x+32.f,archive.y+34.f,24.f,24.f},colors_.accent);
    text(tr(L"1. Choose an Exoboot package",L"1. Выберите пакет Exoboot"),{archive.x+86.f,archive.y+23.f,archive.w-106.f,62.f},2,colors_.text,true);
    auto name=state_.update_archive;
    if(!name.empty()){auto slash=name.find_last_of(L"\\/");if(slash!=std::wstring::npos)name=name.substr(slash+1);}
    text(name.empty()?tr(L"No archive selected",L"Архив ещё не выбран"):name,{archive.x+20.f,archive.y+108.f,archive.w-40.f,30.f},1,colors_.muted);
    const auto& verify=panels_[1];section_rule(verify,colors_.surface);
    text(tr(L"2. Verify before installation",L"2. Проверьте перед установкой"),{verify.x+20.f,verify.y+22.f,verify.w-40.f,55.f},2,colors_.text,true);
    const auto validation=state_.update_result.empty()?tr(L"Companion checks the archive structure, hashes and the package contract. Verification alone does not install or boot anything.",
        L"Companion проверяет структуру архива, хеши и формат пакета. Проверка не устанавливает обновление и не перезагружает консоль."):state_.update_result;
    text(validation,{verify.x+20.f,verify.y+84.f,verify.w-40.f,verify.w<520.f?150.f:108.f},1,state_.update_validated?colors_.success:colors_.muted,true);
    const auto dependency=state_.update_dependency.empty()?tr(L"Manual restart mode: autonomous rollback after 60 seconds is not verified. You may need to restart the console yourself. The checkbox records consent; installation starts only when you choose Install update.",
        L"Режим ручного перезапуска: автономный откат через 60 секунд не подтверждён. Может потребоваться самостоятельный перезапуск. Галочка подтверждает согласие; установка начинается только по кнопке «Установить»."):state_.update_dependency;
    text(dependency,note_box_,0,colors_.warning,true);
}

void UiHost::draw_pairing() {
    const auto& key=panels_[0];section_rule(key,colors_.surface);
    icon(5,{key.x+32.f,key.y+34.f,24.f,24.f},state_.key_imported?colors_.success:colors_.accent);
    text((state_.offline_mode||state_.guest_mode||state_.guest_transition)?tr(L"Owner key access is disabled",L"Работа с ключом отключена"):
        state_.key_imported?tr(L"An access key is saved on this PC",L"Ключ доступа сохранён на этом ПК"):
        tr(L"Bring your console's access key",L"Добавьте ключ доступа консоли"),{key.x+86.f,key.y+23.f,key.w-106.f,66.f},2,colors_.text,true);
    text(state_.offline_mode?tr(L"Offline mode does not load, import or remove owner keys. Restart without --offline to manage this PC's key.",
        L"Офлайн-режим не загружает, не импортирует и не удаляет ключи. Для управления ключом на ПК перезапустите приложение без --offline."):
        (state_.guest_mode||state_.guest_transition)?tr(L"Guest mode does not load, import or remove owner keys. Existing saved keys are kept. Turn off Guest mode in the middle column to manage them.",
        L"Гостевой режим не загружает, не импортирует и не удаляет ключи. Сохранённый ключ остаётся на ПК. Для управления им выключите гостевой режим в средней колонке."):
        tr(L"Import the existing 32-byte administrator key provisioned for your console. Companion protects the local copy with Windows data protection. Import does not create trust on the console.",
        L"Импортируйте существующий 32-байтовый ключ администратора вашей консоли. Companion защищает локальную копию средствами Windows. Импорт не создаёт доверие на самой консоли."),
        {key.x+20.f,key.y+100.f,key.w-40.f,key.w<520.f?142.f:90.f},1,colors_.muted,true);
    const auto& support=panels_[1];section_rule(support,colors_.surface);
    const auto note=state_.pairing_note.empty()?tr(L"USB pairing, trusted-computer lists and one-time invitations require matching firmware commands. Unavailable operations are not presented as working features.",
        L"Первичное USB-сопряжение, список доверенных ПК и одноразовые приглашения требуют соответствующих команд прошивки. Пока они недоступны, приложение не имитирует эти операции."):state_.pairing_note;
    empty_state(support,tr(L"Pairing support",L"Поддержка сопряжения"),note,5);
}

void UiHost::draw_boot() {
    const auto& profiles=panels_[0];section_rule(profiles,colors_.surface);
    text(tr(L"Available profiles",L"Доступные профили"),{profiles.x+20.f,profiles.y+22.f,profiles.w-40.f,35.f},2);
    text(state_.boot_profiles.empty()?tr(L"No supported profiles have been received.",L"Поддерживаемые профили ещё не получены."):
        tr(L"Choose a profile reported by the console.",L"Выберите профиль, полученный от консоли."),{profiles.x+20.f,profiles.y+72.f,profiles.w-40.f,52.f},1,colors_.muted,true);
    const auto& support=panels_[1];section_rule(support,colors_.surface);
    const auto note=state_.boot_note.empty()?tr(L"Boot profiles are enabled only when the console provides the corresponding management contract.",
        L"Управление профилями включается только при наличии соответствующего штатного интерфейса консоли."):state_.boot_note;
    empty_state(support,tr(L"Firmware support",L"Поддержка прошивки"),note,6);
}

void UiHost::draw_files() {
    const auto& panel=panels_[0];section_rule(panel,colors_.surface);
    if(!state_.can_files)empty_state(panel,tr(L"Waiting for the file interface",L"Ожидание файлового интерфейса"),
        state_.files_note.empty()?tr(L"This integration has no supported SD-card file-management contract. The list will appear when the firmware provides that interface.",
            L"В этой интеграции пока нет штатного интерфейса управления файлами SD-карты. Список появится после его поддержки в прошивке."):state_.files_note,7);
}

void UiHost::draw_diagnostics() {
    graph(panels_[0],state_.temperature_history,tr(L"Temperature history",L"История температуры"),L"°C",colors_.warning);
    graph(panels_[1],state_.latency_history,L"PING + STATUS",tr(L"ms",L"мс"),colors_.accent);
    const auto& readings=panels_[3];section_rule(readings,colors_.surface);
    text(tr(L"Current readings",L"Текущие измерения"),{readings.x+18.f,readings.y+14.f,readings.w-36.f,27.f},1);
    const auto& log=panels_[2];section_rule(log,colors_.surface);
    text(tr(L"Operation log",L"Журнал операций"),{log.x+18.f,log.y+14.f,log.w-36.f,27.f},1);
}

void UiHost::draw_modules() {
    const auto& panel=panels_[0];section_rule(panel,colors_.surface);
    if(!state_.can_modules)empty_state(panel,tr(L"Modules need firmware support",L"Модулям нужна поддержка прошивки"),
        state_.modules_note.empty()?tr(L"The console has not provided a supported component-management interface. Available modules will appear here when that interface is ready.",
            L"Консоль пока не предоставляет поддерживаемый интерфейс управления компонентами. Доступные модули появятся здесь после его подключения."):state_.modules_note,9);
}

void UiHost::draw_notifications() {
    text(tr(L"Operations: ",L"Операций: ")+std::to_wstring(state_.notifications.size()),{content_x(),160.f,content_width(),27.f},1,colors_.muted);
    const auto& panel=panels_[0];section_rule(panel,colors_.surface);
    if(state_.notifications.empty())empty_state(panel,tr(L"You're all caught up",L"Здесь пока спокойно"),
        tr(L"Connection changes, completed checks and errors will appear here. No activity has been recorded yet.",
            L"Здесь появятся изменения подключения, результаты проверок и ошибки. Операции ещё не записаны."),10);
}

void UiHost::draw_settings() {
    const auto& appearance=panels_[0];section_rule(appearance,colors_.surface);
    text(tr(L"Appearance",L"Оформление"),{appearance.x+20.f,appearance.y+22.f,appearance.w-40.f,30.f},2);
    text(tr(L"Exoboot Obsidian, a light desktop adaptation, or Windows preference.",L"Exoboot Obsidian, светлая версия Companion или настройка Windows."),
        {appearance.x+20.f,appearance.y+62.f,appearance.w-40.f,42.f},0,colors_.muted,true);
    text(theme_status(),{appearance.x+20.f,appearance.y+164.f,appearance.w-40.f,40.f},1,console_theme_applied()?colors_.accent:colors_.muted,true);
    auto note=state_.theme_sync_note;
    if(high_contrast_)note=tr(L"Windows accessibility colors take precedence over local and console palettes.",L"Цвета режима высокой контрастности Windows имеют приоритет.");
    if(note.empty())note=tr(L"Enable synchronization in the middle column. The local theme remains active until this connection provides a supported theme snapshot.",
        L"Синхронизация включается в средней колонке. Локальная тема действует, пока текущее подключение не передаст поддерживаемые настройки темы.");
    text(note,{appearance.x+20.f,appearance.y+210.f,appearance.w-40.f,appearance.h-226.f},0,colors_.muted,true);
    const auto& language=panels_[1];section_rule(language,colors_.surface);
    text(tr(L"Language",L"Язык"),{language.x+20.f,language.y+22.f,language.w-40.f,30.f},2);
    section_rule(panels_[2],colors_.surface);
}

void UiHost::draw_theme_editor() {
    const auto& intro=panels_[0];section_rule(intro,colors_.surface);
    std::wstring status=state_.theme_editor_status;
    if(!shown_theme_)status=state_.theme_editor_status.empty()?tr(L"Connect to a console with the shared theme interface. No console theme has been received.",
        L"Подключите консоль с общим интерфейсом темы. Настройки темы консоли ещё не получены."):status;
    else if(!theme_current())status=tr(L"A newer owner version is available. Your draft was kept; read the theme again before sending a change.",
        L"Владелец передал новую версию. Черновик сохранён; перечитайте тему перед отправкой изменения.");
    else if(shown_theme_->editing_origin&&!state_.theme_edit_owned)status=tr(L"Another editor is previewing this theme. Wait for it to save or cancel.",
        L"Другой редактор сейчас меняет тему. Дождитесь сохранения или отмены.");
    else if(theme_pending_)status=tr(L"Waiting for the console to acknowledge the change…",L"Ожидание подтверждения изменения от консоли…");
    else if(status.empty())status=tr(L"Received from the current console session. Preview changes are applied only after its acknowledgement.",
        L"Получено от текущего сеанса консоли. Предпросмотр применяется только после её подтверждения.");
    text(status,{intro.x+20.f,intro.y+16.f,intro.w-40.f,intro.w<520.f?88.f:56.f},1,
        theme_current()?colors_.text:colors_.muted,true);
    if(shown_theme_){
        const float y=intro.y+(intro.w<520.f?110.f:82.f),sw=std::max(1.f,(intro.w-40.f)/14.f);
        for(unsigned i=0;i<14;++i){rectangle({intro.x+20.f+static_cast<float>(i)*sw,y,std::max(1.f,sw-2.f),18.f},color(shown_theme_->values[i]));}
        text(tr(L"Version ",L"Версия ")+std::to_wstring(shown_theme_->revision)+tr(L" · saved ",L" · сохранена ")+std::to_wstring(shown_theme_->saved_revision),
            {intro.x+20.f,y+24.f,intro.w-40.f,24.f},0,colors_.muted);
    }
    const auto& presets=panels_[1];section_rule(presets,colors_.surface);
    text(tr(L"Original Exoboot palettes",L"Исходные палитры Exoboot"),{presets.x+20.f,presets.y+18.f,presets.w-40.f,30.f},2);
    if(const auto* accent=control_info(kThemeAccent))text(tr(L"Accent · #RRGGBB",L"Акцент · #RRGGBB"),{accent->box.x,accent->box.y-27.f,accent->box.w,22.f},0,colors_.muted);
    const auto& fields=panels_[2];section_rule(fields,colors_.surface);
    text(tr(L"Theme properties",L"Свойства темы"),{fields.x+20.f,fields.y+18.f,fields.w-40.f,30.f},2);
    std::wstring hint=rgb_field(theme_field_)?L"#RRGGBB":tr(L"Integer value",L"Целое число");
    if(theme_field_==EXUI_THEME_TEXT_SCALE)hint=L"50–200 %";
    else if(theme_field_==EXUI_THEME_OPACITY)hint=L"0–255";
    else if(theme_field_==EXUI_THEME_SPACING)hint=L"0–64";
    else if(theme_field_==EXUI_THEME_ROW_HEIGHT)hint=L"24–128";
    else if(theme_field_==EXUI_THEME_RADIUS)hint=L"0–24";
    else if(theme_field_==EXUI_THEME_FOCUS_WIDTH)hint=L"1–8";
    else if(theme_field_==EXUI_THEME_ANIMATION_MS)hint=L"0–1000 ms";
    else if(theme_field_==EXUI_THEME_DARK||theme_field_==EXUI_THEME_REDUCED_MOTION)hint=tr(L"0 = off · 1 = on",L"0 = выключено · 1 = включено");
    else if(theme_field_==EXUI_THEME_LEGACY_HUE)hint=L"0–359";
    else if(theme_field_==EXUI_THEME_FONT||theme_field_==EXUI_THEME_ICONS||theme_field_==EXUI_THEME_WALLPAPER)hint=tr(L"0 = built-in resource",L"0 = встроенный ресурс");
    text(hint,{fields.x+20.f,fields.y+108.f,fields.w-40.f,25.f},0,colors_.muted);
    const auto& saving=panels_[3];section_rule(saving,colors_.surface);
    text(tr(L"Keep or undo the preview",L"Сохранить или отменить"),{saving.x+20.f,saving.y+16.f,saving.w-40.f,28.f},2);
    text(theme_dirty_?tr(L"Preview the entered value before saving it.",L"Перед сохранением примените введённое значение временно."):
        tr(L"Save writes the console's settings. Cancel leaves its saved theme intact.",L"Сохранение записывает настройки консоли. Отмена оставляет её сохранённую тему."),
        {saving.x+20.f,saving.y+50.f,saving.w-40.f,34.f},0,colors_.muted,true);
    text(tr(L"Companion follows acknowledged colors, dark appearance, graph colors and motion settings. Font resources, wallpaper, opacity and layout metrics remain renderer-specific; their controls change the console only when its owner supports them.",
        L"Companion применяет подтверждённые цвета, тёмный режим, цвета графиков и анимацию. Ресурсы шрифтов, обои, прозрачность и размеры зависят от средства отображения; их изменение доступно только при поддержке владельцем на консоли."),note_box_,0,colors_.muted,true);
}

void UiHost::draw_generic() {
    const auto* feature=current_feature();const auto* route=exui_current(&router_,&registry_);
    const auto& intro=panels_[0];section_rule(intro,colors_.surface);
    if(!feature){
        const auto detail=route&&(route->flags&EXUI_ROUTE_FOLDER)?tr(L"The middle column contains this section's folders and functions. Open an item to view its controls here. Back returns through the shared navigation history.",
            L"В средней колонке находятся папки и функции этого раздела. Откройте пункт, чтобы увидеть его элементы управления. «Назад» возвращает по общей истории переходов."):
            tr(L"This route is part of the Exoboot registry, but no remote operation is registered for it. Use its native console interface.",
            L"Маршрут есть в реестре Exoboot, но удалённая операция для него не зарегистрирована. Используйте исходный интерфейс консоли.");
        draw_asset(route?assets::MenuIcon(route->icon):assets::Icon::Brand,{intro.x+20.f,intro.y+20.f,36.f,36.f},colors_.accent);
        text(detail,{intro.x+20.f,intro.y+76.f,intro.w-40.f,intro.h-92.f},1,colors_.muted,true);return;
    }
    text(parameter_description(feature),{intro.x+20.f,intro.y+18.f,intro.w-40.f,intro.h-88.f},1,colors_.muted,true);
    const auto& edit=panels_[1];section_rule(edit,colors_.surface);
    std::wstring value=L"—";
    if(shown_parameter_&&shown_parameter_->available){
        if(feature->type==EXUI_BOOL)value=shown_parameter_->number?tr(L"Enabled",L"Включено"):tr(L"Disabled",L"Выключено");
        else if(feature->type==EXUI_ENUM)value=parameter_choice(feature,static_cast<unsigned>(shown_parameter_->number));
        else if(feature->type==EXUI_TEXT)value=shown_parameter_->text;
        else value=std::to_wstring(shown_parameter_->number);
    }
    text(tr(L"Console value: ",L"Значение на консоли: ")+value,{edit.x+20.f,edit.y+16.f,edit.w-40.f,30.f},2);
    std::wstring range=tr(L"Read only",L"Только чтение");
    if(feature->type==EXUI_INT||feature->type==EXUI_RGB)range=std::to_wstring(feature->validation.minimum)+L"–"+std::to_wstring(feature->validation.maximum);
    else if(feature->type==EXUI_BOOL||feature->type==EXUI_ENUM)range=tr(L"Choose a value, then apply it explicitly.",L"Выберите значение и нажмите «Применить».");
    text(range,{edit.x+20.f,edit.y+50.f,edit.w-40.f,28.f},0,colors_.muted,true);
    std::wstring status=shown_parameter_?shown_parameter_->status:tr(L"No owner value has been received.",L"Значение от владельца ещё не получено.");
    if(feature->write_permissions&EXUI_PERM_LOCAL)status=tr(L"This action requires its original console dialog and local confirmation. It cannot be started remotely from Companion.",
        L"Для действия нужен исходный диалог и локальное подтверждение на консоли. Companion не запускает его удалённо.");
    else if(parameter_pending_)status=tr(L"Waiting for the console's response…",L"Ожидание ответа консоли…");
    else if(parameter_dirty_&&!parameter_current())status=tr(L"The owner value changed. Your draft was kept. Read the current value before sending it.",
        L"Значение владельца изменилось. Черновик сохранён. Перед отправкой перечитайте текущее значение.");
    text(status,note_box_,0,colors_.muted,true);
}

void UiHost::draw_zephyr() {
    const auto& box=panels_[0];section_rule(box,colors_.surface);
    draw_asset(assets::MenuIcon(4),{box.x+20.f,box.y+20.f,36.f,36.f},state_.can_zephyr?colors_.accent:colors_.muted);
    const auto detail=state_.zephyr_note.empty()?tr(L"Zephyr functions become available only after the connected owner reports a running system and the required provider. Opening this section does not start an OS.",
        L"Функции Zephyr доступны после подтверждения работающей системы и нужного поставщика данных. Открытие раздела не запускает ОС."):state_.zephyr_note;
    text(detail,{box.x+20.f,box.y+80.f,box.w-40.f,box.h-96.f},1,colors_.muted,true);
}

void UiHost::draw_inspector() {
    const auto* route=preview_route_;if(!route)return;
    const float x=content_x(),w=content_width(),top=kLogicalTop+12.f;
    draw_asset(assets::MenuIcon(route->icon),{x,top,42.f,42.f},colors_.accent);
    text(route_name(route),{x+58.f,top+4.f,w-58.f,46.f},2,colors_.text,true);
    text(route_details(route),{x,top+68.f,w,w<420.f?182.f:148.f},1,colors_.muted,true);
    const float status_y=top+(w<420.f?270.f:226.f);
    std::wstring availability=connection_text();
    const auto view=page_for_view(route->renderer_view);
    bool supported=true;
    if(view==UiPage::Boot)supported=state_.can_boot;
    else if(view==UiPage::Files)supported=state_.can_files;
    else if(view==UiPage::Modules)supported=state_.can_modules;
    else if(view==UiPage::ThemeEditor)supported=state_.can_edit_theme;
    if(!supported)availability=tr(L"The current provider does not expose these controls.",L"Текущий поставщик не предоставляет эти элементы управления.");
    if(route->flags&EXUI_ROUTE_FOLDER){
        std::size_t count=0;std::array<const exui_route*,5> children{};
        exui_children(&registry_,route->id,0,children.data(),children.size(),&count);
        availability=tr(L"Folder · ",L"Папка · ")+std::to_wstring(count)+tr(L" registered items",L" зарегистрированных пунктов");
    }
    line(x,status_y-12.f,x+w,status_y-12.f,colors_.border);
    text(availability,{x,status_y,w,52.f},1,supported?colors_.text:colors_.muted,true);
    const auto access=state_.offline_mode?tr(L"Offline interface session; no console transport is opened.",L"Офлайн-сеанс интерфейса; транспорт консоли не открывается."):
        state_.guest_mode?tr(L"Guest access: public observations without owner keys.",L"Гостевой доступ: публичные сведения без ключа владельца."):
        tr(L"Each operation still checks the current connection, capabilities and permissions.",L"Каждая операция проверяет текущее подключение, возможности и разрешения.");
    text(access,{x,status_y+62.f,w,76.f},0,colors_.muted,true);
}

void UiHost::draw_shade() {
    if(!shade_open_)return;
    const auto bounds=shade_bounds();rectangle(bounds,colors_.surface);
    line(bounds.x,bounds.y+bounds.h,width_,bounds.y+bounds.h,colors_.border);
    vectors_.Draw(target_,EXV_BRAND_ZEPHYR,{bounds.x+18.f,bounds.y+13.f,bounds.x+46.f,bounds.y+41.f},colors_.mint,brush_);
    text(L"Zephyr",{bounds.x+58.f,bounds.y+15.f,middle_-90.f,26.f},2);
    const float x=rail_+middle_+padding_,w=std::max(1.f,width_-x-padding_),y=bounds.y+70.f;
    std::wstring title,detail;
    switch(shade_section_){
    case 0:title=tr(L"Current system",L"Текущее состояние");detail=state_.zephyr_note.empty()?tr(L"Runtime availability has not been observed. Widgets use already received data.",L"Доступность среды не подтверждена. Виджеты показывают полученные данные."):state_.zephyr_note;break;
    case 1:title=tr(L"Available modules",L"Доступные модули");detail=state_.modules_note;break;
    case 2:title=tr(L"Connection",L"Подключение");detail=connection_text()+L"\n"+state_.gateway_note;break;
    default:title=tr(L"Appearance and access",L"Оформление и доступ");detail=theme_status()+L"\n"+tr(L"Existing settings; no second owner session is created.",L"Штатные настройки; второй сеанс владельца не создаётся.");break;
    }
    if(detail.empty())detail=tr(L"No information from this provider has arrived.",L"Сведения от этого поставщика ещё не получены.");
    text(title,{x,y,w,28.f},2);
    text(detail,{x,y+42.f,w,std::max(24.f,bounds.h-256.f)},1,colors_.muted,true);
    const auto battery=state_.battery_percent?number(*state_.battery_percent)+L"%":L"—";
    const auto temperature=state_.temperature_c?number(*state_.temperature_c,1)+L" °C":L"—";
    const float vy=bounds.y+bounds.h-132.f;
    vectors_.Draw(target_,EXV_BATTERY,{x,vy,x+22.f,vy+22.f},colors_.accent,brush_);
    text(battery,{x+32.f,vy+2.f,w*.42f,24.f},1);
    vectors_.Draw(target_,EXV_TEMPERATURE,{x+w*.5f,vy,x+w*.5f+22.f,vy+22.f},colors_.accent,brush_);
    text(temperature,{x+w*.5f+30.f,vy+2.f,w*.5f-30.f,24.f},1);
    text(tr(L"Received values · selection runs no action",L"Полученные значения · выбор без действий"),{x,vy+30.f,w,28.f},0,colors_.muted,true);
}

void UiHost::draw_page() {
    if(inspecting_){draw_inspector();return;}
    switch(page_) {
    case UiPage::Dashboard: draw_dashboard(); break;
    case UiPage::Connections: draw_connections(); break;
    case UiPage::Meapi: draw_meapi(); break;
    case UiPage::Ipmi: draw_ipmi(); break;
    case UiPage::Updates: draw_updates(); break;
    case UiPage::Pairing: draw_pairing(); break;
    case UiPage::Boot: draw_boot(); break;
    case UiPage::Files: draw_files(); break;
    case UiPage::Diagnostics: draw_diagnostics(); break;
    case UiPage::Modules: draw_modules(); break;
    case UiPage::Notifications: draw_notifications(); break;
    case UiPage::Settings: draw_settings(); break;
    case UiPage::ThemeEditor:draw_theme_editor();break;
    case UiPage::Generic:draw_generic();break;
    case UiPage::Zephyr:draw_zephyr();break;
    default: break;
    }
}

void UiHost::draw_toast() {
    if(!toast_until_ || GetTickCount64() >= toast_until_ || latest_toast_.empty()) return;
    float w=std::min(380.f,content_width()),x=width_-padding_-w,y=height_-142.f;
    rectangle({x,y,w,62.f},colors_.surface);
    outline({x,y,w,62.f},colors_.border);
    auto tone=toast_severity_==UiSeverity::Error?colors_.danger:
              toast_severity_==UiSeverity::Warning?colors_.warning:
              toast_severity_==UiSeverity::Success?colors_.success:colors_.accent;
    rectangle({x,y+13.f,3.f,36.f},tone,1.5f);
    icon(10,{x+16.f,y+20.f,22.f,22.f},tone);
    text(latest_toast_,{x+52.f,y+13.f,w-68.f,40.f},1,colors_.text,true);
}

void UiHost::paint() {
    PAINTSTRUCT paint{};
    HDC dc=BeginPaint(window_,&paint);
    if(!ensure_target()) {
        RECT client{};GetClientRect(window_,&client);
        FillRect(dc,&client,GetSysColorBrush(COLOR_WINDOW));
        SetTextColor(dc,GetSysColor(COLOR_WINDOWTEXT));SetBkMode(dc,TRANSPARENT);
        auto notice=tr(L"The graphics device is unavailable. Companion will retry when the window redraws.",
                       L"Графическое устройство недоступно. Companion повторит попытку при обновлении окна.");
        RECT message_rect{24,24,client.right-24,client.bottom-24};
        DrawTextW(dc,notice,-1,&message_rect,DT_LEFT|DT_WORDBREAK);
        EndPaint(window_,&paint);
        return;
    }
    target_->BeginDraw();
    target_->SetTransform(D2D1::Matrix3x2F::Identity());
    target_->Clear(colors_.background);
    draw_sidebar();
    draw_header();
    target_->PushAxisAlignedClip(D2D1::RectF(sidebar_+1.f,kContentTop,width_,height_-kFooterHeight),D2D1_ANTIALIAS_MODE_ALIASED);
    target_->SetTransform(D2D1::Matrix3x2F::Translation(0.f,-scroll_-kContentShift+(1.f-page_fade_)*3.f));
    draw_page();
    target_->SetTransform(D2D1::Matrix3x2F::Identity());
    target_->PopAxisAlignedClip();
    draw_scrollbar();
    draw_footer();
    if(!shade_open_)draw_toast();
    draw_shade();
    HRESULT result=target_->EndDraw();
    EndPaint(window_,&paint);
    if(result==D2DERR_RECREATE_TARGET) {
        discard_target();
        InvalidateRect(window_,nullptr,FALSE);
    } else if(FAILED(result)) discard_target();
}

void UiHost::draw_scrollbar() {
    const auto track=scroll_track(),thumb=scroll_thumb();
    if(track.h<=0.f||thumb.h<=0.f)return;
    // The hit lane stays entirely inside existing right padding. Native
    // controls and the WebView use content_width(), so none overlap this lane.
    const float rail_width=high_contrast_?2.f:1.f;
    rectangle({track.x+(track.w-rail_width)/2.f,track.y,rail_width,track.h},colors_.border);
    const float thumb_width=std::min(track.w,high_contrast_?10.f:(scroll_hot_||scroll_dragging_)?8.f:6.f);
    rectangle({thumb.x+(thumb.w-thumb_width)/2.f,thumb.y,thumb_width,thumb.h},
        scroll_dragging_||scroll_hot_?colors_.accent:colors_.muted,thumb_width/2.f);
}

bool UiHost::draw_button(const DRAWITEMSTRUCT& item) {
    const auto* c=control_info(static_cast<int>(item.CtlID));
    if(!c||!factory_||!write_)return false;
    if(!control_target_){
        auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),dpi_,dpi_);
        if(FAILED(factory_->CreateDCRenderTarget(&properties,&control_target_)))return false;
        if(FAILED(control_target_->CreateSolidColorBrush(colors_.text,&control_brush_))){clear_icon_cache();return false;}
    }
    control_target_->SetDpi(dpi_,dpi_);
    if(FAILED(control_target_->BindDC(item.hDC,&item.rcItem))){clear_icon_cache();return false;}
    const float width=static_cast<float>(item.rcItem.right-item.rcItem.left)/scale_;
    const float height=static_cast<float>(item.rcItem.bottom-item.rcItem.top)/scale_;
    const bool nav=c->kind==ControlKind::Nav,root=root_control(c->id),quick=quick_control(c->id);
    const bool chrome=c->kind==ControlKind::Chrome,check=c->kind==ControlKind::Check;
    const auto* active_route=exui_current(&router_,&registry_);
    const bool selected=nav&&(root?c->id==kSectionBase+static_cast<int>(nav_section_):
        c->id>=kNavBase&&c->id<kNavBase+static_cast<int>(middle_count_)&&middle_routes_[static_cast<unsigned>(c->id-kNavBase)]==(inspecting_?preview_route_:active_route)) ||
        (c->id>=kShadeBase&&c->id<kShadeBase+4&&static_cast<unsigned>(c->id-kShadeBase)==shade_section_);
    const bool disabled=(item.itemState&ODS_DISABLED)!=0,pressed=(item.itemState&ODS_SELECTED)!=0;
    const float hover=hover_[c->id];
    auto background=root||chrome?colors_.sidebar:(nav||quick)?colors_.surface:colors_.background;
    auto fill=background,ink=disabled?colors_.disabled_text:colors_.text;
    if(selected){fill=root?background:colors_.lavender;ink=colors_.accent;}
    else if(!disabled)fill=blend(background,colors_.lavender,hover*.85f);
    if(pressed&&!disabled)fill=blend(fill,colors_.text,.1f);
    if(!disabled&&c->kind==ControlKind::Primary)ink=colors_.accent;
    if(!disabled&&c->kind==ControlKind::Danger)ink=colors_.danger;
    control_target_->BeginDraw();control_target_->SetTransform(D2D1::Matrix3x2F::Identity());
    control_target_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    control_target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    control_target_->Clear(fill);
    const auto rect=[&](Box box,D2D1_COLOR_F color_value,float radius=0.f){
        if(box.w<=0.f||box.h<=0.f)return;
        control_brush_->SetColor(color_value);
        if(radius>0&&!high_contrast_)control_target_->FillRoundedRectangle(D2D1::RoundedRect(box.rect(),radius,radius),control_brush_);
        else control_target_->FillRectangle(box.rect(),control_brush_);
    };
    const auto label=[&](std::wstring_view value,Box box,unsigned font,D2D1_COLOR_F color_value,bool wrap=false,DWRITE_TEXT_ALIGNMENT align=DWRITE_TEXT_ALIGNMENT_LEADING){
        if(value.empty()||box.w<=0.f||box.h<=0.f)return;
        auto* format=formats_[font];if(!format)return;
        format->SetTextAlignment(align);format->SetWordWrapping(wrap?DWRITE_WORD_WRAPPING_WRAP:DWRITE_WORD_WRAPPING_NO_WRAP);
        control_brush_->SetColor(color_value);
        control_target_->DrawText(value.data(),static_cast<UINT32>(value.size()),format,box.rect(),control_brush_,D2D1_DRAW_TEXT_OPTIONS_CLIP);
    };
    const auto vector=[&](exv_id id,Box box){vectors_.Draw(control_target_,id,box.rect(),ink,control_brush_);};
    std::wstring value=control_text(c->id);
    if(c->kind==ControlKind::Combo){
        const auto index=item.CtlType==ODT_COMBOBOX?static_cast<LRESULT>(item.itemID):SendMessageW(c->hwnd,CB_GETCURSEL,0,0);
        const auto length=SendMessageW(c->hwnd,CB_GETLBTEXTLEN,index,0);
        if(index>=0&&length>=0&&length<65536){value.resize(static_cast<std::size_t>(length)+1);SendMessageW(c->hwnd,CB_GETLBTEXT,index,reinterpret_cast<LPARAM>(value.data()));value.resize(static_cast<std::size_t>(length));}
        else value=tr(L"Choose an option",L"Выберите значение");
    }
    if(selected)rect({0.f,6.f,3.f,std::max(1.f,height-12.f)},colors_.accent);
    if(c->kind==ControlKind::Combo){
        if(item.CtlType==ODT_COMBOBOX&&pressed)rect({0.f,0.f,width,height},colors_.lavender);
        label(value,{10.f,std::max(2.f,(height-19.f)/2.f),width-(item.CtlType==ODT_COMBOBOX?20.f:42.f),22.f},1,ink);
        if(item.CtlType!=ODT_COMBOBOX)vector(EXV_CHEVRON_DOWN,{width-28.f,(height-18.f)/2.f,18.f,18.f});
        rect({8.f,height-1.f,std::max(1.f,width-16.f),1.f},colors_.border);
    }else if(c->kind==ControlKind::Slider){
        const auto low=SendMessageW(c->hwnd,TBM_GETRANGEMIN,0,0),high=SendMessageW(c->hwnd,TBM_GETRANGEMAX,0,0);
        const auto value_number=SendMessageW(c->hwnd,TBM_GETPOS,0,0);
        const float ratio=high>low?std::clamp(static_cast<float>(value_number-low)/static_cast<float>(high-low),0.f,1.f):0.f;
        rect({12.f,height/2.f-2.f,width-24.f,4.f},colors_.border,2.f);
        rect({12.f,height/2.f-2.f,(width-24.f)*ratio,4.f},disabled?colors_.disabled_text:colors_.accent,2.f);
        control_brush_->SetColor(disabled?colors_.disabled_text:colors_.accent);
        control_target_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(12.f+(width-24.f)*ratio,height/2.f),7.f,7.f),control_brush_);
    }else if(chrome){
        if(c->id==kHeaderStatus){
            SYSTEMTIME time{};GetLocalTime(&time);wchar_t clock[16]{};swprintf(clock,std::size(clock),L"%02u:%02u",static_cast<unsigned>(time.wHour),static_cast<unsigned>(time.wMinute));
            const auto voltage=state_.battery_voltage_v?number(*state_.battery_voltage_v,2)+L" V":L"— V";
            const auto temperature=state_.temperature_c?number(*state_.temperature_c,1)+L"°":L"— °";
            if(width<230.f) {
                // On a very small work area, text takes priority over duplicate
                // icons. All four readings still fit in 176 DIP; never overlap
                // the clock or clip a neighbouring field. Native Name stays full.
                float x=2.f;
                if(width>=176.f){label(state_.battery_percent?number(*state_.battery_percent)+L"%":L"— %",{x,7.f,28.f,20.f},0,ink);x+=32.f;}
                if(width>=48.f){label(voltage,{x,7.f,44.f,20.f},0,state_.battery_voltage_v?ink:colors_.muted);x+=50.f;}
                if(width>=96.f){label(temperature,{x,7.f,42.f,20.f},0,state_.temperature_c?ink:colors_.muted);x+=48.f;}
                if(width>=146.f)label(clock,{x,7.f,44.f,20.f},0,colors_.muted);
            } else {
            const bool compact=width<265.f;
            vector(EXV_BATTERY,{2.f,5.f,20.f,20.f});
            label(state_.battery_percent?number(*state_.battery_percent)+L"%":L"—",{26.f,7.f,42.f,20.f},0,ink);
            label(voltage,
                {compact?68.f:80.f,7.f,42.f,20.f},0,state_.battery_voltage_v?ink:colors_.muted);
            vector(EXV_TEMPERATURE,{compact?110.f:140.f,5.f,20.f,20.f});
            label(state_.temperature_c?number(*state_.temperature_c,1)+L"°":L"—",{compact?134.f:164.f,7.f,48.f,20.f},0,ink);
            label(clock,{width-46.f,7.f,46.f,20.f},0,colors_.muted);
            }
        }
        else if(c->id==kHeaderZephyr)vector(EXV_BRAND_ZEPHYR,{(width-23.f)/2.f,(height-23.f)/2.f,23.f,23.f});
        else if(c->id==kHeaderWifi||c->id==kHeaderBluetooth||c->id==kHeaderIpmi){
            ink=c->id==kHeaderIpmi&&state_.gateway_mode&&state_.connection==UiConnection::Connected?colors_.accent:colors_.muted;
            vector(c->id==kHeaderWifi?EXV_WIFI:c->id==kHeaderBluetooth?EXV_BLUETOOTH:EXV_IPMI,{(width-20.f)/2.f,(height-20.f)/2.f,20.f,20.f});
        }
        else if(c->id==kWindowBack)vector(EXV_BACK,{(width-18.f)/2.f,(height-18.f)/2.f,18.f,18.f});
        else if(c->id==kWindowClose)vector(EXV_CLOSE,{(width-18.f)/2.f,(height-18.f)/2.f,18.f,18.f});
        else if(c->id==kWindowMinimize)vector(EXV_REMOVE,{(width-18.f)/2.f,(height-18.f)/2.f,18.f,18.f});
        else{
            control_brush_->SetColor(ink);
            const float x=(width-10.f)/2.f,y=(height-10.f)/2.f;
            if(IsZoomed(window_))control_target_->DrawRectangle(D2D1::RectF(x+3.f,y-3.f,x+13.f,y+7.f),control_brush_);
            control_target_->DrawRectangle(D2D1::RectF(x,y,x+10.f,y+10.f),control_brush_);
        }
    }else if(root){
        const bool icon_only=height<58.f;
        const float size=icon_only?std::min(30.f,height-12.f):std::clamp(height-40.f,24.f,52.f);
        const float top=icon_only?(height-size)/2.f:std::max(4.f,(height-size-25.f)/2.f);
        vector(assets::GetVector(navigation_icon(c->id)),{(width-size)/2.f,top,size,size});
        if(!icon_only)label(value,{4.f,top+size+6.f,width-8.f,24.f},0,ink,false,DWRITE_TEXT_ALIGNMENT_CENTER);
    }else if(check){
        const bool checked=SendMessageW(c->hwnd,BM_GETCHECK,0,0)==BST_CHECKED;
        if(c->id==kUpdateRisk){
            const float y=std::max(6.f,(height-20.f)/2.f);
            control_brush_->SetColor(ink);
            control_target_->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(10.f,y,30.f,y+20.f),3.f,3.f),control_brush_,1.5f);
            if(checked)vector(EXV_CHECK,{10.f,y,20.f,20.f});
            label(value,{42.f,5.f,width-52.f,height-10.f},1,ink,true);
        }else{
            const float tw=36.f,th=20.f,tx=width-tw-12.f,ty=(height-th)/2.f;
            rect({tx,ty,tw,th},disabled?colors_.disabled_text:checked?colors_.accent:colors_.muted,th/2.f);
            control_brush_->SetColor(checked?colors_.background:colors_.surface);
            const float center=checked?tx+tw-10.f:tx+10.f;
            control_target_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(center,ty+10.f),7.f,7.f),control_brush_);
            label(value,{10.f,std::max(4.f,(height-18.f)/2.f),std::max(1.f,tx-18.f),height-7.f},0,ink,height>=44.f);
        }
    }else if(c->id>=kShadeBase&&c->id<kShadeBase+4){
        static constexpr exv_id symbols[]{EXV_DEVICE,EXV_VIRTUAL,EXV_CONNECTIONS,EXV_SETTINGS};
        vector(symbols[static_cast<unsigned>(c->id-kShadeBase)],{10.f,(height-24.f)/2.f,24.f,24.f});
        label(value,{44.f,(height-20.f)/2.f,width-52.f,24.f},1,ink);
    }else if(c->id==kShadeClose){vector(EXV_CLOSE,{(width-18.f)/2.f,(height-18.f)/2.f,18.f,18.f});
    }else if(nav){
        vector(assets::GetVector(navigation_icon(c->id)),{10.f,(height-24.f)/2.f,24.f,24.f});
        const auto* route=middle_routes_[static_cast<unsigned>(c->id-kNavBase)];
        if(height>=48.f){
            label(value,{44.f,7.f,width-66.f,19.f},1,ink);
            label(route_short_description(route),{44.f,28.f,width-60.f,18.f},0,disabled?ink:colors_.muted);
        }else label(value,{42.f,(height-17.f)/2.f,width-62.f,20.f},0,ink);
        vector(EXV_CHEVRON_RIGHT,{width-22.f,(height-16.f)/2.f,16.f,16.f});
    }else{
        const auto detail=control_description(c->id);
        label(value,{12.f,detail.empty()?(height-19.f)/2.f:5.f,width-24.f,21.f},1,ink);
        if(!detail.empty()&&height>=38.f)label(detail,{12.f,25.f,width-24.f,height-27.f},0,disabled?ink:colors_.muted);
    }
    if(width>8.f&&height>8.f&&(item.itemState&ODS_FOCUS)&&!(item.itemState&ODS_NOFOCUSRECT)){
        control_brush_->SetColor(colors_.accent);
        control_target_->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(2.f,2.f,width-2.f,height-2.f),3.f,3.f),control_brush_,1.25f);
    }
    const HRESULT result=control_target_->EndDraw();
    if(FAILED(result)){clear_icon_cache();return false;}
    return true;
}

void UiHost::update_window_icons() {
    HICON large=load_brand_icon(instance_,std::max(16,static_cast<int>(32.f*scale_+.5f)));
    HICON small=load_brand_icon(instance_,std::max(16,static_cast<int>(16.f*scale_+.5f)));
    if(!large||!small){if(large)DestroyIcon(large);if(small)DestroyIcon(small);return;}
    HICON previous=icon_,previous_small=small_icon_;icon_=large;small_icon_=small;
    if(window_){
        SetClassLongPtrW(window_,GCLP_HICON,reinterpret_cast<LONG_PTR>(large));
        SetClassLongPtrW(window_,GCLP_HICONSM,reinterpret_cast<LONG_PTR>(small));
        SendMessageW(window_,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(large));
        SendMessageW(window_,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(small));
        if(tray_added_){NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;data.uFlags=NIF_ICON;data.hIcon=small;Shell_NotifyIconW(NIM_MODIFY,&data);}
    }
    if(previous)DestroyIcon(previous);
    if(previous_small)DestroyIcon(previous_small);
}

std::wstring UiHost::edit_text(int id) const {
    HWND hwnd=control(id);
    int length=std::min(GetWindowTextLengthW(hwnd),65535);
    std::wstring value(static_cast<std::size_t>(length)+1,L'\0');
    int copied=GetWindowTextW(hwnd,value.data(),length+1);
    value.resize(static_cast<std::size_t>(std::max(copied,0)));
    return value;
}

std::wstring UiHost::selected_file() const {
    HWND list=control(kFileList);
    int row=ListView_GetNextItem(list,-1,LVNI_SELECTED);
    if(row<0)return {};
    LVITEMW item{};item.mask=LVIF_PARAM;item.iItem=row;
    if(!SendMessageW(list,LVM_GETITEMW,0,reinterpret_cast<LPARAM>(&item)) || item.lParam<0 ||
        static_cast<std::size_t>(item.lParam)>=state_.files.size())return {};
    return state_.files[static_cast<std::size_t>(item.lParam)].path;
}

std::wstring UiHost::selected_module() const {
    HWND list=control(kModuleList);
    int row=ListView_GetNextItem(list,-1,LVNI_SELECTED);
    if(row<0)return {};
    LVITEMW item{};item.mask=LVIF_PARAM;item.iItem=row;
    if(!SendMessageW(list,LVM_GETITEMW,0,reinterpret_cast<LPARAM>(&item)) || item.lParam<0 ||
        static_cast<std::size_t>(item.lParam)>=state_.modules.size())return {};
    return state_.modules[static_cast<std::size_t>(item.lParam)].id;
}

void UiHost::message(const std::wstring& value,bool error) {
    MessageBoxW(window_,value.c_str(),L"Exoboot Companion",MB_OK|(error?MB_ICONERROR:MB_ICONINFORMATION));
}

void UiHost::dispatch(UiAction action,const std::wstring& argument) {
    if(!callbacks_.dispatch)return;
    try{callbacks_.dispatch(action,argument);}
    catch(...){message(tr(L"The operation could not be started. See the operation log for details.",
                         L"Не удалось начать операцию. Подробности доступны в журнале."),true);}
    refresh_snapshot();
}

void UiHost::choose_file(UiAction action,const wchar_t* en,const wchar_t* ru,
                         const std::vector<platform::FileFilter>& filters) {
    std::wstring error;
    auto path=platform::OpenFileDialog(window_,tr(en,ru),filters,error);
    if(path)dispatch(action,*path);
    else if(!error.empty())message(error,true);
}

void UiHost::on_command(int id,int event) {
    if(syncing_)return;
    if(event==EN_CHANGE){
        if(id==kThemeAccent||id==kThemeValue){theme_dirty_=true;++theme_draft_edition_;}
        else if(id==kParameterValue){parameter_dirty_=true;++parameter_draft_edition_;}
        else return;
        layout();InvalidateRect(window_,nullptr,FALSE);return;
    }
    if (event == BN_CLICKED && id >= kSectionBase && id < kSectionBase + static_cast<int>(kSectionCount)) {
        open_section(static_cast<unsigned>(id-kSectionBase));return;
    }
    if(id>=kNavBase&&id<kNavBase+static_cast<int>(middle_count_)&&event==BN_CLICKED){
        if(auto* view=exui_current_view(&router_))view->selected_child=static_cast<uint16_t>(middle_start_+static_cast<unsigned>(id-kNavBase));
        open_route(middle_routes_[static_cast<unsigned>(id-kNavBase)]->id);return;
    }
    if(event==CBN_SELCHANGE&&editing_control_==id)return;
    if(event==CBN_SELCHANGE){
        int index=static_cast<int>(SendMessageW(control(id),CB_GETCURSEL,0,0));
        if(id==kUsbDevices && index>=0 && static_cast<std::size_t>(index)<state_.devices.size())selected_device_=state_.devices[static_cast<std::size_t>(index)].id;
        if(id==kThemeSelect && index>=0 && index<=2)dispatch(UiAction::SetTheme,index==0?L"light":index==1?L"dark":L"system");
        if(id==kLanguageSelect && index>=0 && index<=1)dispatch(UiAction::SetLanguage,index==0?L"en":L"ru");
        if(id==kThemePreset&&index>=0&&static_cast<unsigned>(index)<=kOriginalHues.size()){
            theme_preset_=static_cast<unsigned>(index);theme_dirty_=true;++theme_draft_edition_;layout();InvalidateRect(window_,nullptr,FALSE);
        }
        if(id==kThemeField&&index>=0&&index<EXUI_THEME_FIELD_COUNT){
            theme_field_=static_cast<unsigned>(index);
            ++theme_draft_edition_;
            if(shown_theme_){
                const auto value=rgb_field(theme_field_)?rgb_text(shown_theme_->values[theme_field_]):std::to_wstring(shown_theme_->values[theme_field_]);
                syncing_=true;SetWindowTextW(control(kThemeValue),value.c_str());syncing_=false;
            }
            layout();InvalidateRect(window_,nullptr,FALSE);
        }
        if(id==kParameterChoice){parameter_dirty_=true;++parameter_draft_edition_;layout();InvalidateRect(window_,nullptr,FALSE);}
        return;
    }
    if(event!=BN_CLICKED)return;
    switch(id){
    case kHeaderStatus:if(shade_open_)toggle_shade(false);open_route("exoboot/home");break;
    case kHeaderZephyr:toggle_shade(!shade_open_);break;
    case kShadeClose:toggle_shade(false);break;
    case kShadeBase:case kShadeBase+1:case kShadeBase+2:case kShadeBase+3:select_preview(id);break;
    case kShadeOpen:{
        static constexpr const char* routes[]{"exoboot/device/hardware","exoboot/settings/maintenance/modules","exoboot/connections/remote/ipmi","exoboot/system/companion"};
        const char* route=routes[std::min(3u,shade_section_)];toggle_shade(false);open_route(route);break;
    }
    case kInspectorOpen:if(preview_route_)open_route(preview_route_->id);break;
    case kHeaderWifi:case kHeaderBluetooth:
        local_error_=tr(L"The current interface does not report this radio's state.",L"Текущий интерфейс не передаёт состояние этого радиомодуля.");InvalidateRect(window_,nullptr,FALSE);break;
    case kHeaderIpmi:if(shade_open_)toggle_shade(false);open_route("exoboot/connections/remote/ipmi");break;
    case kWindowBack:navigate(EXUI_INPUT_BACK);break;
    case kWindowMinimize:SendMessageW(window_,WM_SYSCOMMAND,SC_MINIMIZE,0);break;
    case kWindowMaximize:SendMessageW(window_,WM_SYSCOMMAND,IsZoomed(window_)?SC_RESTORE:SC_MAXIMIZE,0);break;
    case kWindowClose:close_window();break;
    case kDashConnect:select_page(UiPage::Connections);break;
    case kDashDiagnostics:select_page(UiPage::Diagnostics);break;
    case kDashRefresh:dispatch(UiAction::RefreshStatus);break;
    case kUsbRefresh:if(!state_.offline_mode)dispatch(UiAction::RefreshDevices);break;
    case kUsbConnect:if(!state_.offline_mode && !selected_device_.empty())dispatch(UiAction::ConnectDevice,selected_device_);break;
    case kDisconnect:dispatch(UiAction::Disconnect);break;
    case kGuestMode:
        if(state_.busy || state_.guest_transition)break;
        dispatch(UiAction::SetGuestMode,SendMessageW(control(id),BM_GETCHECK,0,0)==BST_CHECKED?L"1":L"0");break;
    case kWifiConnect:if(state_.can_wifi){auto value=edit_text(kWifiAddress);dispatch(UiAction::SetWifiEndpoint,value);dispatch(UiAction::ConnectWifi,value);}break;
    case kMeapiCaps:dispatch(UiAction::QueryCapabilities);break;
    case kMeapiStorage:dispatch(UiAction::QueryStorage);break;
    case kMeapiSlots:if(!state_.guest_mode && !state_.guest_transition)dispatch(UiAction::QuerySlots);break;
    case kMeapiTelemetry:case kDiagRefresh:dispatch(UiAction::QueryTelemetry);break;
    case kIpmiOpen:{
        if(state_.guest_mode || state_.guest_transition || (state_.connection==UiConnection::Connected&&!state_.gateway_mode))break;
        std::wstring error;auto value=platform::ParseLoopbackUrl(edit_text(kIpmiAddress),error);
        if(!value)message(error,true);else dispatch(UiAction::OpenIpmi,value->url);
        break;
    }
    case kGatewayConnect:case kIpmiConnect:{
        if(state_.offline_mode||state_.guest_mode||state_.guest_transition||state_.busy)break;
        std::wstring error;const auto url=platform::ParseLoopbackUrl(edit_text(id==kGatewayConnect?kGatewayAddress:kIpmiAddress),error);
        if(!url)message(error,true);else dispatch(UiAction::ConnectGateway,url->url);
        break;
    }
    case kUpdateChoose:choose_file(UiAction::ChooseUpdateArchive,L"Choose an Exoboot archive",L"Выберите архив Exoboot",{{L"ZIP",L"*.zip"}});break;
    case kUpdateCheck:if(!state_.update_archive.empty())dispatch(UiAction::ValidateUpdateArchive,state_.update_archive);break;
    case kUpdateRisk:
        if(state_.busy||state_.guest_mode||state_.guest_transition||!state_.update_validated||
           state_.update_archive.empty()||state_.update_archive_identity.empty())break;
        dispatch(UiAction::SetUpdateRiskAcknowledged,SendMessageW(control(id),BM_GETCHECK,0,0)==BST_CHECKED?L"1":L"0");break;
    case kUpdateInstall:
        if(!state_.offline_mode&&!state_.guest_mode&&!state_.guest_transition&&!state_.busy&&
           state_.connection==UiConnection::Connected&&state_.can_install_update&&state_.update_validated&&state_.update_risk_acknowledged)
            dispatch(UiAction::InstallUpdate,state_.update_archive);
        break;
    case kConsoleThemeRefresh:
        if(!state_.offline_mode&&!state_.guest_mode&&!state_.guest_transition&&!state_.busy&&state_.connection==UiConnection::Connected){
            sync_editors(true);dispatch(UiAction::RefreshTheme);
        }break;
    case kThemePresetApply:
        if(theme_preset_<=kOriginalHues.size())submit_theme(UiAction::PreviewThemePreset,
            theme_preset_?L"hue:"+std::to_wstring(kOriginalHues[theme_preset_-1]):L"obsidian");
        break;
    case kThemeAccentApply:{
        auto value=edit_text(kThemeAccent);if(!value.empty()&&value.front()==L'#')value.erase(value.begin());
        const auto parsed=unsigned_text(value,16);
        if(value.size()!=6||!parsed){message(tr(L"Use a color such as #65CFFF.",L"Введите цвет в формате #65CFFF."),true);break;}
        if(shown_theme_&&(shown_theme_->supported_fields&(UINT64_C(1)<<EXUI_THEME_ACCENT)))submit_theme(UiAction::PreviewThemeAccent,value);
        break;
    }
    case kThemeValueApply:{
        auto value=edit_text(kThemeValue);const bool rgb=rgb_field(theme_field_);
        if(rgb&&!value.empty()&&value.front()==L'#')value.erase(value.begin());
        const auto parsed=unsigned_text(value,rgb?16:10);
        if(!parsed||*parsed>UINT32_MAX||(rgb&&value.size()!=6)||exui_theme_validate(theme_field_,static_cast<uint32_t>(*parsed))!=EXUI_OK){
            message(tr(L"Enter a supported value: colors use #RRGGBB; other fields use an integer.",L"Введите допустимое значение: цвета в формате #RRGGBB, остальные свойства — целым числом."),true);break;
        }
        if(shown_theme_&&(shown_theme_->supported_fields&(UINT64_C(1)<<theme_field_)))
            submit_theme(UiAction::PreviewThemeField,std::to_wstring(theme_field_)+L":"+std::to_wstring(*parsed));
        break;
    }
    case kThemeSave:submit_theme(UiAction::SaveConsoleTheme);break;
    case kThemeCancel:submit_theme(UiAction::CancelConsoleTheme);break;
    case kThemeRestore:submit_theme(UiAction::RestoreConsoleTheme);break;
    case kParameterRead:if(!state_.busy)read_parameter();break;
    case kParameterToggle:parameter_dirty_=true;++parameter_draft_edition_;layout();InvalidateRect(window_,nullptr,FALSE);break;
    case kParameterApply:submit_parameter();break;
    case kKeyImport:
        if(state_.offline_mode || state_.guest_mode || state_.guest_transition)break;
        choose_file(UiAction::ImportPairingKey,L"Import an existing 32-byte administrator key",L"Импортируйте существующий 32-байтовый ключ администратора",
        {{tr(L"Key files",L"Файлы ключей"),L"*.key;*.bin"},{tr(L"All files",L"Все файлы"),L"*.*"}});break;
    case kKeyClear:
        if(!state_.offline_mode && !state_.guest_mode && !state_.guest_transition && state_.key_imported && MessageBoxW(window_,tr(L"Remove this PC's saved key? This does not revoke the key on the console.",
            L"Удалить сохранённый ключ с этого ПК? Это не отзывает ключ на консоли."),L"Exoboot Companion",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES)
            dispatch(UiAction::ClearPairingKey);
        break;
    case kBootRefresh:if(state_.can_boot)dispatch(UiAction::RefreshBootProfiles);break;
    case kBootSelect:{
        int index=static_cast<int>(SendMessageW(control(kBootProfiles),CB_GETCURSEL,0,0));
        if(state_.can_boot && index>=0 && static_cast<std::size_t>(index)<state_.boot_profiles.size())dispatch(UiAction::SelectBootProfile,state_.boot_profiles[static_cast<std::size_t>(index)].id);
        break;
    }
    case kFilesRefresh:if(state_.can_files)dispatch(UiAction::RefreshFiles,edit_text(kFilePath));break;
    case kFileDownload:if(state_.can_files){auto file=selected_file();if(!file.empty())dispatch(UiAction::DownloadFile,file);}break;
    case kFileUpload:if(state_.can_files)choose_file(UiAction::UploadFile,L"Choose a file to upload",L"Выберите файл для загрузки",{{tr(L"All files",L"Все файлы"),L"*.*"}});break;
    case kFileDelete:if(state_.can_files){
        auto file=selected_file();
        if(!file.empty() && MessageBoxW(window_,(tr(L"Delete this file from the console?\n\n",L"Удалить этот файл с консоли?\n\n")+file).c_str(),
            L"Exoboot Companion",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES)dispatch(UiAction::DeleteFile,file);
        break;
    }break;
    case kModulesRefresh:if(state_.can_modules)dispatch(UiAction::RefreshModules);break;
    case kModuleInstall:if(state_.can_modules)choose_file(UiAction::InstallModule,L"Choose a supported module package",L"Выберите поддерживаемый пакет модуля",{{L"ZIP",L"*.zip"}});break;
    case kModuleRemove:if(state_.can_modules){auto module=selected_module();if(!module.empty())dispatch(UiAction::RemoveModule,module);}break;
    case kDiagExport:{
        std::wstring error;
        auto path=platform::SaveFileDialog(window_,tr(L"Export diagnostics",L"Экспорт диагностики"),
            L"Exoboot-Diagnostics.txt",L"txt",{{tr(L"Text file",L"Текстовый файл"),L"*.txt"}},error);
        if(path)dispatch(UiAction::ExportDiagnostics,*path);else if(!error.empty())message(error,true);
        break;
    }
    case kNotificationsClear:dispatch(UiAction::ClearNotifications);break;
    case kAutostart:
        if(state_.offline_mode || state_.guest_mode || state_.guest_transition)break;
        dispatch(UiAction::SetAutostart,SendMessageW(control(id),BM_GETCHECK,0,0)==BST_CHECKED?L"1":L"0");break;
    case kReconnect:
        if(state_.guest_mode || state_.guest_transition)break;
        dispatch(UiAction::SetReconnect,SendMessageW(control(id),BM_GETCHECK,0,0)==BST_CHECKED?L"1":L"0");break;
    case kMinimizeTray:dispatch(UiAction::SetMinimizeToTray,SendMessageW(control(id),BM_GETCHECK,0,0)==BST_CHECKED?L"1":L"0");break;
    case kThemeSync:dispatch(UiAction::SetThemeSync,SendMessageW(control(id),BM_GETCHECK,0,0)==BST_CHECKED?L"1":L"0");break;
    default:break;
    }
}

void UiHost::refresh_page() {
    if(state_.busy || state_.guest_transition)return;
    switch(page_){
    case UiPage::Connections:if(!state_.offline_mode)dispatch(UiAction::RefreshDevices);break;
    case UiPage::Meapi:if(state_.can_query)dispatch(UiAction::QueryCapabilities);break;
    case UiPage::Diagnostics:if(state_.can_query)dispatch(UiAction::QueryTelemetry);break;
    case UiPage::Boot:if(state_.can_boot)dispatch(UiAction::RefreshBootProfiles);break;
    case UiPage::Files:if(state_.can_files)dispatch(UiAction::RefreshFiles,edit_text(kFilePath));break;
    case UiPage::Modules:if(state_.can_modules)dispatch(UiAction::RefreshModules);break;
    case UiPage::Generic:read_parameter();break;
    case UiPage::ThemeEditor:
        if(!state_.offline_mode&&!state_.guest_mode&&state_.connection==UiConnection::Connected){sync_editors(true);dispatch(UiAction::RefreshTheme);}break;
    case UiPage::Updates:if(!state_.update_archive.empty())dispatch(UiAction::ValidateUpdateArchive,state_.update_archive);break;
    default:if(state_.can_query&&!state_.offline_mode)dispatch(UiAction::RefreshStatus);break;
    }
}

void UiHost::begin_animation() {
    if(reduce_motion_){page_fade_=1.f;InvalidateRect(window_,nullptr,FALSE);return;}
    if(animating_)return;
    animating_=true;
    QueryPerformanceCounter(&last_frame_);
    SetTimer(window_,kAnimationTimer,16,nullptr);
}

void UiHost::animate() {
    LARGE_INTEGER now{};QueryPerformanceCounter(&now);
    float dt=frequency_.QuadPart?static_cast<float>(now.QuadPart-last_frame_.QuadPart)/static_cast<float>(frequency_.QuadPart):0.016f;
    last_frame_=now;dt=std::clamp(dt,0.f,0.1f);
    bool remaining=false;
    if(page_fade_<1.f){page_fade_=std::min(1.f,page_fade_+dt/(static_cast<float>(std::max(1u,animation_ms_))/1000.f));remaining=page_fade_<1.f;}
    for(auto& [id,value]:hover_){
        float target=id==hot_control_?1.f:0.f;
        float difference=target-value;
        if(std::abs(difference)>0.01f){value+=difference*std::min(1.f,dt*2000.f/static_cast<float>(std::max(1u,animation_ms_)));remaining=true;InvalidateRect(control(id),nullptr,FALSE);}
        else value=target;
    }
    bool visible=IsWindowVisible(window_)&&!IsIconic(window_);
    remaining=remaining||(visible&&state_.busy&&!state_.progress);
    if(visible)InvalidateRect(window_,nullptr,FALSE);
    if(!remaining){KillTimer(window_,kAnimationTimer);animating_=false;}
}

void UiHost::add_tray() {
    if(!window_ || !icon_ || tray_added_)return;
    NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;
    data.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP|NIF_SHOWTIP;
    data.uCallbackMessage=kTrayMessage;data.hIcon=small_icon_?small_icon_:icon_;
    lstrcpynW(data.szTip,L"Exoboot Companion",static_cast<int>(std::size(data.szTip)));
    tray_added_=Shell_NotifyIconW(NIM_ADD,&data)!=FALSE;
    if(tray_added_){data.uVersion=NOTIFYICON_VERSION_4;Shell_NotifyIconW(NIM_SETVERSION,&data);}
}

void UiHost::remove_tray() noexcept {
    if(!tray_added_)return;
    NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;
    Shell_NotifyIconW(NIM_DELETE,&data);tray_added_=false;
}

void UiHost::tray_balloon(const UiRecord& record) {
    if(!tray_added_)return;
    NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window_;data.uID=1;
    data.uFlags=NIF_INFO;
    lstrcpynW(data.szInfoTitle,record.title.c_str(),static_cast<int>(std::size(data.szInfoTitle)));
    lstrcpynW(data.szInfo,record.detail.c_str(),static_cast<int>(std::size(data.szInfo)));
    data.dwInfoFlags=record.severity==UiSeverity::Error?NIIF_ERROR:record.severity==UiSeverity::Warning?NIIF_WARNING:NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY,&data);
}

void UiHost::show_window() {
    ShowWindow(window_,IsIconic(window_)?SW_RESTORE:SW_SHOWNORMAL);
    SetForegroundWindow(window_);
    notify_webview();
    if(state_.busy&&!state_.progress)begin_animation();
}

void UiHost::tray_menu() {
    HMENU menu=CreatePopupMenu();
    if(!menu)return;
    AppendMenuW(menu,MF_STRING,kTrayShow,tr(L"Open Companion",L"Открыть Companion"));
    AppendMenuW(menu,MF_STRING,kTrayConnections,tr(L"Connections",L"Подключения"));
    AppendMenuW(menu,MF_STRING,kTrayNotifications,tr(L"Notifications",L"Уведомления"));
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,kTrayQuit,tr(L"Exit",L"Выход"));
    POINT point{};GetCursorPos(&point);SetForegroundWindow(window_);
    int choice=static_cast<int>(TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,point.x,point.y,window_,nullptr));
    DestroyMenu(menu);PostMessageW(window_,WM_NULL,0,0);
    switch(choice){
    case kTrayShow:show_window();break;
    case kTrayConnections:select_page(UiPage::Connections);show_window();break;
    case kTrayNotifications:select_page(UiPage::Notifications);show_window();break;
    case kTrayQuit:quitting_=true;close_window();break;
    default:break;
    }
}

void UiHost::close_window() {
    if(!quitting_ && state_.minimize_to_tray && tray_added_){
        ShowWindow(window_,SW_HIDE);notify_webview();return;
    }
    quitting_=true;
    notify_webview(true);
    dispatch(UiAction::Quit);
    DestroyWindow(window_);
}

bool UiHost::pre_translate(const MSG& message_value) {
    if(message_value.message!=WM_KEYDOWN&&message_value.message!=WM_SYSKEYDOWN)return false;
    HWND focused=GetFocus();
    const auto* current=control_info(GetDlgCtrlID(focused));
    if(current&&current->hwnd!=focused)current=nullptr;
    if(shade_open_){
        if(message_value.wParam==VK_ESCAPE){toggle_shade(false);return true;}
        if(message_value.wParam==VK_UP||message_value.wParam==VK_DOWN||message_value.wParam==VK_LEFT||message_value.wParam==VK_RIGHT){
            navigate(message_value.wParam==VK_UP?EXUI_INPUT_UP:message_value.wParam==VK_DOWN?EXUI_INPUT_DOWN:message_value.wParam==VK_LEFT?EXUI_INPUT_LEFT:EXUI_INPUT_RIGHT);return true;
        }
        if(message_value.wParam==VK_TAB||message_value.wParam==VK_F6){
            auto ids=column_controls(2);auto found=std::find(ids.begin(),ids.end(),GetDlgCtrlID(focused));
            if(!ids.empty()){const int current_index=found==ids.end()?0:static_cast<int>(found-ids.begin());const int step=(GetKeyState(VK_SHIFT)&0x8000)?-1:1;
                SetFocus(control(ids[static_cast<std::size_t>((current_index+step+static_cast<int>(ids.size()))%static_cast<int>(ids.size()))]));}return true;
        }
        if(message_value.wParam==VK_F5||(GetKeyState(VK_CONTROL)&0x8000))return true;
    }
    if(editing_control_&&message_value.wParam==VK_ESCAPE){finish_control_edit(false);return true;}
    if(current&&(current->kind==ControlKind::Combo||current->kind==ControlKind::Slider)&&message_value.wParam==VK_RETURN){activate_focused();return true;}
    if(message_value.wParam==VK_ESCAPE&&scroll_dragging_){finish_scroll_drag();return true;}
    if(message_value.wParam==VK_F5){refresh_page();return true;}
    if(GetKeyState(VK_CONTROL)&0x8000){
        if(message_value.wParam>='1'&&message_value.wParam<'1'+kSectionCount){
            open_section(static_cast<unsigned>(message_value.wParam-'1'));return true;
        }
        if(message_value.wParam==VK_OEM_COMMA){select_page(UiPage::Settings,true);return true;}
    }
    if((GetKeyState(VK_MENU)&0x8000)&&message_value.wParam==VK_LEFT){navigate(EXUI_INPUT_BACK);return true;}
    const bool native_editor=current&&(current->kind==ControlKind::Edit||current->kind==ControlKind::Combo||
        current->kind==ControlKind::List||current->kind==ControlKind::Slider);
    if((focused==window_||(current&&!native_editor))&&!(GetKeyState(VK_CONTROL)&0x8000)&&!(GetKeyState(VK_MENU)&0x8000)){
        switch(message_value.wParam){
        case VK_PRIOR:finish_scroll_drag();set_scroll(scroll_-viewport_height_*0.8f);return true;
        case VK_NEXT:finish_scroll_drag();set_scroll(scroll_+viewport_height_*0.8f);return true;
        case VK_HOME:finish_scroll_drag();set_scroll(0.f);return true;
        case VK_END:finish_scroll_drag();set_scroll(content_height_);return true;
        default:break;
        }
    }
    if(message_value.wParam==VK_F6){
        const unsigned column=current?(root_control(current->id)?0u:(current->kind==ControlKind::Nav||quick_control(current->id))?1u:2u):2u;
        const int direction=(GetKeyState(VK_SHIFT)&0x8000)?-1:1;
        for(int step=1;step<=3;++step){
            const auto next=static_cast<unsigned>((static_cast<int>(column)+direction*step+6)%3);
            if(next==2||!column_controls(next).empty()){focus_column(next);break;}
        }
        return true;
    }
    // Walk logical controls, including those below the detail viewport. Focus
    // scrolls the requested control into view without activating its action.
    // Leave Tab inside WebView2 to the browser's own accessibility/navigation.
    if(message_value.wParam==VK_TAB&&current){
        auto ids=column_controls(0);
        for(unsigned column=1;column<3;++column){auto extra=column_controls(column);ids.insert(ids.end(),extra.begin(),extra.end());}
        for(int id:{kHeaderZephyr,kWindowBack,kHeaderWifi,kHeaderBluetooth,kHeaderIpmi,kHeaderStatus,
                    kWindowMinimize,kWindowMaximize,kWindowClose})
            if(IsWindowVisible(control(id))&&IsWindowEnabled(control(id)))ids.push_back(id);
        const auto found=std::find(ids.begin(),ids.end(),current->id);
        if(found!=ids.end()&&!ids.empty()){
            const int direction=(GetKeyState(VK_SHIFT)&0x8000)?-1:1;
            const int count=static_cast<int>(ids.size());
            const int next=(static_cast<int>(found-ids.begin())+direction+count)%count;
            focus_control(ids[static_cast<std::size_t>(next)]);return true;
        }
    }
    if(focused==window_&&(message_value.wParam==VK_UP||message_value.wParam==VK_DOWN)){
        navigate(message_value.wParam==VK_UP?EXUI_INPUT_UP:EXUI_INPUT_DOWN);return true;
    }
    return false;
}

LRESULT CALLBACK UiHost::child_procedure(HWND hwnd,UINT message_value,WPARAM wparam,LPARAM lparam,UINT_PTR,DWORD_PTR data) {
    auto* self=reinterpret_cast<UiHost*>(data);
    if (message_value == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, child_procedure, 1);
        return DefSubclassProc(hwnd, message_value, wparam, lparam);
    }
    if (!self) return DefSubclassProc(hwnd, message_value, wparam, lparam);
    int id=GetDlgCtrlID(hwnd);
    try {
    switch(message_value){
    case WM_PAINT:case WM_PRINTCLIENT:{
        const auto* c=self->control_info(id);
        if(c&&c->kind==ControlKind::Combo&&!self->high_contrast_){
            LRESULT result=0;
            if(message_value==WM_PAINT)result=DefSubclassProc(hwnd,message_value,wparam,lparam);
            HDC dc=message_value==WM_PAINT?GetDC(hwnd):reinterpret_cast<HDC>(wparam);
            if(dc){DRAWITEMSTRUCT item{};item.CtlType=ODT_BUTTON;item.CtlID=static_cast<UINT>(id);item.hDC=dc;item.hwndItem=hwnd;GetClientRect(hwnd,&item.rcItem);
                if(!IsWindowEnabled(hwnd))item.itemState|=ODS_DISABLED;
                if(GetFocus()==hwnd)item.itemState|=ODS_FOCUS;
                self->draw_button(item);if(message_value==WM_PAINT)ReleaseDC(hwnd,dc);}
            return result;
        }
        break;
    }
    case WM_KILLFOCUS:if(self->editing_control_==id)self->finish_control_edit(false);break;
    case WM_SETFOCUS:self->select_preview(id);break;
    case WM_MOUSEMOVE:
        self->select_preview(id);
        if(self->hot_control_!=id){
            self->hot_control_=id;self->hover_.try_emplace(id,0.f);self->begin_animation();
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,hwnd,0};TrackMouseEvent(&track);
        }
        break;
    case WM_MOUSELEAVE:
        if(self->hot_control_==id){self->hot_control_=-1;self->begin_animation();}break;
    case WM_GETDLGCODE:
        if (const auto* c = self->control_info(id); c && (c->kind == ControlKind::Nav || quick_control(id)))
            return DefSubclassProc(hwnd,message_value,wparam,lparam)|DLGC_WANTARROWS;
        break;
    case WM_KEYDOWN:
        if(const auto* c = self->control_info(id); c && (c->kind == ControlKind::Nav || quick_control(id)) &&
           (wparam==VK_UP||wparam==VK_DOWN||wparam==VK_LEFT||wparam==VK_RIGHT)){
            self->navigate(wparam==VK_UP?EXUI_INPUT_UP:wparam==VK_DOWN?EXUI_INPUT_DOWN:wparam==VK_LEFT?EXUI_INPUT_LEFT:EXUI_INPUT_RIGHT);return 0;
        }
        break;
    default:break;
    }
    } catch (...) {
        OutputDebugStringW(L"Exoboot Companion: control operation failed.\n");
    }
    return DefSubclassProc(hwnd,message_value,wparam,lparam);
}

LRESULT CALLBACK UiHost::procedure(HWND hwnd,UINT message_value,WPARAM wparam,LPARAM lparam) {
    UiHost* self=reinterpret_cast<UiHost*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(message_value==WM_NCCREATE){
        auto* create=reinterpret_cast<CREATESTRUCTW*>(lparam);
        self=static_cast<UiHost*>(create->lpCreateParams);
        if (!self) return FALSE;
        self->window_=hwnd;
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        // Preserve standard non-client creation, including the window caption
        // used by the title bar, task switching and the window's UIA Name.
        return DefWindowProcW(hwnd,message_value,wparam,lparam);
    }
    if(!self)return DefWindowProcW(hwnd,message_value,wparam,lparam);
    // No C++ exception may cross a Win32 window-procedure boundary.
    try{return self->handle(message_value,wparam,lparam);}
    catch(...){
        OutputDebugStringW(L"Exoboot Companion: UI operation failed.\n");
        return DefWindowProcW(hwnd,message_value,wparam,lparam);
    }
}

LRESULT UiHost::handle(UINT message_value,WPARAM wparam,LPARAM lparam) {
    if(taskbar_created_ && message_value==taskbar_created_){tray_added_=false;add_tray();return 0;}
    switch(message_value){
    case WM_NCHITTEST:{
        const auto ordinary=DefWindowProcW(window_,message_value,wparam,lparam);
        if(ordinary!=HTCLIENT)return ordinary;
        POINT point{GET_X_LPARAM(lparam),GET_Y_LPARAM(lparam)};ScreenToClient(window_,&point);
        const HWND child=ChildWindowFromPointEx(window_,point,CWP_SKIPINVISIBLE|CWP_SKIPTRANSPARENT);
        if(child&&child!=window_)return HTCLIENT;
        return point.y>=0&&point.y<static_cast<LONG>(kStatusHeight*scale_)?HTCAPTION:HTCLIENT;
    }
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:paint();return 0;
    case WM_SIZE:{
        const HWND focused=focused_control_before_resize();
        finish_scroll_drag();
        if(wparam!=SIZE_MINIMIZED){
            if(target_){RECT rect{};GetClientRect(window_,&rect);if(rect.right>0&&rect.bottom>0){
                HRESULT result=target_->Resize(D2D1::SizeU(static_cast<UINT32>(rect.right),static_cast<UINT32>(rect.bottom)));
                if(FAILED(result))discard_target();
            }}
            layout();reveal_focus_after_resize(focused);InvalidateRect(window_,nullptr,FALSE);
            if(control(kWindowMaximize))SetWindowTextW(control(kWindowMaximize),control_text(kWindowMaximize).c_str());
            if(state_.busy&&!state_.progress)begin_animation();
        }else notify_webview();
        return 0;}
    case WM_DPICHANGED:{
        const HWND focused=focused_control_before_resize();
        finish_scroll_drag();
        dpi_=static_cast<float>(HIWORD(wparam));if(dpi_<48.f)dpi_=96.f;scale_=dpi_/96.f;
        update_window_icons();
        if(target_)target_->SetDpi(dpi_,dpi_);
        update_fonts();
        const auto* suggested=reinterpret_cast<const RECT*>(lparam);
        SetWindowPos(window_,nullptr,suggested->left,suggested->top,suggested->right-suggested->left,
                     suggested->bottom-suggested->top,SWP_NOZORDER|SWP_NOACTIVATE);
        layout();reveal_focus_after_resize(focused);InvalidateRect(window_,nullptr,FALSE);return 0;
    }
    case WM_GETMINMAXINFO:{
        auto* limits=reinterpret_cast<MINMAXINFO*>(lparam);
        MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);
        GetMonitorInfoW(MonitorFromWindow(window_,MONITOR_DEFAULTTONEAREST),&monitor);
        int available_width=monitor.rcWork.right-monitor.rcWork.left,available_height=monitor.rcWork.bottom-monitor.rcWork.top;
        limits->ptMinTrackSize.x=std::min(static_cast<LONG>(760.f*scale_),static_cast<LONG>(available_width>0?available_width:760));
        limits->ptMinTrackSize.y=std::min(static_cast<LONG>(540.f*scale_),static_cast<LONG>(available_height>0?available_height:540));
        if(available_width>0&&available_height>0){
            limits->ptMaxPosition={monitor.rcWork.left-monitor.rcMonitor.left,monitor.rcWork.top-monitor.rcMonitor.top};
            limits->ptMaxSize={available_width,available_height};
        }
        return 0;
    }
    case UiStateChangedMessage:refresh_snapshot();return 0;
    case WM_TIMER:
        if(wparam==kPollTimer){refresh_snapshot();SYSTEMTIME time{};GetLocalTime(&time);if(time.wMinute!=clock_minute_){clock_minute_=time.wMinute;SetWindowTextW(control(kHeaderStatus),control_text(kHeaderStatus).c_str());InvalidateRect(control(kHeaderStatus),nullptr,FALSE);RECT bar{0,0,static_cast<LONG>(width_*scale_),static_cast<LONG>(kStatusHeight*scale_)};InvalidateRect(window_,&bar,FALSE);}}else if(wparam==kAnimationTimer)animate();else if(wparam==kGamepadTimer)poll_gamepad();return 0;
    case WM_COMMAND:{
        const auto* source=control_info(LOWORD(wparam));
        const HWND sender=reinterpret_cast<HWND>(lparam);
        // This window has no WM_COMMAND menus or action accelerators. Accept
        // actions only from its own visible, enabled native control; focus and
        // paint notifications never become a command by numeric ID alone.
        if (source && sender==source->hwnd && IsWindowVisible(sender) && IsWindowEnabled(sender))
            on_command(source->id,HIWORD(wparam));
        return 0;
    }
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORBTN:case WM_CTLCOLORLISTBOX:{
        HDC dc=reinterpret_cast<HDC>(wparam);SetTextColor(dc,native_color(colors_.text));
        SetBkColor(dc,native_color(colors_.surface));return reinterpret_cast<LRESULT>(surface_brush_?surface_brush_:GetSysColorBrush(COLOR_WINDOW));
    }
    case WM_MEASUREITEM:{
        auto* measure=reinterpret_cast<MEASUREITEMSTRUCT*>(lparam);
        if(measure&&measure->CtlType==ODT_COMBOBOX){measure->itemHeight=static_cast<UINT>(28.f*scale_);return TRUE;}
        break;
    }
    case WM_DRAWITEM:{
        auto* item=reinterpret_cast<DRAWITEMSTRUCT*>(lparam);
        if(item&&item->CtlType==ODT_COMBOBOX&&control_info(static_cast<int>(item->CtlID)))return draw_button(*item)?TRUE:FALSE;
        break;
    }
    case WM_NOTIFY:{
        auto* notice=reinterpret_cast<NMHDR*>(lparam);
        if (notice->code == NM_CUSTOMDRAW) {
            const auto* c = control_info(static_cast<int>(notice->idFrom));
            if (c && (c->kind == ControlKind::Nav || c->kind == ControlKind::Chrome || c->kind == ControlKind::Primary ||
                      c->kind == ControlKind::Secondary || c->kind == ControlKind::Danger ||
                      ((c->kind==ControlKind::Check||c->kind==ControlKind::Slider) && !high_contrast_))) {
                const auto* custom = reinterpret_cast<const NMCUSTOMDRAW*>(lparam);
                if (custom->dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
                DRAWITEMSTRUCT item{};
                item.CtlType = ODT_BUTTON;
                item.CtlID = static_cast<UINT>(c->id);
                item.itemAction = ODA_DRAWENTIRE;
                item.hwndItem = notice->hwndFrom;
                item.hDC = custom->hdc;
                item.rcItem = custom->rc;
                if (custom->uItemState & CDIS_SELECTED) item.itemState |= ODS_SELECTED;
                if ((custom->uItemState & CDIS_DISABLED) || !IsWindowEnabled(notice->hwndFrom))
                    item.itemState |= ODS_DISABLED;
                if ((custom->uItemState & CDIS_FOCUS) || GetFocus() == notice->hwndFrom)
                    item.itemState |= ODS_FOCUS;
                if (SendMessageW(notice->hwndFrom, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)
                    item.itemState |= ODS_NOFOCUSRECT;
                return draw_button(item)?CDRF_SKIPDEFAULT:CDRF_DODEFAULT;
            }
        }
        if(notice->code==TTN_GETDISPINFOW){
            static thread_local std::wstring tip;
            auto* info=reinterpret_cast<NMTTDISPINFOW*>(lparam);
            int id=GetDlgCtrlID(reinterpret_cast<HWND>(notice->idFrom));
            tip=control_text(id);
            if(id>=kNavBase&&id<kNavBase+static_cast<int>(middle_count_))tip+=L"\n"+route_short_description(middle_routes_[static_cast<unsigned>(id-kNavBase)]);
            else if(!control_description(id).empty())tip+=L"\n"+control_description(id);
            info->lpszText=tip.data();return 0;
        }
        if(notice->idFrom==kFileList && notice->code==NM_DBLCLK && state_.can_files){
            auto selected=selected_file();
            auto file=std::find_if(state_.files.begin(),state_.files.end(),[&](const UiFile& f){return f.path==selected;});
            if(file!=state_.files.end() && file->directory)dispatch(UiAction::RefreshFiles,file->path);
            return 0;
        }
        break;
    }
    case WM_HSCROLL:
        if(reinterpret_cast<HWND>(lparam)==control(kParameterSlider)&&parameter_editable()){
            const auto value=SendMessageW(control(kParameterSlider),TBM_GETPOS,0,0);
            syncing_=true;SetWindowTextW(control(kParameterValue),std::to_wstring(value).c_str());syncing_=false;
            parameter_dirty_=true;++parameter_draft_edition_;InvalidateRect(window_,nullptr,FALSE);
        }return 0;
    case WM_LBUTTONDOWN:{
        if(shade_open_){const auto bounds=shade_bounds();const float x=static_cast<float>(GET_X_LPARAM(lparam))/scale_,y=static_cast<float>(GET_Y_LPARAM(lparam))/scale_;
            if(x<bounds.x||x>bounds.x+bounds.w||y<bounds.y||y>bounds.y+bounds.h)toggle_shade(false);
            return 0;}
        const float x=static_cast<float>(GET_X_LPARAM(lparam))/scale_,y=static_cast<float>(GET_Y_LPARAM(lparam))/scale_;
        const auto track=scroll_track();
        if(!track.contains(x,y))break;
        SetFocus(window_);
        if(auto* view=exui_current_view(&router_))view->focus_region=2;
        const auto thumb=scroll_thumb();
        scroll_hot_=true;
        if(thumb.contains(x,y)){
            scroll_grab_offset_=y-thumb.y;
            SetCapture(window_);scroll_dragging_=GetCapture()==window_;
        }else set_scroll(scroll_+(y<thumb.y?-1.f:1.f)*viewport_height_*0.8f);
        InvalidateRect(window_,nullptr,FALSE);return 0;
    }
    case WM_MOUSEMOVE:{
        const float x=static_cast<float>(GET_X_LPARAM(lparam))/scale_,y=static_cast<float>(GET_Y_LPARAM(lparam))/scale_;
        const auto track=scroll_track();
        if(scroll_dragging_){
            if(GetCapture()!=window_||!(wparam&MK_LBUTTON)){finish_scroll_drag();return 0;}
            const auto thumb=scroll_thumb();
            const float travel=track.h-thumb.h;
            if(travel>0.f)set_scroll(std::clamp((y-scroll_grab_offset_-track.y)/travel,0.f,1.f)*max_scroll());
            return 0;
        }
        const bool hot=track.contains(x,y);
        if(hot!=scroll_hot_){scroll_hot_=hot;InvalidateRect(window_,nullptr,FALSE);}
        if(hot){TRACKMOUSEEVENT tracking{sizeof(tracking),TME_LEAVE,window_,0};TrackMouseEvent(&tracking);}
        return 0;
    }
    case WM_LBUTTONUP:
        if(scroll_dragging_){finish_scroll_drag();return 0;}break;
    case WM_MOUSELEAVE:
        if(scroll_hot_){scroll_hot_=false;InvalidateRect(window_,nullptr,FALSE);}return 0;
    case WM_CAPTURECHANGED:finish_scroll_drag();return 0;
    case WM_CANCELMODE:finish_scroll_drag();break;
    case WM_ACTIVATE:if(LOWORD(wparam)==WA_INACTIVE)finish_scroll_drag();break;
    case WM_MOUSEWHEEL:{
        if(shade_open_)return 0;
        finish_scroll_drag();
        POINT point{GET_X_LPARAM(lparam),GET_Y_LPARAM(lparam)};ScreenToClient(window_,&point);
        const float at=static_cast<float>(point.x)/scale_;
        if(at>=rail_&&at<sidebar_&&middle_total_>middle_count_){
            exui_navigate(&router_,&registry_,GET_WHEEL_DELTA_WPARAM(wparam)>0?EXUI_INPUT_UP:EXUI_INPUT_DOWN);
            sync_navigation();layout();InvalidateRect(window_,nullptr,FALSE);
        }else set_scroll(scroll_-static_cast<float>(GET_WHEEL_DELTA_WPARAM(wparam))*48.f/WHEEL_DELTA);
        return 0;
    }
    case WM_VSCROLL:{
        if(shade_open_)return 0;
        // Keep standard line/page requests useful without creating an OS
        // non-client scrollbar. Thumb movement is owned by the D2D lane above.
        if(lparam)break;
        switch(LOWORD(wparam)){
        case SB_LINEUP:set_scroll(scroll_-38.f);break;case SB_LINEDOWN:set_scroll(scroll_+38.f);break;
        case SB_PAGEUP:set_scroll(scroll_-viewport_height_*0.8f);break;case SB_PAGEDOWN:set_scroll(scroll_+viewport_height_*0.8f);break;
        case SB_TOP:set_scroll(0.f);break;case SB_BOTTOM:set_scroll(content_height_);break;
        default:break;
        }return 0;
    }
    case WM_SETTINGCHANGE:case WM_THEMECHANGED:apply_theme();layout();return 0;
    case WM_SHOWWINDOW:if(!wparam)finish_scroll_drag();notify_webview();break;
    case WM_CLOSE:close_window();return 0;
    case kTrayMessage:{
        UINT event=LOWORD(lparam);
        if(event==WM_LBUTTONUP||event==NIN_SELECT||event==NIN_KEYSELECT)show_window();
        else if(event==WM_CONTEXTMENU||event==WM_RBUTTONUP)tray_menu();
        return 0;
    }
    case WM_QUERYENDSESSION:return TRUE;
    case WM_ENDSESSION:if(wparam){quitting_=true;close_window();}return 0;
    case WM_DESTROY:
        finish_scroll_drag();
        KillTimer(window_,kPollTimer);KillTimer(window_,kAnimationTimer);KillTimer(window_,kGamepadTimer);
        notify_webview(true);remove_tray();PostQuitMessage(0);return 0;
    case WM_NCDESTROY:{
        HWND old_window = window_;
        SetWindowLongPtrW(old_window, GWLP_USERDATA, 0);
        const LRESULT result = DefWindowProcW(old_window, message_value, wparam, lparam);
        window_ = nullptr;
        return result;
    }
    default:break;
    }
    return DefWindowProcW(window_,message_value,wparam,lparam);
}

} // namespace

int RunUi(HINSTANCE instance,int show_command,UiCallbacks callbacks) {
    UiHost host(instance,std::move(callbacks));
    return host.run(show_command);
}

std::uint64_t UiThemeRendererFields() noexcept {
    return EXUI_THEME_COLORS|(UINT64_C(1)<<EXUI_THEME_DARK)|(UINT64_C(1)<<EXUI_THEME_ANIMATION_MS)|
        (UINT64_C(1)<<EXUI_THEME_REDUCED_MOTION)|(UINT64_C(1)<<EXUI_THEME_GRAPH_LINE)|(UINT64_C(1)<<EXUI_THEME_GRAPH_FILL);
}

} // namespace companion
