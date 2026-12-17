#pragma once

#include "companion/telemetry.hpp"
#include <cstdint>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace companion {

enum class UiPage : unsigned {
    Dashboard, Connections, Meapi, Ipmi, Updates, Pairing,
    Boot, Files, Diagnostics, Modules, Notifications, Settings, Generic, ThemeEditor, Zephyr, Count
};

enum class UiTheme { Light, Dark, System };
enum class UiThemeSync { Disabled, Disconnected, Unsupported, Pending, Synced, Error };
enum class UiLanguage { English, Russian };
enum class UiConnection { Disconnected, Discovering, Connecting, Connected, Error };
enum class UiSeverity { Info, Success, Warning, Error };

// Actions are requests to the application service layer. The UI never constructs
// firmware commands, runs a shell, or performs a console write by itself.
enum class UiAction {
    RefreshDevices, ConnectDevice, ConnectGateway, Disconnect, RefreshStatus,
    QueryCapabilities, QueryStorage, QuerySlots, QueryTelemetry,
    SetWifiEndpoint, ConnectWifi, SetGuestMode, ImportPairingKey, ClearPairingKey,
    ChooseUpdateArchive, ValidateUpdateArchive, InstallUpdate,
    OpenIpmi, RefreshBootProfiles, SelectBootProfile,
    RefreshFiles, DownloadFile, UploadFile, DeleteFile,
    RefreshModules, InstallModule, RemoveModule,
    ExportDiagnostics, ClearNotifications,
    SetTheme, SetThemeSync, RefreshTheme, PreviewThemeAccent, PreviewThemeField,
    PreviewThemePreset, SaveConsoleTheme, CancelConsoleTheme, RestoreConsoleTheme,
    ReadParameter, SetParameter, SetUpdateRiskAcknowledged,
    SetLanguage, SetAutostart, SetReconnect, SetMinimizeToTray,
    Quit
};

struct UiDevice {
    std::wstring id;                 // Stable transport identifier, not a display index.
    std::wstring name;
    std::wstring detail;
    bool operator==(const UiDevice&) const = default;
};

struct UiRecord {
    std::wstring title;
    std::wstring detail;
    std::wstring time;
    UiSeverity severity{UiSeverity::Info};
    bool operator==(const UiRecord&) const = default;
};

struct UiMetric {
    std::wstring label;
    std::wstring value;
    std::wstring unit;
    std::string id; // Stable local row identity; independent of localized labels.
    bool operator==(const UiMetric&) const = default;
};

struct UiChoice {
    std::wstring id;
    std::wstring label;
    std::wstring detail;
    bool operator==(const UiChoice&) const = default;
};

struct UiFile {
    std::wstring path;
    std::wstring name;
    std::optional<std::uint64_t> bytes;
    bool directory{};
    bool operator==(const UiFile&) const = default;
};

// A theme snapshot must originate from a supported firmware interface. RGB
// roles are 24-bit values; session_epoch binds it to the current host session.
// These fields are an integration model, not a new MEAPI command or wire layout.
struct UiConsolePalette {
    std::uint32_t base{}, chrome{}, surface{}, border{}, active{}, accent{}, text{}, muted{};
    std::uint32_t disabled{}, disabled_text{}, deep{}, raised{}, accent_mid{}, accent_dark{};
    bool dark{true};
    std::wstring name;
    std::uint64_t revision{}, session_epoch{};
    bool operator==(const UiConsolePalette&) const = default;
};

// Read-only renderer projection of the shared owner snapshot. These values are
// never loaded from local preferences or saved as a second console theme.
struct UiPlatformTheme {
    std::array<std::uint32_t,30> values{};
    std::uint64_t epoch{},revision{},saved_revision{},supported_fields{},editing_origin{},transaction{};
    bool operator==(const UiPlatformTheme&) const = default;
};
struct UiParameter {
    std::string id;
    std::int64_t number{};
    std::wstring text,status;
    std::uint64_t epoch{},revision{},session_epoch{};
    unsigned type{};
    bool available{},writable{};
    bool operator==(const UiParameter&) const = default;
};

struct UiState {
    bool offline_mode{};            // UI acceptance mode: no console transport actions.
    bool guest_mode{};              // Public observations only; no owner-key access.
    bool guest_transition{};        // Service is retiring/changing the access session.
    bool gateway_mode{};
    std::wstring gateway_note;
    UiTheme theme{UiTheme::Dark};
    bool sync_console_theme{true};
    UiThemeSync theme_sync{UiThemeSync::Disconnected};
    std::optional<UiConsolePalette> console_palette;
    std::wstring theme_sync_note;
    std::optional<UiPlatformTheme> platform_theme;
    std::wstring theme_editor_status;
    std::wstring zephyr_note;
    bool can_edit_theme{}, can_zephyr{}, theme_edit_owned{};
    std::uint64_t theme_write_receipt{},parameter_write_receipt{};
    std::uint32_t platform_capabilities{};
    std::optional<UiParameter> parameter;
    std::uint64_t session_epoch{};
    UiLanguage language{UiLanguage::Russian};
    UiConnection connection{UiConnection::Disconnected};
    std::wstring status;
    std::wstring device_name;
    std::wstring selected_device;
    std::vector<UiDevice> devices;
    std::optional<std::wstring> firmware;
    std::optional<double> battery_percent;
    std::optional<double> battery_voltage_v;
    std::optional<double> temperature_c;
    // Received owner observation, never persisted as a second source of truth.
    // snapshot() derives visible values at the current monotonic host time.
    std::optional<ObservedTelemetryV1> telemetry_observation;
    std::optional<std::wstring> storage;
    std::optional<std::wstring> active_slot;
    std::optional<std::wstring> inactive_slot;
    std::optional<std::wstring> slot_state;
    bool busy{};
    std::wstring operation;
    std::optional<double> progress;  // [0,1] only when the backend has real progress.
    bool auto_reconnect{true};
    bool autostart{};
    bool minimize_to_tray{};
    bool key_imported{};
    bool can_query{false};
    bool can_wifi{false};
    bool can_pairing_tokens{false};
    bool can_boot{false};
    bool can_files{false};
    bool can_modules{false};
    bool can_install_update{false};  // One-shot archive/session-bound manual-risk consent.
    bool update_validated{false};
    bool update_risk_acknowledged{false};
    std::wstring wifi_endpoint;
    std::wstring wifi_note;
    std::wstring ipmi_url{L"http://127.0.0.1:8765/"};
    std::wstring ipmi_status;
    bool ipmi_ready{};
    std::wstring update_archive;
    std::wstring update_archive_identity;
    std::wstring update_result;
    std::wstring update_dependency;
    std::wstring pairing_note;
    std::wstring boot_note;
    std::wstring files_note;
    std::wstring modules_note;
    std::wstring capabilities;
    std::wstring meapi_result;
    std::vector<UiChoice> boot_profiles;
    std::wstring selected_boot_profile;
    std::vector<UiFile> files;
    std::wstring file_path{L"/"};
    std::vector<UiChoice> modules;
    std::vector<UiMetric> telemetry;
    std::vector<double> temperature_history; // Real samples only; empty means no data.
    std::vector<double> latency_history;
    std::vector<UiRecord> notifications;
    std::vector<std::wstring> logs;
    std::uint64_t revision{};
    bool operator==(const UiState&) const = default;
};

} // namespace companion
