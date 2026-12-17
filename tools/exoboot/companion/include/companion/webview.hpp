#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <functional>
#include <memory>
#include <string>

namespace companion {

enum class WebViewState { Closed, Starting, Ready, MissingRuntime, Error };

// UI-thread-only WebView2 wrapper. Run COM STA + a normal Win32 message loop on
// that thread. Call close() before destroying the parent HWND / uninitializing
// COM. No external browser fallback and no implicit runtime installation.
class IpmiWebView final {
public:
    using StatusCallback = std::function<void(WebViewState, const std::wstring&)>;

    IpmiWebView();
    ~IpmiWebView();
    IpmiWebView(const IpmiWebView&) = delete;
    IpmiWebView& operator=(const IpmiWebView&) = delete;

    // Starts asynchronously. A true return means initialization was accepted,
    // not that the IPMI gateway has connected. Result comes through on_status.
    bool open(HWND parent, const RECT& bounds, const std::wstring& url,
              StatusCallback on_status);
    bool navigate(const std::wstring& url, std::wstring& error);
    void resize(const RECT& bounds) noexcept;
    void show(bool visible) noexcept;
    void focus() noexcept;
    void reload() noexcept;
    void close() noexcept;
    WebViewState state() const noexcept;
    std::wstring status() const;

private:
    struct State;
    std::shared_ptr<State> state_;
};

} // namespace companion
