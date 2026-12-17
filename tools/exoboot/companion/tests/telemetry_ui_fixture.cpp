// SPDX-License-Identifier: GPL-2.0-only
// Test-only GUI fixture. No AppServices, DeviceClient, gateway or console I/O.
#include "companion/ui.hpp"
#include "companion/platform.hpp"
#include "companion/telemetry_view.hpp"
#include <objbase.h>
#include <shellapi.h>
#include <array>
#include <cwchar>
#include <stdexcept>
#include <utility>

namespace {
constexpr UINT_PTR kLifetimeTimer = 0x54454c34;
HWND fixture_window{}; // Set only by this RunUi instance's layout callback.
bool timer_failed{};
void CancelLifetime() noexcept {
    if (fixture_window) KillTimer(fixture_window, kLifetimeTimer);
    fixture_window = nullptr;
}
void CALLBACK Expire(HWND window, UINT, UINT_PTR timer, DWORD) {
    if (!window || window != fixture_window || timer != kLifetimeTimer) return;
    KillTimer(window, timer);
    PostMessageW(window, WM_CLOSE, 0, 0);
}
UINT Number(const wchar_t* text, UINT low, UINT high) {
    if (!text || !*text) throw std::invalid_argument("Missing fixture number");
    UINT value = 0;
    for (; *text; ++text) {
        if (*text < L'0' || *text > L'9') throw std::invalid_argument("Invalid fixture number");
        const auto digit = static_cast<UINT>(*text - L'0');
        if (value > (high - digit) / 10) throw std::invalid_argument("Fixture number exceeds bound");
        value = value * 10 + digit;
    }
    if (value < low) throw std::invalid_argument("Fixture number below bound");
    return value;
}
struct Arguments {
    LPWSTR* values{};
    ~Arguments() { if (values) LocalFree(values); }
};
struct ComLifetime {
    ~ComLifetime() { CancelLifetime(); CoUninitialize(); }
};
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    try {
        Arguments args;
        int count{};
        args.values = CommandLineToArgvW(GetCommandLineW(), &count);
        if (!args.values) return 2;
        bool admitted = false, seen_lifetime = false, seen_age = false;
        UINT lifetime = 60000, age = 0;
        for (int i = 1; i < count; ++i) {
            if (std::wcscmp(args.values[i], L"--synthetic-telemetry") == 0) {
                if (admitted) return 2;
                admitted = true;
            } else if (std::wcscmp(args.values[i], L"--lifetime-ms") == 0) {
                if (seen_lifetime || i + 1 >= count) return 2;
                seen_lifetime = true; lifetime = Number(args.values[++i], 1000, 120000);
            } else if (std::wcscmp(args.values[i], L"--age-ms") == 0) {
                if (seen_age || i + 1 >= count) return 2;
                seen_age = true; age = Number(args.values[++i], 0, 45000);
            } else return 2;
        }
        if (!admitted) return 2; // No profile, COM or window before explicit opt-in.
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
        ComLifetime cleanup;
        companion::platform::ConfigureOfflineProfile(L"TelemetryR04");
        std::wstring warning;
        const auto settings = companion::platform::LoadSettings(warning);

        // This private eligibility model is synthetic; no key is read or owned.
        companion::UiState model;
        model.connection = companion::UiConnection::Connected;
        model.key_imported = true; model.session_epoch = 17; model.revision = 1;
        model.language = settings.language == companion::platform::Language::English
            ? companion::UiLanguage::English : companion::UiLanguage::Russian;
        model.theme = settings.theme == companion::platform::Theme::Light ? companion::UiTheme::Light
            : settings.theme == companion::platform::Theme::System ? companion::UiTheme::System : companion::UiTheme::Dark;
        companion::TelemetrySnapshotV1 source;
        source.device_ms = 45000;
        constexpr std::array<std::int32_t, 9> values{4162, 3900, -250000, -1250, 0, 35, 1020000, 204000, 1600000};
        for (std::size_t i = 0; i < values.size(); ++i)
            source.metrics[i] = {45000 - age, values[i], companion::TelemetryState::Valid};
        model.telemetry_observation = companion::ObservedTelemetryV1{source, GetTickCount64(), 17};
        companion::UiCallbacks callbacks;
        callbacks.snapshot = [&] {
            const auto projection = companion::ProjectTelemetry(model, GetTickCount64());
            companion::UiState visible; // No synthetic owner/session reaches action gates.
            visible.offline_mode = true; visible.connection = companion::UiConnection::Disconnected;
            visible.auto_reconnect = false; visible.sync_console_theme = false;
            visible.theme_sync = companion::UiThemeSync::Disabled;
            visible.language = model.language; visible.theme = model.theme; visible.revision = model.revision;
            visible.status = visible.device_name = L"Synthetic telemetry / no console";
            visible.telemetry = projection.metrics;
            visible.temperature_c = projection.temperature_c;
            visible.battery_voltage_v = projection.battery_voltage_v;
            return visible;
        };
        callbacks.dispatch = [&](companion::UiAction action, const std::wstring& value) {
            if (action == companion::UiAction::SetLanguage && (value == L"ru" || value == L"en")) {
                model.language = value == L"ru" ? companion::UiLanguage::Russian : companion::UiLanguage::English;
                ++model.revision;
            } else if (action == companion::UiAction::SetTheme && (value == L"light" || value == L"dark" || value == L"system")) {
                model.theme = value == L"light" ? companion::UiTheme::Light : value == L"dark" ? companion::UiTheme::Dark : companion::UiTheme::System;
                ++model.revision;
            }
            // Quit is already handled by RunUi's close path. All other actions
            // remain no-ops, including the disabled query/update/export actions.
        };
        callbacks.layout_webview = [lifetime](HWND parent, const RECT&, bool) noexcept {
            if (parent == fixture_window) return;
            CancelLifetime(); fixture_window = parent;
            if (!parent) return;
            if (!SetWindowTextW(parent, L"Exoboot telemetry fixture — SYNTHETIC / NO CONSOLE") ||
                !SetTimer(parent, kLifetimeTimer, lifetime, Expire)) {
                timer_failed = true; PostMessageW(parent, WM_CLOSE, 0, 0);
            }
        };
        const int result = companion::RunUi(instance, show, std::move(callbacks));
        return timer_failed ? 1 : result;
    } catch (...) { return 2; }
}
