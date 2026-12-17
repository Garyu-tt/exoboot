#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace companion::platform {

enum class Theme { System, Light, Dark };
enum class Language { System, English, Russian };

struct Settings {
    Theme theme{Theme::Dark};
    Language language{Language::System};
    bool auto_reconnect{true};
    bool autostart{false};
    bool minimize_to_tray{false};
    bool sync_console_theme{true};
    bool guest_mode{false};
    std::wstring ipmi_url{L"http://127.0.0.1:8765/"};
    std::wstring preferred_device;
};

// Human-readable Windows error text; no credentials or request bytes are added.
std::wstring ErrorMessage(DWORD error);
std::wstring Utf8ToWide(std::string_view text);
std::string WideToUtf8(std::wstring_view text);
std::wstring ExecutablePath();

// Configure only for an explicitly requested offline QA process, before any
// DataDirectory call. Name is copied and must be 1..64 ASCII letters, digits,
// or hyphens. Invalid names throw std::invalid_argument; configuration after
// the first DataDirectory call throws std::logic_error, even if that call failed.
// This selects only %LOCALAPPDATA%\ExobootCompanion-QA-<name>, never a free path.
void ConfigureOfflineProfile(std::wstring_view name);
// Returns an owned copy. The default remains %LOCALAPPDATA%\ExobootCompanion;
// the selected profile is immutable after the first call, never the CWD.
std::wstring DataDirectory();

// Invalid/missing settings use defaults. A parse or I/O problem is reported in
// warning; the original file is never silently rewritten by LoadSettings.
Settings LoadSettings(std::wstring& warning);
bool SaveSettings(const Settings& settings, std::wstring& error);
bool SystemUsesDarkTheme() noexcept;
Language SystemLanguage() noexcept;

// Call only after an explicit Settings toggle. SaveSettings itself never edits
// the registry. Disabled startup removes only this app's own Run entry.
bool SetAutostart(bool enabled, std::wstring& error);
bool IsAutostartEnabled() noexcept;

struct LoopbackUrl {
    std::wstring url;    // Canonical scheme/host/port + original path/query.
    std::wstring origin; // Scheme, host and effective port only.
};
std::optional<LoopbackUrl> ParseLoopbackUrl(std::wstring_view value,
                                         std::wstring& error);

// Noncopyable key buffer, zeroed on destruction and on failed load. Callers
// should not convert this value to strings or put it into diagnostics.
class AdminKey final {
public:
    AdminKey() noexcept;
    ~AdminKey();
    AdminKey(const AdminKey&) = delete;
    AdminKey& operator=(const AdminKey&) = delete;
    AdminKey(AdminKey&& other) noexcept;
    AdminKey& operator=(AdminKey&& other) noexcept;
    std::span<const std::uint8_t, 32> bytes() const noexcept { return value_; }
    std::span<std::uint8_t, 32> writable_bytes() noexcept { return value_; }
    void clear() noexcept;
private:
    std::array<std::uint8_t, 32> value_{};
    bool locked_{};
};

// Import exactly 32 binary bytes from an owner-provisioned key file. This is
// credential import, not an implementation of firmware pairing/token APIs.
bool ImportAdminKey(const std::wstring& path, std::wstring& error);
// False with an empty error means no credential has been imported yet.
bool LoadAdminKey(AdminKey& key, std::wstring& error);
bool HasAdminKey() noexcept;
bool ClearAdminKey(std::wstring& error);

struct FileFilter { std::wstring name; std::wstring pattern; };
// nullopt with empty error means that the user cancelled the dialog.
std::optional<std::wstring> OpenFileDialog(HWND owner, const std::wstring& title,
    const std::vector<FileFilter>& filters, std::wstring& error);
std::optional<std::wstring> SaveFileDialog(HWND owner, const std::wstring& title,
    const std::wstring& suggested_name, const std::wstring& default_extension,
    const std::vector<FileFilter>& filters, std::wstring& error);

// Writes UTF-8 atomically. Export is user-initiated and never reads the key store.
// All log text receives an additional credential/query-string redaction pass.
bool ExportDiagnostics(const std::wstring& path, std::wstring_view metadata,
    const std::vector<std::wstring>& log_lines, std::wstring& error);
std::wstring RedactDiagnosticText(std::wstring_view text);

} // namespace companion::platform
