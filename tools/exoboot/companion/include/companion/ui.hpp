#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <functional>
#include <string>
#include "companion/ui_model.hpp"

namespace companion {

inline constexpr UINT UiStateChangedMessage = WM_APP + 0x45;

// Dynamic fields actually consumed by the Win32 renderer (shared schema bits).
// The owner may support additional console fields; editing one does not imply
// this desktop renderer can display it. No resource IDs are loaded as paths.
std::uint64_t UiThemeRendererFields() noexcept;

struct UiCallbacks {
    // Called on the UI thread. Return a synchronized copy, never wait for I/O.
    std::function<UiState()> snapshot;
    // Called on the UI thread. Enqueue work and return promptly.
    // Arguments: stable IDs, paths/URLs, "light"/"dark"/"system",
    // "en"/"ru", or "1"/"0" for settings. Pairing accepts a key FILE path,
    // not the key text, so no credential enters a window title or notification.
    // Theme mutations: "<displayed owner epoch>/<displayed revision>|<payload>".
    // Parameter mutations: the same prefix, then "<registered stable id>=<integer>".
    // A stale draft keeps its original displayed version; the UI never rebases
    // or retries a write against a newer owner snapshot automatically.
    std::function<void(UiAction, const std::wstring&)> dispatch;
    // Parent is the main HWND, rect is in client PIXELS. This is a layout-only
    // notification; navigation occurs exclusively after OpenIpmi dispatch.
    // Hide the controller when visible is false. A null parent requests closing
    // the controller before the main HWND is destroyed. Must not throw.
    std::function<void(HWND, const RECT&, bool)> layout_webview;
};

// Main thread must be initialized as a COM STA. Returns the message-loop exit
// code. The host creates and owns its HWND and all D2D/DWrite/UI resources.
int RunUi(HINSTANCE instance, int show_command, UiCallbacks callbacks);

} // namespace companion
