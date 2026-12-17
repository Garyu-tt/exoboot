#pragma once
#include "companion/device.hpp"
#include "companion/gateway.hpp"
#include "companion/platform.hpp"
#include "companion/ui.hpp"
#include "companion/webview.hpp"
#include "companion/package.hpp"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <atomic>
#include <chrono>

namespace companion {
class AppServices final {
public:
    explicit AppServices(bool offline=false);
    ~AppServices();
    AppServices(const AppServices&)=delete;
    AppServices& operator=(const AppServices&)=delete;
    UiState snapshot() const;
    void dispatch(UiAction action,const std::wstring& argument);
    void layout_webview(HWND parent,const RECT& bounds,bool visible);
private:
    struct Request { UiAction action;std::wstring argument;std::uint64_t host_epoch{};std::wstring archive_identity; };
    const bool offline_;
    mutable std::mutex mutex_;
    std::condition_variable ready_;
    UiState state_;
    platform::Settings settings_;
    std::deque<Request> queue_;
    bool stopping_{};
    bool manual_disconnect_{};
    std::thread worker_;
    DeviceClient device_;
    GatewayClient gateway_;
    IpmiWebView webview_;
    HWND parent_{};
    RECT web_bounds_{};
    bool web_visible_{};
    std::wstring selected_path_;
    std::uint64_t next_session_epoch_{};
    std::atomic<HWND> notification_window_{};
    exui_theme_replica theme_replica_{};
    exui_wire_capabilities platform_capabilities_{};
    std::uint64_t theme_origin_{},theme_request_{},theme_transaction_{};
    bool theme_probed_{};
    exui_registry feature_registry_{};
    std::string watched_parameter_;
    std::chrono::steady_clock::time_point next_parameter_poll_{};
    std::optional<UpdatePackage> update_candidate_;
    std::optional<AbStatus> observed_ab_;
    std::uint64_t update_ack_session_{};
    std::string update_ack_hash_;
    bool telemetry_probed_{},telemetry_supported_{};
    void clear_update_consent();
    void update_install_gate();
    void install_update(const Request&);
    void refresh_telemetry();
    void reset_theme_session();
    void connect_gateway(const std::wstring&);
    bool interface_connected() const;
    exui_wire_capabilities interface_capabilities();
    exui_theme_snapshot interface_theme_snapshot();
    std::vector<exui_theme_event> interface_theme_events(exui_version);
    exui_theme_event interface_theme_apply(const exui_theme_request&);
    void negotiate_theme();
    void poll_theme();
    void change_theme(const Request&);
    void read_parameter(const std::string&);
    void change_parameter(const Request&);
    std::wstring text(const wchar_t* english,const wchar_t* russian) const;
    void publish(const std::function<void(UiState&)>& change);
    void record(UiSeverity severity,const std::wstring& title,const std::wstring& detail=L"");
    void localize_dependencies();
    void update_theme_state();
    void run();
    void execute(const Request& request);
    void discover();
    void connect(const std::wstring& path,bool reconnect=false);
    void refresh(bool privileged);
    void handle_device_error(const DeviceError& error);
    void persist_settings();
    void load_history();
};
}
