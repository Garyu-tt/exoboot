// Use the official generated C vtables. No WRL, ATL, MSVC-only UUID helpers or
// guessed COM layouts are used; this translation unit also works with MinGW.
#define CINTERFACE
#define COBJMACROS
#define CONST_VTABLE
#include "companion/webview.hpp"
#include "companion/platform.hpp"

#include <WebView2.h>
#include <bcrypt.h>
#include <objbase.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <limits>
#include <new>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace companion {
namespace {
// Microsoft.Web.WebView2 1.0.3179.45, official win-x64 native loader.
// The build pins the complete NuGet package in its dependency manifest.
constexpr wchar_t kLoaderHash[] = L"1970ae5e398666304483203dae64f8bc3327811114ae38bb3484ecbce1386b41";
constexpr unsigned kLoaderResource = 101;
constexpr DWORD kMaxLoaderBytes = 8 * 1024 * 1024;

template<class T> void ReleaseCom(T*& object) noexcept {
    if (auto* value = std::exchange(object, nullptr)) value->lpVtbl->Release(value);
}

class TaskString final {
public:
    ~TaskString() { CoTaskMemFree(value); }
    LPWSTR value{};
};

// Deriving from the C interface gives static_cast a well-defined base/derived
// conversion, without relying on object offsets or C++ COM vtable layout.
template<class Interface, class Vtable, class... Args>
class Callback final : public Interface {
public:
    using Action = std::function<HRESULT(Args...)>;
    Callback(const GUID& iid, Action action) : iid_(iid), action_(std::move(action)) { this->lpVtbl = &table_; }

    static HRESULT STDMETHODCALLTYPE QueryInterface(Interface* pointer, REFIID iid, void** result) noexcept {
        if (!result) return E_POINTER;
        *result = nullptr;
        auto* self = static_cast<Callback*>(pointer);
        if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, self->iid_)) {
            *result = static_cast<Interface*>(self); AddRef(pointer); return S_OK;
        }
        return E_NOINTERFACE;
    }
    static ULONG STDMETHODCALLTYPE AddRef(Interface* pointer) noexcept {
        return ++static_cast<Callback*>(pointer)->references_;
    }
    static ULONG STDMETHODCALLTYPE Release(Interface* pointer) noexcept {
        auto* self = static_cast<Callback*>(pointer);
        const auto count = --self->references_;
        if (count == 0) delete self;
        return count;
    }
    static HRESULT STDMETHODCALLTYPE Invoke(Interface* pointer, Args... args) noexcept {
        try {
            // The handler is permitted to remove itself during this call.
            auto action = static_cast<Callback*>(pointer)->action_;
            return action(std::forward<Args>(args)...);
        } catch (...) { return E_FAIL; }
    }
private:
    static inline const Vtable table_{QueryInterface, AddRef, Release, Invoke};
    std::atomic<ULONG> references_{1};
    GUID iid_;
    Action action_;
};

using EnvironmentHandler = Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl, HRESULT, ICoreWebView2Environment*>;
using ControllerHandler = Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl, HRESULT, ICoreWebView2Controller*>;
using NavigationHandler = Callback<ICoreWebView2NavigationStartingEventHandler,
    ICoreWebView2NavigationStartingEventHandlerVtbl, ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*>;
using NavigationCompletedHandler = Callback<ICoreWebView2NavigationCompletedEventHandler,
    ICoreWebView2NavigationCompletedEventHandlerVtbl, ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*>;
using NewWindowHandler = Callback<ICoreWebView2NewWindowRequestedEventHandler,
    ICoreWebView2NewWindowRequestedEventHandlerVtbl, ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs*>;
using PermissionHandler = Callback<ICoreWebView2PermissionRequestedEventHandler,
    ICoreWebView2PermissionRequestedEventHandlerVtbl, ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs*>;
using ResourceHandler = Callback<ICoreWebView2WebResourceRequestedEventHandler,
    ICoreWebView2WebResourceRequestedEventHandlerVtbl, ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs*>;
using ProcessFailedHandler = Callback<ICoreWebView2ProcessFailedEventHandler,
    ICoreWebView2ProcessFailedEventHandlerVtbl, ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs*>;
using DownloadHandler = Callback<ICoreWebView2DownloadStartingEventHandler,
    ICoreWebView2DownloadStartingEventHandlerVtbl, ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs*>;
using ExternalSchemeHandler = Callback<ICoreWebView2LaunchingExternalUriSchemeEventHandler,
    ICoreWebView2LaunchingExternalUriSchemeEventHandlerVtbl, ICoreWebView2*, ICoreWebView2LaunchingExternalUriSchemeEventArgs*>;

template<class Handler, class Action, class Register>
HRESULT RegisterCallback(const GUID& iid, Action action, Register registration) {
    auto* handler = new Handler(iid, std::move(action));
    const HRESULT result = registration(handler);
    handler->lpVtbl->Release(handler);
    return result;
}

std::wstring HresultMessage(HRESULT result) {
    wchar_t hex[16]{};
    std::swprintf(hex, std::size(hex), L"0x%08lx", static_cast<unsigned long>(result));
    return std::wstring(hex) + L" — " + platform::ErrorMessage(static_cast<DWORD>(result));
}

std::wstring Sha256(std::span<const std::uint8_t> bytes) {
    if (bytes.size() > std::numeric_limits<ULONG>::max()) throw std::runtime_error("Loader is too large.");
    BCRYPT_ALG_HANDLE algorithm{};
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        throw std::runtime_error("Cannot initialize loader integrity verification.");
    DWORD length{}, received{};
    NTSTATUS status = BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
        reinterpret_cast<PUCHAR>(&length), sizeof(length), &received, 0);
    BCRYPT_HASH_HANDLE hash{};
    std::vector<UCHAR> object;
    std::array<UCHAR, 32> digest{};
    try {
        if (status >= 0 && received == sizeof(length) && length > 0 && length <= 1024 * 1024) {
            object.resize(length);
            status = BCryptCreateHash(algorithm, &hash, object.data(), length, nullptr, 0, 0);
            if (status >= 0) status = BCryptHashData(hash, const_cast<PUCHAR>(bytes.data()), static_cast<ULONG>(bytes.size()), 0);
            if (status >= 0) status = BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0);
        } else status = static_cast<NTSTATUS>(0xC000000Du);
    } catch (...) {
        if (hash) BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(algorithm, 0);
        throw;
    }
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (status < 0) throw std::runtime_error("Cannot verify the WebView2 loader.");
    constexpr wchar_t hex[] = L"0123456789abcdef";
    std::wstring result;
    for (const auto byte : digest) { result += hex[byte >> 4]; result += hex[byte & 15]; }
    return result;
}

std::wstring CreatePrivateDirectory(const wchar_t* leaf) {
    const auto directory = platform::DataDirectory() + L"\\" + leaf;
    if (!CreateDirectoryW(directory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        throw std::runtime_error("Cannot create WebView2 data directory.");
    const DWORD attributes = GetFileAttributesW(directory.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY) ||
        (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        throw std::runtime_error("WebView2 data directory is invalid or redirected.");
    return directory;
}

// Opens without write/delete sharing and keeps the handle through LoadLibrary
// and the complete WebView lifetime, closing the replacement race after hashing.
HANDLE OpenVerifiedLoader(const std::wstring& path, std::wstring& error) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) { error = platform::ErrorMessage(GetLastError()); return file; }
    try {
        BY_HANDLE_FILE_INFORMATION info{};
        LARGE_INTEGER size{};
        if (!GetFileInformationByHandle(file, &info) || !GetFileSizeEx(file, &size) ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            size.QuadPart <= 0 || size.QuadPart > kMaxLoaderBytes) {
            error = L"WebView2 loader file is invalid or redirected."; CloseHandle(file); return INVALID_HANDLE_VALUE;
        }
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size.QuadPart));
        DWORD received{};
        if (!ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &received, nullptr) || received != bytes.size()) {
            error = L"Cannot read the complete WebView2 loader."; CloseHandle(file); return INVALID_HANDLE_VALUE;
        }
        if (Sha256(bytes) != kLoaderHash) {
            error = L"WebView2 loader integrity check failed. Its bytes differ from the pinned SDK.";
            CloseHandle(file); return INVALID_HANDLE_VALUE;
        }
        return file;
    } catch (...) { CloseHandle(file); throw; }
}

bool ExtractLoader(std::span<const std::uint8_t> bytes, const std::wstring& destination, std::wstring& error) {
    if (bytes.empty() || bytes.size() > kMaxLoaderBytes || Sha256(bytes) != kLoaderHash) {
        error = L"Embedded WebView2 loader does not match the pinned SDK."; return false;
    }
    const DWORD attributes = GetFileAttributesW(destination.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES) return true; // OpenVerifiedLoader performs the real check.
    const DWORD missing = GetLastError();
    if (missing != ERROR_FILE_NOT_FOUND) { error = platform::ErrorMessage(missing); return false; }
    std::array<UCHAR, 8> random{};
    if (BCryptGenRandom(nullptr, random.data(), static_cast<ULONG>(random.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) {
        error = L"Cannot create a private loader cache file."; return false;
    }
    constexpr wchar_t hex[] = L"0123456789abcdef";
    std::wstring temporary = destination + L".tmp-";
    for (const auto byte : random) { temporary += hex[byte >> 4]; temporary += hex[byte & 15]; }
    // CREATE_NEW prevents following a pre-existing file/link. Publish only after
    // flushing the complete bytes, so a crash cannot leave a partial final DLL.
    HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        error = platform::ErrorMessage(code); return false;
    }
    DWORD written{};
    const bool ok = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
                    written == bytes.size() && FlushFileBuffers(file);
    const DWORD code = ok ? ERROR_SUCCESS : GetLastError();
    CloseHandle(file);
    if (!ok) {
        DeleteFileW(temporary.c_str());
        error = platform::ErrorMessage(code ? code : ERROR_WRITE_FAULT); return false;
    }
    if (!MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH)) {
        const DWORD publish_error = GetLastError();
        DeleteFileW(temporary.c_str());
        // Another instance may have published the same hash. Do not overwrite
        // it; OpenVerifiedLoader still checks the actual bytes and file type.
        if (publish_error == ERROR_ALREADY_EXISTS || publish_error == ERROR_FILE_EXISTS) return true;
        error = platform::ErrorMessage(publish_error); return false;
    }
    return true;
}

bool SameOrigin(std::wstring_view url, const std::wstring& allowed) {
    // Settings normalise localhost to a literal before navigation. A redirect
    // to the different browser origin "localhost" is not treated as 127.0.0.1.
    const auto start = url.find(L"://");
    if (start == std::wstring_view::npos) return false;
    auto end = url.find_first_of(L"/:?#", start + 3);
    if (end == std::wstring_view::npos) end = url.size();
    std::wstring host(url.substr(start + 3, end - (start + 3)));
    for (auto& ch : host) ch = static_cast<wchar_t>(std::towlower(ch));
    if (host == L"localhost") return false;
    std::wstring error;
    const auto parsed = platform::ParseLoopbackUrl(url, error);
    return parsed && parsed->origin == allowed;
}

bool ResourceAllowed(std::wstring_view uri, const std::wstring& origin) {
    if (SameOrigin(uri, origin)) return true;
    // Local blobs/data are not external network requests. Screen images may be
    // assembled as blobs by the native Exoboot gateway's browser client.
    if (uri.starts_with(L"blob:")) return SameOrigin(uri.substr(5), origin);
    if (uri.starts_with(L"data:")) return true;
    // WebSocket requests, where surfaced by WebView2, must use the corresponding
    // loopback origin; this does not claim WebView2 is a network firewall.
    if (uri.starts_with(L"ws://")) return SameOrigin(L"http://" + std::wstring(uri.substr(5)), origin);
    if (uri.starts_with(L"wss://")) return SameOrigin(L"https://" + std::wstring(uri.substr(6)), origin);
    return false;
}

} // namespace

struct IpmiWebView::State : std::enable_shared_from_this<IpmiWebView::State> {
    HWND parent{};
    RECT bounds{};
    bool visible{true};
    bool cancelled{};
    DWORD owner_thread{};
    WebViewState current{WebViewState::Closed};
    std::wstring message;
    std::wstring url;
    std::wstring origin;
    StatusCallback callback;
    HMODULE loader{};
    HANDLE loader_file{INVALID_HANDLE_VALUE};
    ICoreWebView2Environment* environment{};
    ICoreWebView2Controller* controller{};
    ICoreWebView2* webview{};
    ICoreWebView2_4* webview4{};
    ICoreWebView2_22* webview22{};
    struct Token { EventRegistrationToken value{}; bool registered{}; };
    Token navigation, frame_navigation, completed, new_window, permission, resource, failed, download, external;

    ~State() {
        cleanup();
        if (loader) FreeLibrary(loader);
        if (loader_file != INVALID_HANDLE_VALUE) CloseHandle(loader_file);
    }

    void notify(WebViewState phase, std::wstring detail) noexcept {
        current = phase;
        message = std::move(detail);
        try { auto report = callback; if (report) report(current, message); } catch (...) {}
    }

    bool active() const noexcept { return !cancelled && parent && IsWindow(parent); }

    void cleanup() noexcept {
        // Removing event handlers breaks state->COM->handler->state cycles.
        if (webview) {
            if (navigation.registered) webview->lpVtbl->remove_NavigationStarting(webview, navigation.value);
            if (frame_navigation.registered) webview->lpVtbl->remove_FrameNavigationStarting(webview, frame_navigation.value);
            if (completed.registered) webview->lpVtbl->remove_NavigationCompleted(webview, completed.value);
            if (new_window.registered) webview->lpVtbl->remove_NewWindowRequested(webview, new_window.value);
            if (permission.registered) webview->lpVtbl->remove_PermissionRequested(webview, permission.value);
            if (resource.registered) webview->lpVtbl->remove_WebResourceRequested(webview, resource.value);
            if (failed.registered) webview->lpVtbl->remove_ProcessFailed(webview, failed.value);
        }
        if (webview4 && download.registered) webview4->lpVtbl->remove_DownloadStarting(webview4, download.value);
        if (webview22 && external.registered) webview22->lpVtbl->remove_LaunchingExternalUriScheme(webview22, external.value);
        navigation.registered = frame_navigation.registered = completed.registered = new_window.registered = false;
        permission.registered = resource.registered = failed.registered = download.registered = external.registered = false;
        ReleaseCom(webview22); ReleaseCom(webview4); ReleaseCom(webview);
        if (controller) controller->lpVtbl->Close(controller);
        ReleaseCom(controller); ReleaseCom(environment);
    }

    void fail(WebViewState phase, const std::wstring& detail) noexcept {
        if (cancelled) return;
        cancelled = true;
        cleanup();
        notify(phase, detail);
    }

    bool check(HRESULT hr, const wchar_t* operation) {
        if (SUCCEEDED(hr)) return true;
        fail(WebViewState::Error, std::wstring(operation) + L": " + HresultMessage(hr));
        return false;
    }

    bool load() {
        const HMODULE executable = GetModuleHandleW(nullptr);
        const HRSRC resource_id = FindResourceW(executable, MAKEINTRESOURCEW(kLoaderResource), MAKEINTRESOURCEW(10));
        std::wstring path;
        std::wstring error;
        if (resource_id) {
            const DWORD size = SizeofResource(executable, resource_id);
            const HGLOBAL resource_data = LoadResource(executable, resource_id);
            const auto* bytes = static_cast<const std::uint8_t*>(resource_data ? LockResource(resource_data) : nullptr);
            if (!bytes || size == 0 || size > kMaxLoaderBytes) {
                fail(WebViewState::Error, L"Embedded WebView2 loader resource is invalid."); return false;
            }
            path = CreatePrivateDirectory(L"Runtime") + L"\\WebView2Loader-" + kLoaderHash + L".dll";
            if (!ExtractLoader({bytes, size}, path, error)) { fail(WebViewState::Error, error); return false; }
        } else {
            const auto exe = platform::ExecutablePath();
            const auto slash = exe.find_last_of(L"\\/");
            if (slash == std::wstring::npos) { fail(WebViewState::Error, L"Cannot locate the application directory."); return false; }
            path = exe.substr(0, slash + 1) + L"WebView2Loader.dll";
        }
        loader_file = OpenVerifiedLoader(path, error);
        if (loader_file == INVALID_HANDLE_VALUE) { fail(WebViewState::Error, L"Cannot load embedded IPMI: " + error); return false; }
        loader = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!loader) { fail(WebViewState::Error, L"Cannot load WebView2Loader.dll: " + platform::ErrorMessage(GetLastError())); return false; }
        return true;
    }

    HRESULT deny_resource(ICoreWebView2WebResourceRequestedEventArgs* args) {
        ICoreWebView2WebResourceResponse* response{};
        HRESULT hr = environment->lpVtbl->CreateWebResourceResponse(environment, nullptr, 403,
            L"Blocked by Exoboot Companion", L"Content-Type: text/plain\r\nCache-Control: no-store\r\nContent-Length: 0", &response);
        if (SUCCEEDED(hr)) hr = args->lpVtbl->put_Response(args, response);
        ReleaseCom(response);
        if (FAILED(hr)) fail(WebViewState::Error, L"Cannot enforce the configured IPMI origin.");
        return hr;
    }

    bool install_handlers() {
        const auto self = shared_from_this();
        auto navigate_guard = [self](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
            if (!args) return E_POINTER;
            const HRESULT blocked = args->lpVtbl->put_Cancel(args, TRUE);
            if (FAILED(blocked)) return blocked;
            TaskString uri;
            const bool allowed = self->active() && SUCCEEDED(args->lpVtbl->get_Uri(args, &uri.value)) &&
                                 uri.value && SameOrigin(uri.value, self->origin);
            return allowed ? args->lpVtbl->put_Cancel(args, FALSE) : S_OK;
        };
        HRESULT hr = RegisterCallback<NavigationHandler>(IID_ICoreWebView2NavigationStartingEventHandler, navigate_guard,
            [&](auto* handler) { return webview->lpVtbl->add_NavigationStarting(webview, handler, &navigation.value); });
        navigation.registered = SUCCEEDED(hr);
        if (!check(hr, L"Navigation policy")) return false;
        hr = RegisterCallback<NavigationHandler>(IID_ICoreWebView2NavigationStartingEventHandler, navigate_guard,
            [&](auto* handler) { return webview->lpVtbl->add_FrameNavigationStarting(webview, handler, &frame_navigation.value); });
        frame_navigation.registered = SUCCEEDED(hr);
        if (!check(hr, L"Frame navigation policy")) return false;

        hr = RegisterCallback<NavigationCompletedHandler>(IID_ICoreWebView2NavigationCompletedEventHandler,
            [self](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                if (!self->active() || !args) return S_OK;
                BOOL success{};
                if (FAILED(args->lpVtbl->get_IsSuccess(args, &success))) return E_FAIL;
                COREWEBVIEW2_WEB_ERROR_STATUS reason = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
                args->lpVtbl->get_WebErrorStatus(args, &reason);
                int http_status{};
                ICoreWebView2NavigationCompletedEventArgs2* newer{};
                if (SUCCEEDED(args->lpVtbl->QueryInterface(args, IID_ICoreWebView2NavigationCompletedEventArgs2,
                    reinterpret_cast<void**>(&newer)))) {
                    newer->lpVtbl->get_HttpStatusCode(newer, &http_status);
                    ReleaseCom(newer);
                }
                if (success && http_status < 400) {
                    self->notify(WebViewState::Ready, L"IPMI page loaded. Console status comes from the configured gateway.");
                } else if (reason != COREWEBVIEW2_WEB_ERROR_STATUS_OPERATION_CANCELED) {
                    self->notify(WebViewState::Error, L"The configured IPMI page could not be loaded (HTTP " +
                        std::to_wstring(http_status) + L", WebView status " + std::to_wstring(static_cast<int>(reason)) + L").");
                }
                return S_OK;
            }, [&](auto* handler) { return webview->lpVtbl->add_NavigationCompleted(webview, handler, &completed.value); });
        completed.registered = SUCCEEDED(hr);
        if (!check(hr, L"IPMI loading status")) return false;

        hr = RegisterCallback<NewWindowHandler>(IID_ICoreWebView2NewWindowRequestedEventHandler,
            [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                return args ? args->lpVtbl->put_Handled(args, TRUE) : E_POINTER;
            }, [&](auto* handler) { return webview->lpVtbl->add_NewWindowRequested(webview, handler, &new_window.value); });
        new_window.registered = SUCCEEDED(hr);
        if (!check(hr, L"Popup policy")) return false;

        hr = RegisterCallback<PermissionHandler>(IID_ICoreWebView2PermissionRequestedEventHandler,
            [](ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* args) -> HRESULT {
                return args ? args->lpVtbl->put_State(args, COREWEBVIEW2_PERMISSION_STATE_DENY) : E_POINTER;
            }, [&](auto* handler) { return webview->lpVtbl->add_PermissionRequested(webview, handler, &permission.value); });
        permission.registered = SUCCEEDED(hr);
        if (!check(hr, L"Web permissions policy")) return false;

        hr = RegisterCallback<DownloadHandler>(IID_ICoreWebView2DownloadStartingEventHandler,
            [](ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* args) -> HRESULT {
                if (!args) return E_POINTER;
                const HRESULT cancelled = args->lpVtbl->put_Cancel(args, TRUE);
                args->lpVtbl->put_Handled(args, TRUE);
                return cancelled;
            }, [&](auto* handler) { return webview4->lpVtbl->add_DownloadStarting(webview4, handler, &download.value); });
        download.registered = SUCCEEDED(hr);
        if (!check(hr, L"Download policy")) return false;

        hr = RegisterCallback<ExternalSchemeHandler>(IID_ICoreWebView2LaunchingExternalUriSchemeEventHandler,
            [](ICoreWebView2*, ICoreWebView2LaunchingExternalUriSchemeEventArgs* args) -> HRESULT {
                return args ? args->lpVtbl->put_Cancel(args, TRUE) : E_POINTER;
            }, [&](auto* handler) { return webview22->lpVtbl->add_LaunchingExternalUriScheme(webview22, handler, &external.value); });
        external.registered = SUCCEEDED(hr);
        if (!check(hr, L"External application policy")) return false;

        hr = RegisterCallback<ResourceHandler>(IID_ICoreWebView2WebResourceRequestedEventHandler,
            [self](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                if (!self->active() || !args || !self->environment) return E_ABORT;
                try {
                    ICoreWebView2WebResourceRequest* request{};
                    TaskString uri;
                    HRESULT code = args->lpVtbl->get_Request(args, &request);
                    if (SUCCEEDED(code) && request) code = request->lpVtbl->get_Uri(request, &uri.value);
                    ReleaseCom(request);
                    if (SUCCEEDED(code) && uri.value && ResourceAllowed(uri.value, self->origin)) return S_OK;
                } catch (...) { /* Default to the explicit denied response. */ }
                return self->deny_resource(args);
            }, [&](auto* handler) { return webview->lpVtbl->add_WebResourceRequested(webview, handler, &resource.value); });
        resource.registered = SUCCEEDED(hr);
        if (!check(hr, L"Resource origin policy")) return false;
        // The source-kind API also covers child documents and workers. The old
        // base-interface filter has documented gaps for iframe requests.
        hr = webview22->lpVtbl->AddWebResourceRequestedFilterWithRequestSourceKinds(webview22, L"*",
            COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL, COREWEBVIEW2_WEB_RESOURCE_REQUEST_SOURCE_KINDS_ALL);
        if (!check(hr, L"Resource origin filter")) return false;

        hr = RegisterCallback<ProcessFailedHandler>(IID_ICoreWebView2ProcessFailedEventHandler,
            [self](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs*) -> HRESULT {
                self->fail(WebViewState::Error, L"The WebView2 process stopped. Open IPMI again to reconnect its page.");
                return S_OK;
            }, [&](auto* handler) { return webview->lpVtbl->add_ProcessFailed(webview, handler, &failed.value); });
        failed.registered = SUCCEEDED(hr);
        return check(hr, L"WebView process status");
    }

    bool configure_controller() {
        HRESULT hr = controller->lpVtbl->get_CoreWebView2(controller, &webview);
        if (!check(SUCCEEDED(hr) && !webview ? E_POINTER : hr, L"Create embedded WebView")) return false;
        hr = webview->lpVtbl->QueryInterface(webview, IID_ICoreWebView2_4, reinterpret_cast<void**>(&webview4));
        if (FAILED(hr) || !webview4) {
            fail(WebViewState::MissingRuntime, L"WebView2 Runtime is too old for the IPMI download policy. Update the Runtime."); return false;
        }
        hr = webview->lpVtbl->QueryInterface(webview, IID_ICoreWebView2_22, reinterpret_cast<void**>(&webview22));
        if (FAILED(hr) || !webview22) {
            fail(WebViewState::MissingRuntime, L"WebView2 Runtime is too old for the IPMI origin policy. Update the Runtime."); return false;
        }
        ICoreWebView2Settings* settings{};
        hr = webview->lpVtbl->get_Settings(webview, &settings);
        if (FAILED(hr) || !settings) {
            ReleaseCom(settings);
            check(FAILED(hr) ? hr : E_POINTER, L"Get WebView settings");
            return false;
        }
        // JavaScript and default confirmation dialogs are used by the existing
        // console.js power controls. Keep those owner confirmations functional;
        // no host-object or web-message bridge to privileged native code exists.
        const std::array<HRESULT, 6> configured{
            settings->lpVtbl->put_IsWebMessageEnabled(settings, FALSE),
            settings->lpVtbl->put_AreHostObjectsAllowed(settings, FALSE),
            settings->lpVtbl->put_AreDefaultScriptDialogsEnabled(settings, TRUE),
            settings->lpVtbl->put_AreDevToolsEnabled(settings, FALSE),
            settings->lpVtbl->put_AreDefaultContextMenusEnabled(settings, FALSE),
            settings->lpVtbl->put_IsStatusBarEnabled(settings, FALSE)
        };
        ReleaseCom(settings);
        for (const auto result : configured) if (!check(result, L"Apply IPMI WebView settings")) return false;
        if (!install_handlers()) return false;
        if (!check(controller->lpVtbl->put_Bounds(controller, bounds), L"Set IPMI bounds")) return false;
        if (!check(controller->lpVtbl->put_IsVisible(controller, visible ? TRUE : FALSE), L"Set IPMI visibility")) return false;
        notify(WebViewState::Starting, L"Loading the configured IPMI page…");
        if (!active()) return false;
        return check(webview->lpVtbl->Navigate(webview, url.c_str()), L"Open IPMI page");
    }

    bool start() {
        if (!load()) return false;
        using VersionFunction = HRESULT (STDAPICALLTYPE*)(PCWSTR, LPWSTR*);
        using CreateFunction = HRESULT (STDAPICALLTYPE*)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*,
            ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);
        const auto get_version = reinterpret_cast<VersionFunction>(GetProcAddress(loader, "GetAvailableCoreWebView2BrowserVersionString"));
        const auto create = reinterpret_cast<CreateFunction>(GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions"));
        if (!get_version || !create) { fail(WebViewState::Error, L"WebView2 loader exports are unavailable."); return false; }
        TaskString version;
        const HRESULT version_result = get_version(nullptr, &version.value);
        if (FAILED(version_result) || !version.value) {
            fail(WebViewState::MissingRuntime,
                L"Microsoft Edge WebView2 Runtime is unavailable. Install the official Runtime to use embedded IPMI. " + HresultMessage(version_result));
            return false;
        }
        const auto self = shared_from_this();
        const auto user_data = CreatePrivateDirectory(L"WebView2");
        notify(WebViewState::Starting, L"Starting embedded IPMI…");
        if (!active()) return false;
        const HRESULT result = RegisterCallback<EnvironmentHandler>(IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
            [self](HRESULT code, ICoreWebView2Environment* created) -> HRESULT {
                if (!self->active()) return S_OK;
                if (FAILED(code) || !created) {
                    self->fail(WebViewState::Error, L"WebView2 environment creation failed: " + HresultMessage(FAILED(code) ? code : E_POINTER));
                    return S_OK;
                }
                created->lpVtbl->AddRef(created); self->environment = created;
                const HRESULT controller_result = RegisterCallback<ControllerHandler>(IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
                    [self](HRESULT controller_code, ICoreWebView2Controller* created_controller) -> HRESULT {
                        if (!self->active()) {
                            if (created_controller) created_controller->lpVtbl->Close(created_controller);
                            return S_OK;
                        }
                        if (FAILED(controller_code) || !created_controller) {
                            self->fail(WebViewState::Error, L"WebView2 controller creation failed: " +
                                HresultMessage(FAILED(controller_code) ? controller_code : E_POINTER));
                            return S_OK;
                        }
                        created_controller->lpVtbl->AddRef(created_controller); self->controller = created_controller;
                        try { self->configure_controller(); }
                        catch (...) { self->fail(WebViewState::Error, L"Could not configure embedded IPMI."); }
                        return S_OK;
                    }, [&](auto* handler) {
                        return created->lpVtbl->CreateCoreWebView2Controller(created, self->parent, handler);
                    });
                self->check(controller_result, L"Start IPMI controller");
                return S_OK;
            }, [&](auto* handler) { return create(nullptr, user_data.c_str(), nullptr, handler); });
        return check(result, L"Start WebView2 environment");
    }
};

IpmiWebView::IpmiWebView() = default;
IpmiWebView::~IpmiWebView() { close(); }

bool IpmiWebView::open(HWND parent, const RECT& bounds, const std::wstring& url, StatusCallback callback) {
    close();
    state_ = std::make_shared<State>();
    const auto state = state_;
    state->callback = std::move(callback);
    state->owner_thread = GetCurrentThreadId();
    state->parent = parent;
    state->bounds = bounds;
    try {
        if (!parent || !IsWindow(parent) || GetWindowThreadProcessId(parent, nullptr) != state->owner_thread) {
            state->fail(WebViewState::Error, L"IPMI must be opened on its parent window's UI thread."); return false;
        }
        APTTYPE apartment{}; APTTYPEQUALIFIER qualifier{};
        const HRESULT com = CoGetApartmentType(&apartment, &qualifier);
        if (FAILED(com) || (apartment != APTTYPE_STA && apartment != APTTYPE_MAINSTA)) {
            state->fail(WebViewState::Error, L"Embedded IPMI requires a COM STA UI thread."); return false;
        }
        std::wstring error;
        const auto parsed = platform::ParseLoopbackUrl(url, error);
        if (!parsed) { state->fail(WebViewState::Error, error); return false; }
        state->url = parsed->url; state->origin = parsed->origin;
        return state->start();
    } catch (const std::exception& e) {
        std::wstring detail = L"Could not initialize embedded IPMI.";
        try { detail = platform::Utf8ToWide(e.what()); } catch (...) {}
        state->fail(WebViewState::Error, detail); return false;
    } catch (...) { state->fail(WebViewState::Error, L"Could not initialize embedded IPMI."); return false; }
}

bool IpmiWebView::navigate(const std::wstring& url, std::wstring& error) {
    error.clear();
    const auto state = state_;
    if (!state || !state->active() || !state->webview || GetCurrentThreadId() != state->owner_thread) {
        error = L"The embedded IPMI page is not ready."; return false;
    }
    const auto parsed = platform::ParseLoopbackUrl(url, error);
    if (!parsed) return false;
    if (parsed->origin != state->origin) {
        error = L"Open a new IPMI session to change its configured origin."; return false;
    }
    state->url = parsed->url;
    const HRESULT result = state->webview->lpVtbl->Navigate(state->webview, state->url.c_str());
    if (FAILED(result)) { error = HresultMessage(result); return false; }
    state->notify(WebViewState::Starting, L"Loading the configured IPMI page…");
    return true;
}

void IpmiWebView::resize(const RECT& bounds) noexcept {
    const auto state = state_;
    if (!state || GetCurrentThreadId() != state->owner_thread) return;
    state->bounds = bounds;
    if (state->controller && !state->cancelled) {
        state->controller->lpVtbl->put_Bounds(state->controller, bounds);
        state->controller->lpVtbl->NotifyParentWindowPositionChanged(state->controller);
    }
}

void IpmiWebView::show(bool visible) noexcept {
    const auto state = state_;
    if (!state || GetCurrentThreadId() != state->owner_thread) return;
    state->visible = visible;
    if (state->controller && !state->cancelled) state->controller->lpVtbl->put_IsVisible(state->controller, visible ? TRUE : FALSE);
}

void IpmiWebView::focus() noexcept {
    const auto state = state_;
    if (state && state->controller && state->active() && GetCurrentThreadId() == state->owner_thread)
        state->controller->lpVtbl->MoveFocus(state->controller, COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

void IpmiWebView::reload() noexcept {
    const auto state = state_;
    if (state && state->webview && state->active() && GetCurrentThreadId() == state->owner_thread)
        state->webview->lpVtbl->Reload(state->webview);
}

void IpmiWebView::close() noexcept {
    if (auto state = std::exchange(state_, nullptr)) {
        state->cancelled = true;
        state->callback = {}; // Pending asynchronous callbacks cannot call a dead UI owner.
        state->current = WebViewState::Closed;
        state->cleanup();
        state->parent = nullptr;
    }
}

WebViewState IpmiWebView::state() const noexcept { return state_ ? state_->current : WebViewState::Closed; }
std::wstring IpmiWebView::status() const { return state_ ? state_->message : std::wstring{}; }

} // namespace companion
