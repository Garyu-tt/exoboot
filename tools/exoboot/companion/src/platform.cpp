#include "companion/platform.hpp"

#include <bcrypt.h>
#include <commdlg.h>
#include <dpapi.h>
#include <shlobj.h>

#include <algorithm>
#include <climits>
#include <cwctype>
#include <cwchar>
#include <filesystem>
#include <limits>
#include <map>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace companion::platform {
namespace {
constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"ExobootCompanion";
constexpr std::size_t kSettingsLimit = 65536;
constexpr std::size_t kProtectedKeyLimit = 16384;
constexpr std::uint8_t kKeyMagic[]{'E','X','O','K','E','Y','0','1'};

struct DataProfile {
    std::mutex mutex;
    std::wstring offline_name;
    bool directory_accessed{};
};

DataProfile& ProcessDataProfile() {
    static DataProfile profile;
    return profile;
}

class Handle {
public:
    explicit Handle(HANDLE value = INVALID_HANDLE_VALUE) noexcept : value_(value) {}
    ~Handle() { if (value_ != INVALID_HANDLE_VALUE && value_ != nullptr) CloseHandle(value_); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    HANDLE get() const noexcept { return value_; }
    void close() noexcept {
        if (value_ != INVALID_HANDLE_VALUE && value_ != nullptr) CloseHandle(value_);
        value_ = INVALID_HANDLE_VALUE;
    }
private:
    HANDLE value_;
};

class RegistryKey {
public:
    ~RegistryKey() { if (value) RegCloseKey(value); }
    HKEY value{};
};

class LocalBlob {
public:
    ~LocalBlob() {
        if (value.pbData) {
            SecureZeroMemory(value.pbData, value.cbData);
            LocalFree(value.pbData);
        }
    }
    DATA_BLOB value{};
};

std::wstring FileInData(const wchar_t* name) {
    return DataDirectory() + L"\\" + name;
}

std::wstring ExceptionMessage(const std::exception& e) noexcept {
    try { return Utf8ToWide(e.what()); }
    catch (...) { return L"Windows operation failed."; }
}

bool ReadSmallFile(const std::wstring& path, std::size_t limit,
                   std::vector<std::uint8_t>& bytes, DWORD& code) {
    bytes.clear();
    Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (file.get() == INVALID_HANDLE_VALUE) { code = GetLastError(); return false; }
    LARGE_INTEGER length{};
    if (!GetFileSizeEx(file.get(), &length)) { code = GetLastError(); return false; }
    if (length.QuadPart < 0 || static_cast<ULONGLONG>(length.QuadPart) > limit) {
        code = ERROR_FILE_TOO_LARGE;
        return false;
    }
    bytes.resize(static_cast<std::size_t>(length.QuadPart));
    DWORD got{};
    if (!bytes.empty() && !ReadFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &got, nullptr)) {
        code = GetLastError(); bytes.clear(); return false;
    }
    if (got != bytes.size()) { code = ERROR_HANDLE_EOF; bytes.clear(); return false; }
    code = ERROR_SUCCESS;
    return true;
}

bool WriteAtomic(const std::wstring& target, std::span<const std::uint8_t> bytes,
                 std::wstring& error) {
    error.clear();
    if (target.empty() || target.find(L'\0') != std::wstring::npos || bytes.size() > MAXDWORD) {
        error = L"Invalid file name or content size.";
        return false;
    }
    std::array<unsigned char, 8> random{};
    if (BCryptGenRandom(nullptr, random.data(), static_cast<ULONG>(random.size()),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) {
        error = L"Windows could not create a secure temporary file name.";
        return false;
    }
    const wchar_t hex[] = L"0123456789abcdef";
    std::wstring suffix;
    for (const auto byte : random) { suffix += hex[byte >> 4]; suffix += hex[byte & 15]; }
    const std::wstring temporary = target + L".tmp-" + suffix;
    Handle file(CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr));
    if (file.get() == INVALID_HANDLE_VALUE) { error = ErrorMessage(GetLastError()); return false; }
    DWORD written{};
    const bool wrote = bytes.empty() ||
        (WriteFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
         written == bytes.size());
    const DWORD write_error = wrote ? ERROR_SUCCESS : GetLastError();
    const bool flushed = wrote && FlushFileBuffers(file.get());
    const DWORD flush_error = flushed ? ERROR_SUCCESS : GetLastError();
    file.close();
    if (!flushed) {
        DeleteFileW(temporary.c_str());
        error = ErrorMessage(wrote ? flush_error : (write_error ? write_error : ERROR_WRITE_FAULT));
        return false;
    }
    // The temporary and backup files are siblings: replacement never crosses a
    // volume. The backup is required because some documented ReplaceFile error
    // states move the original aside. Never delete recovery files on a failed
    // replacement and never retry over an uncertain result.
    const DWORD attributes = GetFileAttributesW(target.c_str());
    const std::wstring backup = target + L".bak-" + suffix;
    bool replaced_existing = false;
    BOOL moved{};
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        const DWORD missing = GetLastError();
        if (missing != ERROR_FILE_NOT_FOUND && missing != ERROR_PATH_NOT_FOUND) {
            error = ErrorMessage(missing); DeleteFileW(temporary.c_str()); return false;
        }
        moved = MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH);
    } else if ((attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0) {
        error = L"Refusing to replace a directory or redirected file.";
        DeleteFileW(temporary.c_str()); return false;
    } else {
        replaced_existing = true;
        moved = ReplaceFileW(target.c_str(), temporary.c_str(), backup.c_str(), 0, nullptr, nullptr);
    }
    if (!moved) {
        const DWORD code = GetLastError();
        error = ErrorMessage(code);
        if (replaced_existing) {
            error += L" Recovery files, if present, were retained: " + temporary + L"; " + backup;
        } else DeleteFileW(temporary.c_str());
        return false;
    }
    if (replaced_existing) DeleteFileW(backup.c_str());
    return true;
}

int HexDigit(char ch) noexcept {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

std::string EncodeValue(std::wstring_view value) {
    const std::string utf8 = WideToUtf8(value);
    constexpr char hex[] = "0123456789ABCDEF";
    std::string encoded;
    for (const unsigned char byte : utf8) {
        if (byte < 0x20 || byte >= 0x7f || byte == '%' || byte == '=') {
            encoded += '%'; encoded += hex[byte >> 4]; encoded += hex[byte & 15];
        } else encoded += static_cast<char>(byte);
    }
    return encoded;
}

std::wstring DecodeValue(std::string_view text) {
    std::string decoded;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%') {
            if (i + 2 >= text.size() || HexDigit(text[i + 1]) < 0 || HexDigit(text[i + 2]) < 0)
                throw std::runtime_error("Settings contain an invalid escape.");
            const char ch = static_cast<char>((HexDigit(text[i + 1]) << 4) | HexDigit(text[i + 2]));
            if (ch == '\0' || ch == '\n' || ch == '\r')
                throw std::runtime_error("Settings contain an invalid control character.");
            decoded += ch; i += 2;
        } else {
            if (static_cast<unsigned char>(text[i]) < 0x20 || text[i] == 0x7f)
                throw std::runtime_error("Settings contain an invalid control character.");
            decoded += text[i];
        }
    }
    return Utf8ToWide(decoded);
}

std::wstring StartupCommand() { return L"\"" + ExecutablePath() + L"\" --autostart"; }

std::vector<wchar_t> MakeFilters(const std::vector<FileFilter>& filters) {
    std::vector<wchar_t> result;
    const auto add = [&](std::wstring_view value) {
        result.insert(result.end(), value.begin(), value.end()); result.push_back(0);
    };
    for (const auto& filter : filters) {
        if (filter.name.empty() || filter.pattern.empty() ||
            filter.name.find(L'\0') != std::wstring::npos || filter.pattern.find(L'\0') != std::wstring::npos)
            throw std::runtime_error("Invalid file dialog filter.");
        add(filter.name); add(filter.pattern);
    }
    if (result.empty()) { add(L"All files"); add(L"*.*"); }
    result.push_back(0);
    return result;
}

bool HexWide(wchar_t ch) noexcept {
    return (ch >= L'0' && ch <= L'9') || (ch >= L'a' && ch <= L'f') || (ch >= L'A' && ch <= L'F');
}

} // namespace

std::wstring ErrorMessage(DWORD error) {
    if (!error) return L"Operation failed.";
    wchar_t* message{};
    const DWORD count = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error, 0, reinterpret_cast<LPWSTR>(&message), 0, nullptr);
    std::wstring result = count && message ? std::wstring(message, count) : L"Windows error " + std::to_wstring(error);
    if (message) LocalFree(message);
    while (!result.empty() && (result.back() == L'\r' || result.back() == L'\n' || result.back() == L' ')) result.pop_back();
    return result;
}

std::wstring Utf8ToWide(std::string_view text) {
    if (text.empty()) return {};
    if (text.size() > INT_MAX) throw std::length_error("Text is too large.");
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (!size) throw std::runtime_error("Invalid UTF-8 text.");
    std::wstring value(static_cast<std::size_t>(size), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), value.data(), size) != size)
        throw std::runtime_error("UTF-8 conversion failed.");
    return value;
}

std::string WideToUtf8(std::wstring_view text) {
    if (text.empty()) return {};
    if (text.size() > INT_MAX) throw std::length_error("Text is too large.");
    const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (!size) throw std::runtime_error("Invalid Unicode text.");
    std::string value(static_cast<std::size_t>(size), '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), value.data(), size, nullptr, nullptr) != size)
        throw std::runtime_error("Unicode conversion failed.");
    return value;
}

std::wstring ExecutablePath() {
    std::vector<wchar_t> path(512);
    for (;;) {
        SetLastError(ERROR_SUCCESS);
        const DWORD count = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (count == 0) throw std::runtime_error("Cannot locate Exoboot Companion executable.");
        if (count < path.size()) return std::wstring(path.data(), count);
        if (path.size() >= 32768) throw std::runtime_error("Executable path is too long.");
        path.resize(std::min<std::size_t>(32768, path.size() * 2));
    }
}

void ConfigureOfflineProfile(std::wstring_view name) {
    if (name.empty() || name.size() > 64 ||
        !std::all_of(name.begin(), name.end(), [](wchar_t ch) {
            return (ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') ||
                   (ch >= L'0' && ch <= L'9') || ch == L'-';
        }))
        throw std::invalid_argument("Offline profile name must contain 1 to 64 ASCII letters, digits, or hyphens.");
    std::wstring copy(name);
    auto& profile = ProcessDataProfile();
    std::lock_guard lock(profile.mutex);
    if (profile.directory_accessed)
        throw std::logic_error("The data profile cannot change after its first use.");
    profile.offline_name.swap(copy);
}

std::wstring DataDirectory() {
    std::wstring leaf;
    {
        auto& profile = ProcessDataProfile();
        std::lock_guard lock(profile.mutex);
        // Freeze even on a later allocation, known-folder, or filesystem error.
        // Every caller gets an independent snapshot; no view escapes the lock.
        profile.directory_accessed = true;
        leaf = L"ExobootCompanion";
        if (!profile.offline_name.empty()) leaf += L"-QA-" + profile.offline_name;
    }
    PWSTR known{};
    const HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &known);
    if (FAILED(hr) || !known) throw std::runtime_error("Cannot locate Local AppData.");
    std::wstring path(known);
    CoTaskMemFree(known);
    path += L"\\" + leaf;
    if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        throw std::runtime_error("Cannot create Exoboot Companion data directory.");
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0 ||
        (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
        throw std::runtime_error("Exoboot Companion data directory is invalid or redirected.");
    return path;
}

Settings LoadSettings(std::wstring& warning) {
    warning.clear();
    Settings settings;
    try {
        std::vector<std::uint8_t> bytes;
        DWORD code{};
        if (!ReadSmallFile(FileInData(L"settings.ini"), kSettingsLimit, bytes, code)) {
            if (code != ERROR_FILE_NOT_FOUND && code != ERROR_PATH_NOT_FOUND) warning = ErrorMessage(code);
            settings.autostart = IsAutostartEnabled();
            return settings;
        }
        std::string source(bytes.begin(), bytes.end());
        if (source.starts_with("\xEF\xBB\xBF")) source.erase(0, 3);
        std::map<std::string, std::wstring> fields;
        for (std::size_t offset = 0; offset < source.size();) {
            const auto end = source.find('\n', offset);
            const auto stop = end == std::string::npos ? source.size() : end;
            auto line = std::string_view(source).substr(offset, stop - offset);
            offset = stop + 1;
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            if (line.empty() || line.front() == '#') continue;
            const auto equal = line.find('=');
            if (equal == std::string_view::npos || equal == 0) throw std::runtime_error("Invalid settings line.");
            const std::string name(line.substr(0, equal));
            if (fields.contains(name)) throw std::runtime_error("Duplicate settings field.");
            fields.emplace(name, DecodeValue(line.substr(equal + 1)));
        }
        if (fields["format"] != L"1") throw std::runtime_error("Unsupported settings format.");
        const auto string_value = [&](const char* name, const std::wstring& fallback) {
            const auto it = fields.find(name); return it == fields.end() ? fallback : it->second;
        };
        const auto boolean_value = [&](const char* name, bool fallback) {
            const auto it = fields.find(name);
            if (it == fields.end()) return fallback;
            if (it->second == L"1") return true;
            if (it->second == L"0") return false;
            throw std::runtime_error("Invalid boolean setting.");
        };
        const auto theme = string_value("theme", L"dark");
        if (theme == L"light") settings.theme = Theme::Light;
        else if (theme == L"dark") settings.theme = Theme::Dark;
        else if (theme == L"system") settings.theme = Theme::System;
        else throw std::runtime_error("Invalid theme setting.");
        const auto language = string_value("language", L"system");
        if (language == L"en") settings.language = Language::English;
        else if (language == L"ru") settings.language = Language::Russian;
        else if (language != L"system") throw std::runtime_error("Invalid language setting.");
        settings.auto_reconnect = boolean_value("auto_reconnect", true);
        settings.minimize_to_tray = boolean_value("minimize_to_tray", false);
        settings.sync_console_theme = boolean_value("sync_console_theme", true);
        settings.guest_mode = boolean_value("guest_mode", false);
        settings.preferred_device = string_value("preferred_device", L"");
        if (settings.preferred_device.size() > 8192) throw std::runtime_error("Device identifier is too long.");
        std::wstring error;
        const auto url = ParseLoopbackUrl(string_value("ipmi_url", settings.ipmi_url), error);
        if (!url) throw std::runtime_error("Stored IPMI address is not a valid loopback URL.");
        settings.ipmi_url = url->url;
        // The actual Run value wins over an old file after an interrupted save.
        settings.autostart = IsAutostartEnabled();
        return settings;
    } catch (const std::exception& e) {
        warning = ExceptionMessage(e);
        Settings defaults;
        defaults.autostart = IsAutostartEnabled();
        return defaults;
    }
}

bool SaveSettings(const Settings& settings, std::wstring& error) {
    try {
        const auto url = ParseLoopbackUrl(settings.ipmi_url, error);
        if (!url) return false;
        if (settings.preferred_device.size() > 8192 || settings.preferred_device.find_first_of(L"\r\n") != std::wstring::npos ||
            settings.preferred_device.find(L'\0') != std::wstring::npos) {
            error = L"Invalid device identifier."; return false;
        }
        const char* theme = settings.theme == Theme::Dark ? "dark" : settings.theme == Theme::Light ? "light" : "system";
        const char* language = settings.language == Language::Russian ? "ru" : settings.language == Language::English ? "en" : "system";
        const std::string text = std::string("# Exoboot Companion settings; no credentials\r\nformat=1\r\ntheme=") + theme +
            "\r\nlanguage=" + language + "\r\nauto_reconnect=" + (settings.auto_reconnect ? "1" : "0") +
            "\r\nminimize_to_tray=" + (settings.minimize_to_tray ? "1" : "0") +
            "\r\nsync_console_theme=" + (settings.sync_console_theme ? "1" : "0") +
            "\r\nguest_mode=" + (settings.guest_mode ? "1" : "0") +
            "\r\nipmi_url=" + EncodeValue(url->url) + "\r\npreferred_device=" + EncodeValue(settings.preferred_device) + "\r\n";
        return WriteAtomic(FileInData(L"settings.ini"),
            {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()}, error);
    } catch (const std::exception& e) { error = ExceptionMessage(e); return false; }
}

bool SystemUsesDarkTheme() noexcept {
    DWORD value = 1;
    DWORD bytes = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
        RRF_RT_REG_DWORD, nullptr, &value, &bytes) == ERROR_SUCCESS && value == 0;
}

Language SystemLanguage() noexcept {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN ? Language::Russian : Language::English;
}

bool SetAutostart(bool enabled, std::wstring& error) {
    error.clear();
    try {
        RegistryKey key;
        LSTATUS code;
        if (enabled) {
            code = RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0,
                KEY_SET_VALUE, nullptr, &key.value, nullptr);
        } else {
            code = RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &key.value);
            if (code == ERROR_FILE_NOT_FOUND) return true;
        }
        if (code != ERROR_SUCCESS) { error = ErrorMessage(code); return false; }
        if (enabled) {
            const auto command = StartupCommand();
            code = RegSetValueExW(key.value, kRunValue, 0, REG_SZ,
                reinterpret_cast<const BYTE*>(command.c_str()), static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
        } else {
            code = RegDeleteValueW(key.value, kRunValue);
            if (code == ERROR_FILE_NOT_FOUND) code = ERROR_SUCCESS;
        }
        if (code != ERROR_SUCCESS) { error = ErrorMessage(code); return false; }
        return true;
    } catch (const std::exception& e) { error = ExceptionMessage(e); return false; }
}

bool IsAutostartEnabled() noexcept {
    try {
        DWORD bytes{};
        if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ, nullptr, nullptr, &bytes) != ERROR_SUCCESS ||
            bytes < sizeof(wchar_t) || bytes > 131072) return false;
        std::vector<wchar_t> value(bytes / sizeof(wchar_t) + 1, 0);
        if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ, nullptr, value.data(), &bytes) != ERROR_SUCCESS) return false;
        const auto expected = StartupCommand();
        return CompareStringOrdinal(value.data(), -1, expected.c_str(), -1, TRUE) == CSTR_EQUAL;
    } catch (...) { return false; }
}

std::optional<LoopbackUrl> ParseLoopbackUrl(std::wstring_view value, std::wstring& error) {
    error.clear();
    if (value.empty() || value.size() > 4096 || std::any_of(value.begin(), value.end(), [](wchar_t c) {
            return c <= 0x20 || c == 0x7f || c == L'\\';
        })) {
        error = L"Enter an HTTP or HTTPS loopback URL without spaces."; return std::nullopt;
    }
    const auto scheme_end = value.find(L"://");
    if (scheme_end == std::wstring_view::npos) { error = L"An HTTP or HTTPS URL is required."; return std::nullopt; }
    std::wstring scheme(value.substr(0, scheme_end));
    for (auto& ch : scheme) ch = static_cast<wchar_t>(std::towlower(ch));
    if (scheme != L"http" && scheme != L"https") { error = L"Only HTTP and HTTPS are supported."; return std::nullopt; }
    const auto authority_start = scheme_end + 3;
    auto path_start = value.find_first_of(L"/?#", authority_start);
    if (path_start == std::wstring_view::npos) path_start = value.size();
    const auto authority = value.substr(authority_start, path_start - authority_start);
    if (authority.empty() || authority.find(L'@') != std::wstring_view::npos || authority.find(L'%') != std::wstring_view::npos) {
        error = L"IPMI address cannot contain credentials or an encoded host."; return std::nullopt;
    }
    std::wstring host;
    std::wstring_view port_text;
    bool has_port = false;
    if (authority.front() == L'[') {
        const auto close = authority.find(L']');
        if (close == std::wstring_view::npos) { error = L"Invalid IPv6 loopback address."; return std::nullopt; }
        host = std::wstring(authority.substr(0, close + 1));
        if (close + 1 < authority.size()) {
            if (authority[close + 1] != L':') { error = L"Invalid loopback port."; return std::nullopt; }
            port_text = authority.substr(close + 2); has_port = true;
        }
    } else {
        const auto colon = authority.find(L':');
        host = std::wstring(authority.substr(0, colon));
        if (colon != std::wstring_view::npos) { port_text = authority.substr(colon + 1); has_port = true; }
    }
    for (auto& ch : host) ch = static_cast<wchar_t>(std::towlower(ch));
    // Canonicalise localhost rather than relying on hosts-file or DNS results.
    if (host == L"localhost") host = L"127.0.0.1";
    if (host != L"127.0.0.1" && host != L"[::1]") {
        error = L"This integration accepts only 127.0.0.1, localhost, or [::1]."; return std::nullopt;
    }
    unsigned port = scheme == L"https" ? 443u : 80u;
    if (has_port) {
        if (port_text.empty() || port_text.size() > 5) { error = L"Invalid loopback port."; return std::nullopt; }
        port = 0;
        for (const auto ch : port_text) {
            if (ch < L'0' || ch > L'9') { error = L"Port must be a number."; return std::nullopt; }
            port = port * 10 + static_cast<unsigned>(ch - L'0');
        }
        if (port == 0 || port > 65535) { error = L"Port must be in the range 1–65535."; return std::nullopt; }
    }
    LoopbackUrl parsed;
    parsed.origin = scheme + L"://" + host + L":" + std::to_wstring(port);
    const auto tail = value.substr(path_start);
    parsed.url = parsed.origin;
    if (tail.empty() || tail.front() != L'/') parsed.url += L'/';
    parsed.url.append(tail);
    return parsed;
}

AdminKey::AdminKey() noexcept { locked_ = VirtualLock(value_.data(), value_.size()) != FALSE; }
AdminKey::~AdminKey() {
    clear();
    if (locked_) VirtualUnlock(value_.data(), value_.size());
}
AdminKey::AdminKey(AdminKey&& other) noexcept : AdminKey() { value_ = other.value_; other.clear(); }
AdminKey& AdminKey::operator=(AdminKey&& other) noexcept {
    if (this != &other) { clear(); value_ = other.value_; other.clear(); }
    return *this;
}
void AdminKey::clear() noexcept { SecureZeroMemory(value_.data(), value_.size()); }

bool ImportAdminKey(const std::wstring& path, std::wstring& error) {
    error.clear();
    try {
        Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
        if (file.get() == INVALID_HANDLE_VALUE) { error = ErrorMessage(GetLastError()); return false; }
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file.get(), &size)) { error = ErrorMessage(GetLastError()); return false; }
        if (size.QuadPart != 32) { error = L"The provisioned key must contain exactly 32 binary bytes."; return false; }
        AdminKey key;
        DWORD read{};
        if (!ReadFile(file.get(), key.writable_bytes().data(), 32, &read, nullptr) || read != 32) {
            error = L"Could not read the complete 32-byte key."; return false;
        }
        DATA_BLOB input{32, key.writable_bytes().data()};
        LocalBlob encrypted;
        if (!CryptProtectData(&input, L"Exoboot Companion MEAPI admin key", nullptr, nullptr, nullptr,
                              CRYPTPROTECT_UI_FORBIDDEN, &encrypted.value)) {
            error = ErrorMessage(GetLastError()); return false;
        }
        if (encrypted.value.cbData > kProtectedKeyLimit - 12) { error = L"Protected credential is unexpectedly large."; return false; }
        std::vector<std::uint8_t> output(std::begin(kKeyMagic), std::end(kKeyMagic));
        const auto count = encrypted.value.cbData;
        for (unsigned i = 0; i < 4; ++i) output.push_back(static_cast<std::uint8_t>((count >> (i * 8)) & 0xffu));
        output.insert(output.end(), encrypted.value.pbData, encrypted.value.pbData + encrypted.value.cbData);
        return WriteAtomic(FileInData(L"admin-key.dpapi"), output, error);
    } catch (const std::exception& e) { error = ExceptionMessage(e); return false; }
}

bool LoadAdminKey(AdminKey& key, std::wstring& error) {
    key.clear(); error.clear();
    try {
        std::vector<std::uint8_t> bytes;
        DWORD code{};
        if (!ReadSmallFile(FileInData(L"admin-key.dpapi"), kProtectedKeyLimit, bytes, code)) {
            // A first run without an imported key is an ordinary state. Keep
            // permission, corruption and other I/O failures visible to callers.
            if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return false;
            error = ErrorMessage(code); return false;
        }
        if (bytes.size() < 12 || !std::equal(std::begin(kKeyMagic), std::end(kKeyMagic), bytes.begin())) {
            error = L"The stored credential has an invalid format."; return false;
        }
        std::uint32_t size{};
        for (unsigned i = 0; i < 4; ++i) size |= static_cast<std::uint32_t>(bytes[8 + i]) << (i * 8);
        if (size != bytes.size() - 12) { error = L"The stored credential is truncated."; return false; }
        DATA_BLOB encrypted{size, bytes.data() + 12};
        LocalBlob decrypted;
        if (!CryptUnprotectData(&encrypted, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &decrypted.value)) {
            error = ErrorMessage(GetLastError()); return false;
        }
        if (decrypted.value.cbData != 32) { error = L"The stored credential is not a 32-byte MEAPI key."; return false; }
        std::copy_n(decrypted.value.pbData, 32, key.writable_bytes().begin());
        return true;
    } catch (const std::exception& e) { error = ExceptionMessage(e); return false; }
}

bool HasAdminKey() noexcept {
    try { AdminKey key; std::wstring ignored; return LoadAdminKey(key, ignored); }
    catch (...) { return false; }
}

bool ClearAdminKey(std::wstring& error) {
    error.clear();
    try {
        if (DeleteFileW(FileInData(L"admin-key.dpapi").c_str())) return true;
        const DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return true;
        error = ErrorMessage(code); return false;
    } catch (const std::exception& e) { error = ExceptionMessage(e); return false; }
}

std::optional<std::wstring> OpenFileDialog(HWND owner, const std::wstring& title,
    const std::vector<FileFilter>& filters, std::wstring& error) {
    error.clear();
    try {
        auto filter = MakeFilters(filters);
        std::vector<wchar_t> buffer(32768, 0);
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = owner;
        dialog.lpstrTitle = title.c_str(); dialog.lpstrFilter = filter.data();
        dialog.lpstrFile = buffer.data(); dialog.nMaxFile = static_cast<DWORD>(buffer.size());
        dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
        if (GetOpenFileNameW(&dialog)) return std::wstring(buffer.data());
        const DWORD code = CommDlgExtendedError();
        if (code) error = L"File dialog failed (" + std::to_wstring(code) + L").";
    } catch (const std::exception& e) { error = ExceptionMessage(e); }
    return std::nullopt;
}

std::optional<std::wstring> SaveFileDialog(HWND owner, const std::wstring& title,
    const std::wstring& suggested_name, const std::wstring& default_extension,
    const std::vector<FileFilter>& filters, std::wstring& error) {
    error.clear();
    try {
        auto filter = MakeFilters(filters);
        std::vector<wchar_t> buffer(32768, 0);
        if (suggested_name.size() >= buffer.size() || suggested_name.find(L'\0') != std::wstring::npos) {
            error = L"Suggested file name is invalid."; return std::nullopt;
        }
        std::copy(suggested_name.begin(), suggested_name.end(), buffer.begin());
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = owner;
        dialog.lpstrTitle = title.c_str(); dialog.lpstrFilter = filter.data();
        dialog.lpstrFile = buffer.data(); dialog.nMaxFile = static_cast<DWORD>(buffer.size());
        dialog.lpstrDefExt = default_extension.empty() ? nullptr : default_extension.c_str();
        dialog.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
        if (GetSaveFileNameW(&dialog)) return std::wstring(buffer.data());
        const DWORD code = CommDlgExtendedError();
        if (code) error = L"File dialog failed (" + std::to_wstring(code) + L").";
    } catch (const std::exception& e) { error = ExceptionMessage(e); }
    return std::nullopt;
}

std::wstring RedactDiagnosticText(std::wstring_view input) {
    constexpr std::size_t max_text = 32768;
    std::wstring text(input.substr(0, max_text));
    for (auto& ch : text) if ((ch < 0x20 && ch != L'\n' && ch != L'\r' && ch != L'\t') || ch == 0x7f) ch = L'?';
    // A raw key is never logged by this module. Defense in depth for caller
    // metadata: remove marked credentials and long key-sized hex sequences.
    std::wstring lower = text;
    for (auto& ch : lower) ch = static_cast<wchar_t>(std::towlower(ch));
    constexpr std::wstring_view markers[]{L"authorization:",L"password=",L"password:",L"token=",L"token:",
        L"secret=",L"secret:",L"key=",L"key:",L"hmac=",L"nonce="};
    for (const auto marker : markers) {
        std::size_t position{};
        while ((position = lower.find(marker, position)) != std::wstring::npos) {
            const auto start = position + marker.size();
            auto end = text.find_first_of(L"\r\n", start);
            if (end == std::wstring::npos) end = text.size();
            for (std::size_t i = start; i < end; ++i) { text[i] = L'*'; lower[i] = L'*'; }
            position = end;
        }
    }
    for (std::size_t i = 0; i < text.size();) {
        if (!HexWide(text[i])) { ++i; continue; }
        const auto start = i;
        while (i < text.size() && HexWide(text[i])) ++i;
        if (i - start >= 64) std::fill(text.begin() + static_cast<std::ptrdiff_t>(start), text.begin() + static_cast<std::ptrdiff_t>(i), L'*');
    }
    for (const auto scheme : {L"http://", L"https://", L"ws://", L"wss://"}) {
        std::size_t offset{};
        while ((offset = lower.find(scheme, offset)) != std::wstring::npos) {
            auto end = text.find_first_of(L" \t\r\n\"<>", offset);
            if (end == std::wstring::npos) end = text.size();
            const auto query = text.find_first_of(L"?#", offset);
            if (query != std::wstring::npos && query < end)
                std::fill(text.begin() + static_cast<std::ptrdiff_t>(query + 1), text.begin() + static_cast<std::ptrdiff_t>(end), L'*');
            offset = end;
        }
    }
    if (input.size() > max_text) text += L"\n[Text truncated]\n";
    return text;
}

bool ExportDiagnostics(const std::wstring& path, std::wstring_view metadata,
    const std::vector<std::wstring>& log_lines, std::wstring& error) {
    try {
        SYSTEMTIME now{}; GetSystemTime(&now);
        wchar_t stamp[64]{};
        std::swprintf(stamp, std::size(stamp), L"%04u-%02u-%02uT%02u:%02u:%02uZ", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
        std::wstring report = L"Exoboot Companion diagnostics\r\nUTC: " + std::wstring(stamp) +
            L"\r\nCredentials are excluded. No console-write operation is performed by this export.\r\n\r\n" +
            RedactDiagnosticText(metadata) + L"\r\n\r\nOperation log\r\n";
        for (const auto& line : log_lines) {
            if (report.size() > 1024 * 1024) { report += L"[Log truncated]\r\n"; break; }
            report += RedactDiagnosticText(line) + L"\r\n";
        }
        const std::string utf8 = WideToUtf8(report);
        return WriteAtomic(path, {reinterpret_cast<const std::uint8_t*>(utf8.data()), utf8.size()}, error);
    } catch (const std::exception& e) { error = ExceptionMessage(e); return false; }
}

} // namespace companion::platform
