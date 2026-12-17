// SPDX-License-Identifier: GPL-2.0-only
// Protocol port provenance is recorded in docs/FIRMWARE_CONTRACTS.md.
#include "companion/device.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <setupapi.h>
#include <winusb.h>
#include <bcrypt.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cwctype>
#include <limits>
#include <mutex>
#include <utility>

namespace companion {
namespace {
constexpr GUID interface_guid{0x2f04eaa7, 0x451b, 0x4e50,
                              {0x98, 0xa3, 0x86, 0x2b, 0x6f, 0x7b, 0x7b, 0x9d}};
constexpr UCHAR pipe_out = 0x01;
constexpr UCHAR pipe_in = 0x81;
constexpr DWORD write_timeout_ms = 5000;
constexpr DWORD read_timeout_ms = 15000;
constexpr std::uint32_t op_ping = 1;
constexpr std::uint32_t op_status = 2;
constexpr std::uint32_t op_challenge = 0x200;
constexpr std::uint32_t op_update_begin = 0x202;
constexpr std::uint32_t op_update_data = 0x203;
constexpr std::uint32_t op_update_finish = 0x204;
constexpr std::uint32_t op_update_activate = 0x205;
constexpr std::uint32_t op_info = 0x208;
constexpr std::uint32_t op_update_preflight = 0x20b;
constexpr std::uint32_t op_ab_status = 0x20f;
constexpr std::uint32_t op_watchdog = 0x210;

struct NativeHandle {
    HANDLE value{INVALID_HANDLE_VALUE};
    ~NativeHandle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    NativeHandle() = default;
    explicit NativeHandle(HANDLE handle) : value(handle) {}
    NativeHandle(const NativeHandle&) = delete;
    NativeHandle& operator=(const NativeHandle&) = delete;
};
struct DeviceSet {
    HDEVINFO value{INVALID_HANDLE_VALUE};
    ~DeviceSet() { if (value != INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(value); }
};
struct Algorithm {
    BCRYPT_ALG_HANDLE value{};
    ~Algorithm() { if (value) BCryptCloseAlgorithmProvider(value, 0); }
};
struct Hash {
    BCRYPT_HASH_HANDLE value{};
    ~Hash() { if (value) BCryptDestroyHash(value); }
};
struct WipedBytes {
    std::vector<std::uint8_t> bytes;
    ~WipedBytes() { if (!bytes.empty()) SecureZeroMemory(bytes.data(), bytes.size()); }
};

[[noreturn]] void native_error(const char* operation, DWORD error) {
    auto code = DeviceErrorCode::transport;
    if (error == ERROR_SEM_TIMEOUT || error == ERROR_TIMEOUT || error == WAIT_TIMEOUT)
        code = DeviceErrorCode::timeout;
    else if (error == ERROR_OPERATION_ABORTED) code = DeviceErrorCode::cancelled;
    else if (error == ERROR_FILE_NOT_FOUND || error == ERROR_DEVICE_NOT_CONNECTED ||
             error == ERROR_NO_SUCH_DEVICE) code = DeviceErrorCode::unavailable;
    throw DeviceError(code, std::string(operation) + " (Windows error " + std::to_string(error) + ")");
}

void crypto_check(NTSTATUS status, const char* operation) {
    if (status < 0) throw DeviceError(DeviceErrorCode::unavailable, std::string(operation) + " failed");
}

Digest hmac(const Digest& key, const Digest& nonce, std::uint32_t generation,
            std::uint32_t sequence, std::span<const std::uint8_t> body) {
    if (body.size() < 4 || body.size() > protocol::authenticated_body_limit)
        throw DeviceError(DeviceErrorCode::invalid_argument, "MEAPI authenticated body is outside its contract");
    Algorithm algorithm;
    crypto_check(BCryptOpenAlgorithmProvider(&algorithm.value, BCRYPT_SHA256_ALGORITHM, nullptr,
                                            BCRYPT_ALG_HANDLE_HMAC_FLAG), "BCrypt SHA256 provider");
    DWORD object_length = 0, bytes_written = 0, hash_length = 0;
    crypto_check(BCryptGetProperty(algorithm.value, BCRYPT_OBJECT_LENGTH,
                                  reinterpret_cast<PUCHAR>(&object_length), sizeof(object_length),
                                  &bytes_written, 0), "BCrypt hash object size");
    if (bytes_written != sizeof(object_length) || !object_length || object_length > 1024 * 1024)
        throw DeviceError(DeviceErrorCode::unavailable, "Invalid BCrypt hash object size");
    crypto_check(BCryptGetProperty(algorithm.value, BCRYPT_HASH_LENGTH,
                                  reinterpret_cast<PUCHAR>(&hash_length), sizeof(hash_length),
                                  &bytes_written, 0), "BCrypt digest size");
    if (bytes_written != sizeof(hash_length) || hash_length != 32)
        throw DeviceError(DeviceErrorCode::unavailable, "Invalid BCrypt SHA256 digest size");
    WipedBytes object;
    object.bytes.resize(object_length);
    Hash hash;
    crypto_check(BCryptCreateHash(algorithm.value, &hash.value, object.bytes.data(), object_length,
                                 const_cast<PUCHAR>(key.data()), static_cast<ULONG>(key.size()), 0),
                 "BCrypt HMAC initialization");
    const auto meta = protocol::words({generation, sequence});
    crypto_check(BCryptHashData(hash.value, const_cast<PUCHAR>(nonce.data()),
                               static_cast<ULONG>(nonce.size()), 0), "BCrypt HMAC challenge");
    crypto_check(BCryptHashData(hash.value, const_cast<PUCHAR>(meta.data()),
                               static_cast<ULONG>(meta.size()), 0), "BCrypt HMAC sequence");
    crypto_check(BCryptHashData(hash.value, const_cast<PUCHAR>(body.data()),
                               static_cast<ULONG>(body.size()), 0), "BCrypt HMAC body");
    Digest result{};
    crypto_check(BCryptFinishHash(hash.value, result.data(), static_cast<ULONG>(result.size()), 0),
                 "BCrypt HMAC finish");
    return result;
}

Digest image_sha256(std::span<const std::uint8_t> bytes) {
    Algorithm algorithm;
    crypto_check(BCryptOpenAlgorithmProvider(&algorithm.value, BCRYPT_SHA256_ALGORITHM, nullptr, 0),
                 "BCrypt image SHA256 provider");
    DWORD object_length = 0, written = 0, hash_length = 0;
    crypto_check(BCryptGetProperty(algorithm.value, BCRYPT_OBJECT_LENGTH,
        reinterpret_cast<PUCHAR>(&object_length), sizeof(object_length), &written, 0),
        "BCrypt image hash object size");
    if (written != sizeof(object_length) || !object_length || object_length > 1024 * 1024)
        throw DeviceError(DeviceErrorCode::unavailable, "Invalid BCrypt image hash object size");
    crypto_check(BCryptGetProperty(algorithm.value, BCRYPT_HASH_LENGTH,
        reinterpret_cast<PUCHAR>(&hash_length), sizeof(hash_length), &written, 0),
        "BCrypt image digest size");
    if (written != sizeof(hash_length) || hash_length != 32)
        throw DeviceError(DeviceErrorCode::unavailable, "Invalid BCrypt image digest size");
    WipedBytes object;
    object.bytes.resize(object_length);
    Hash hash; // Destroy the hash before its backing object storage.
    crypto_check(BCryptCreateHash(algorithm.value, &hash.value, object.bytes.data(), object_length,
                                 nullptr, 0, 0), "BCrypt image hash initialization");
    crypto_check(BCryptHashData(hash.value, const_cast<PUCHAR>(bytes.data()),
                               static_cast<ULONG>(bytes.size()), 0), "BCrypt image hashing");
    Digest digest{};
    crypto_check(BCryptFinishHash(hash.value, digest.data(), static_cast<ULONG>(digest.size()), 0),
                 "BCrypt image hash finish");
    return digest;
}

std::uint32_t fresh_generation(std::uint32_t previous) {
    for (unsigned attempt = 0; attempt < 8; ++attempt) {
        std::uint32_t candidate{};
        crypto_check(BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(&candidate), sizeof(candidate),
                                    BCRYPT_USE_SYSTEM_PREFERRED_RNG), "BCrypt generation");
        if (candidate && candidate != previous) return candidate;
    }
    throw DeviceError(DeviceErrorCode::unavailable, "Unable to create a fresh MEAPI generation");
}

std::wstring registry_text(HDEVINFO set, SP_DEVINFO_DATA& device, DWORD property) {
    DWORD bytes = 0, type = 0;
    if (SetupDiGetDeviceRegistryPropertyW(set, &device, property, &type, nullptr, 0, &bytes)) return {};
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes == 0 || bytes > 65536 ||
        bytes % sizeof(wchar_t) != 0) return {};
    std::vector<wchar_t> buffer(bytes / sizeof(wchar_t) + 1, L'\0');
    if (!SetupDiGetDeviceRegistryPropertyW(set, &device, property, &type,
                                          reinterpret_cast<PBYTE>(buffer.data()), bytes, nullptr) ||
        (type != REG_SZ && type != REG_MULTI_SZ)) return {};
    return buffer.data();
}

std::uint16_t hardware_id(const std::wstring& value, const wchar_t* prefix) {
    auto upper = value;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](wchar_t c) {
        return static_cast<wchar_t>(std::towupper(c));
    });
    const auto pos = upper.find(prefix);
    if (pos == std::wstring::npos || upper.size() - pos < 8) return 0;
    std::uint32_t result = 0;
    for (unsigned i = 0; i != 4; ++i) {
        const auto c = upper[pos + 4 + i];
        unsigned n;
        if (c >= L'0' && c <= L'9') n = static_cast<unsigned>(c - L'0');
        else if (c >= L'A' && c <= L'F') n = static_cast<unsigned>(c - L'A' + 10);
        else return 0;
        result = result * 16 + n;
    }
    return static_cast<std::uint16_t>(result);
}
} // namespace

DeviceError::DeviceError(DeviceErrorCode code, const std::string& message)
    : std::runtime_error(message), code_(code) {}

struct DeviceClient::Impl {
    std::mutex mutex;
    HANDLE file{INVALID_HANDLE_VALUE};
    WINUSB_INTERFACE_HANDLE usb{};
    HANDLE cancel_event{};
    std::atomic<bool> online{false};
    std::atomic<bool> verified{false};
    std::atomic<bool> key_present{false};
    std::atomic<bool> cancelled{false};
    std::wstring selected_path;
    Digest key{};
    Digest nonce{};
    bool nonce_valid{};
    bool interface_negotiated{};
    std::uint32_t generation{};
    std::uint32_t previous_generation{};
    std::uint32_t sequence{};

    Impl() {
        cancel_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!cancel_event) native_error("Create USB cancellation event", GetLastError());
    }
    ~Impl() {
        signal_cancel();
        std::lock_guard lock(mutex);
        close_session();
        wipe_key();
        if (cancel_event) CloseHandle(cancel_event);
    }
    void signal_cancel() noexcept {
        cancelled.store(true);
        if (cancel_event) SetEvent(cancel_event);
    }
    void wipe_nonce() noexcept {
        SecureZeroMemory(nonce.data(), nonce.size());
        nonce_valid = false;
        verified.store(false);
        interface_negotiated=false;
    }
    void wipe_key() noexcept {
        SecureZeroMemory(key.data(), key.size());
        key_present.store(false);
        wipe_nonce();
    }
    void close_session() noexcept {
        online.store(false);
        wipe_nonce();
        if (usb) { WinUsb_Free(usb); usb = nullptr; }
        if (file != INVALID_HANDLE_VALUE) { CloseHandle(file); file = INVALID_HANDLE_VALUE; }
        generation = 0;
        sequence = 0;
        selected_path.clear();
    }
    [[noreturn]] void bad_protocol(const char* message) {
        close_session();
        throw DeviceError(DeviceErrorCode::protocol, message);
    }
    void check_cancelled() {
        if (cancelled.load()) {
            close_session();
            throw DeviceError(DeviceErrorCode::cancelled, "USB operation was cancelled; reconnect to resume");
        }
    }
    void require_connection() {
        if (!online.load()) throw DeviceError(DeviceErrorCode::session_lost, "No active MEAPI USB session");
        check_cancelled();
    }

    void transfer(bool writing, protocol::Frame& frame) {
        if (cancelled.load()) throw DeviceError(DeviceErrorCode::cancelled, "USB operation was cancelled");
        NativeHandle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
        if (!event.value) native_error("Create USB I/O event", GetLastError());
        OVERLAPPED overlapped{};
        overlapped.hEvent = event.value;
        const auto length = static_cast<ULONG>(frame.size());
        const BOOL immediate = writing
            ? WinUsb_WritePipe(usb, pipe_out, frame.data(), length, nullptr, &overlapped)
            : WinUsb_ReadPipe(usb, pipe_in, frame.data(), length, nullptr, &overlapped);
        if (!immediate) {
            const auto error = GetLastError();
            if (error != ERROR_IO_PENDING) native_error(writing ? "USB write" : "USB read", error);
            const HANDLE events[]{event.value, cancel_event};
            const auto wait = WaitForMultipleObjects(2, events, FALSE,
                                                     writing ? write_timeout_ms : read_timeout_ms);
            if (wait != WAIT_OBJECT_0) {
                // Cancellation is asynchronous. Drain the IRP before allowing
                // this OVERLAPPED, event or frame storage to leave scope.
                const auto wait_error = wait == WAIT_FAILED ? GetLastError() : ERROR_SUCCESS;
                CancelIoEx(file, &overlapped);
                ULONG ignored = 0;
                WinUsb_GetOverlappedResult(usb, &overlapped, &ignored, TRUE);
                if (wait == WAIT_OBJECT_0 + 1)
                    throw DeviceError(DeviceErrorCode::cancelled, "USB operation was cancelled");
                if (wait == WAIT_TIMEOUT)
                    throw DeviceError(DeviceErrorCode::timeout, "USB transfer timed out; the request was not replayed");
                native_error("Wait for USB transfer", wait_error ? wait_error : ERROR_GEN_FAILURE);
            }
        }
        ULONG transferred = 0;
        if (!WinUsb_GetOverlappedResult(usb, &overlapped, &transferred, FALSE))
            native_error(writing ? "Complete USB write" : "Complete USB read", GetLastError());
        if (transferred != frame.size())
            throw DeviceError(DeviceErrorCode::protocol, "USB transfer did not contain exactly one MEAPI slot");
        if (cancelled.load())
            throw DeviceError(DeviceErrorCode::cancelled, "USB operation was cancelled after transfer completion");
    }

    protocol::Reply exchange(protocol::Frame outgoing, std::uint32_t expected_sequence) {
        try {
            transfer(true, outgoing);
            protocol::Frame incoming{};
            transfer(false, incoming);
            return protocol::decode_reply(incoming, generation, expected_sequence);
        } catch (const protocol::ProtocolError& error) {
            close_session();
            throw DeviceError(DeviceErrorCode::protocol, error.what());
        } catch (...) {
            close_session();
            throw;
        }
    }

    void expect_ok(const protocol::Reply& reply) {
        switch (reply.status) {
        case protocol::LinkStatus::ok: return;
        case protocol::LinkStatus::full:
            // MUX_FULL does not consume the sequence in firmware. Retire the
            // session instead of incrementing past it or replaying the request.
            close_session();
            throw DeviceError(DeviceErrorCode::busy, "The device is busy; no request was automatically retried");
        case protocol::LinkStatus::denied:
            verified.store(false);
            throw DeviceError(DeviceErrorCode::denied, "The device denied the request; check the imported key and device state");
        case protocol::LinkStatus::bad_request:
            throw DeviceError(DeviceErrorCode::unsupported, "This firmware rejected the requested MEAPI operation");
        }
        bad_protocol("Unrecognized MEAPI link status");
    }

    protocol::Reply request(std::span<const std::uint8_t> body, bool authenticated, bool* submitted = nullptr) {
        if (submitted) *submitted = false;
        require_connection();
        if (body.size() < 4 || body.size() > protocol::authenticated_body_limit)
            throw DeviceError(DeviceErrorCode::invalid_argument, "Invalid MEAPI management body size");
        if (authenticated) {
            if (!key_present.load())
                throw DeviceError(DeviceErrorCode::authentication_required,
                                  "Import the existing 32-byte Exoboot management key first");
            if (!nonce_valid) {
                const auto challenge = request(protocol::words({op_challenge}), false);
                if (challenge.a != 1 || challenge.b != 480 || challenge.data.size() != 32)
                    bad_protocol("Unexpected MEAPI challenge envelope");
                std::copy(challenge.data.begin(), challenge.data.end(), nonce.begin());
                nonce_valid = true;
            }
        }
        if (sequence >= std::numeric_limits<std::uint32_t>::max() - 1) {
            close_session();
            throw DeviceError(DeviceErrorCode::session_lost, "MEAPI sequence exhausted; reconnect with a new generation");
        }
        const auto next = sequence + 1;
        WipedBytes payload;
        payload.bytes.assign(body.begin(), body.end());
        if (authenticated) {
            auto tag = hmac(key, nonce, generation, next, body);
            payload.bytes.insert(payload.bytes.end(), tag.begin(), tag.end());
            SecureZeroMemory(tag.data(), tag.size());
        }
        auto frame = protocol::request(generation, next, payload.bytes);
        // No allocation or crypto operation may leave an unsent sequence gap.
        // Once committed, every transport/decoding failure retires the session.
        sequence = next;
        // Distinguish preparation/challenge failures from an owner mutation
        // that may have reached USB. Do not pass this flag to the challenge.
        if (submitted) *submitted = true;
        auto reply = exchange(frame, next);
        expect_ok(reply);
        if (authenticated) verified.store(true);
        return reply;
    }

    AbStatus read_ab() {
        const auto reply = request(protocol::words({op_ab_status}), true);
        try { return protocol::decode_ab_status(reply); }
        catch (const protocol::ProtocolError& error) { bad_protocol(error.what()); }
    }

    exui_wire_reply interface_request(std::uint32_t command,exui_version after={},const exui_theme_request* change=nullptr) {
        if(command!=EXUI_WIRE_PROBE&&!interface_negotiated)
            throw DeviceError(DeviceErrorCode::unsupported,"The shared interface has not been negotiated in this session");
        std::array<std::uint8_t,EXUI_WIRE_LIMIT> bytes{};std::size_t used=0;
        if(exui_wire_request(command,after,change,bytes.data(),bytes.size(),&used)!=EXUI_OK)
            throw DeviceError(DeviceErrorCode::invalid_argument,"Invalid shared-interface request");
        return interface_exchange(command,std::span<const std::uint8_t>(bytes.data(),used));
    }
    exui_wire_reply interface_exchange(std::uint32_t command,std::span<const std::uint8_t> bytes) {
        if(command!=EXUI_WIRE_PROBE&&!interface_negotiated)
            throw DeviceError(DeviceErrorCode::unsupported,"Shared interface negotiation is required");
        require_connection();
        const bool mutation=command==EXUI_WIRE_MUTATE||command==EXUI_WIRE_FEATURE_CHANGE;
        bool classified=false,submitted=false;
        try {
        const auto response=request(bytes,true,&submitted);
        if(response.a!=EXUI_ABI||response.b!=response.data.size())bad_protocol("Invalid shared-interface envelope");
        exui_wire_reply reply{};
        if(exui_wire_decode(command,response.data.data(),response.data.size(),&reply)!=EXUI_OK)
            bad_protocol("Malformed shared-interface reply");
        classified=true;
        if(reply.result!=EXUI_OK) {
            auto code=DeviceErrorCode::unsupported;
            switch(reply.result) {
            case EXUI_CONFLICT:code=DeviceErrorCode::conflict;break;
            case EXUI_RESYNC:code=DeviceErrorCode::resync;break;
            case EXUI_STALE_SESSION:code=DeviceErrorCode::resync;interface_negotiated=false;break;
            case EXUI_BUSY:code=DeviceErrorCode::busy;break;
            case EXUI_PERMISSION:code=DeviceErrorCode::denied;break;
            case EXUI_INVALID:code=DeviceErrorCode::invalid_argument;break;
            case EXUI_IO:code=DeviceErrorCode::unavailable;break;
            default:break;
            }
            throw DeviceError(code,exui_result_text(reply.result));
        }
        return reply;
        }catch(const DeviceError& error) {
            // A complete non-OK link receipt proves rejection. Every other
            // failure after submission, including device-removal/unavailable,
            // leaves the write outcome unknown. A BCrypt failure before the
            // submission flag is set is not reported as a device mutation.
            if(mutation&&submitted&&!classified&&error.code()!=DeviceErrorCode::denied&&
               error.code()!=DeviceErrorCode::unsupported&&error.code()!=DeviceErrorCode::busy) {
                close_session();
                throw DeviceError(DeviceErrorCode::indeterminate,
                    std::string("Owner write outcome is unknown; reconnect and read current state. No write was retried. Cause: ")+error.what());
            }
            throw;
        }catch(...) {
            if(mutation&&submitted&&!classified){close_session();throw DeviceError(DeviceErrorCode::indeterminate,
                "Owner write ended without a verified receipt; reconnect and read current state");}
            throw;
        }
    }
    exui_wire_reply feature_request(const std::string& id,const exui_change* change) {
        std::array<std::uint8_t,EXUI_WIRE_LIMIT> bytes{};std::size_t used=0;
        if(exui_wire_feature_request(id.c_str(),change,bytes.data(),bytes.size(),&used)!=EXUI_OK)
            throw DeviceError(DeviceErrorCode::invalid_argument,"Invalid parameter request");
        return interface_exchange(change?EXUI_WIRE_FEATURE_CHANGE:EXUI_WIRE_FEATURE_READ,
            std::span<const std::uint8_t>(bytes.data(),used));
    }
};

DeviceClient::DeviceClient() : impl_(std::make_unique<Impl>()) {}
DeviceClient::~DeviceClient() = default;

std::vector<DeviceDescriptor> DeviceClient::enumerate() {
    DeviceSet set{SetupDiGetClassDevsW(&interface_guid, nullptr, nullptr,
                                      DIGCF_PRESENT | DIGCF_DEVICEINTERFACE)};
    if (set.value == INVALID_HANDLE_VALUE) native_error("Enumerate Exoboot interfaces", GetLastError());
    std::vector<DeviceDescriptor> devices;
    for (DWORD index = 0; ; ++index) {
        SP_DEVICE_INTERFACE_DATA interface_data{};
        interface_data.cbSize = sizeof(interface_data);
        if (!SetupDiEnumDeviceInterfaces(set.value, nullptr, &interface_guid, index, &interface_data)) {
            const auto error = GetLastError();
            if (error == ERROR_NO_MORE_ITEMS) break;
            native_error("Read Exoboot interface", error);
        }
        DWORD needed = 0;
        SetupDiGetDeviceInterfaceDetailW(set.value, &interface_data, nullptr, 0, &needed, nullptr);
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER ||
            needed < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) || needed > 1024 * 1024)
            throw DeviceError(DeviceErrorCode::unavailable, "Invalid WinUSB device-interface path size");
        std::vector<std::uint8_t> buffer(needed, 0);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        SP_DEVINFO_DATA device{};
        device.cbSize = sizeof(device);
        if (!SetupDiGetDeviceInterfaceDetailW(set.value, &interface_data, detail, needed, nullptr, &device))
            native_error("Read Exoboot interface path", GetLastError());
        const auto max_chars = (needed - offsetof(SP_DEVICE_INTERFACE_DETAIL_DATA_W, DevicePath)) / sizeof(wchar_t);
        const auto* end = std::find(detail->DevicePath, detail->DevicePath + max_chars, L'\0');
        if (end == detail->DevicePath + max_chars || end == detail->DevicePath)
            throw DeviceError(DeviceErrorCode::unavailable, "Invalid WinUSB device-interface path");
        DeviceDescriptor descriptor;
        descriptor.path.assign(detail->DevicePath, static_cast<std::size_t>(end - detail->DevicePath));
        descriptor.display_name = registry_text(set.value, device, SPDRP_FRIENDLYNAME);
        if (descriptor.display_name.empty()) descriptor.display_name = registry_text(set.value, device, SPDRP_DEVICEDESC);
        if (descriptor.display_name.empty()) descriptor.display_name = L"Exoboot Remote";
        const auto ids = registry_text(set.value, device, SPDRP_HARDWAREID);
        descriptor.vendor_id = hardware_id(ids, L"VID_");
        descriptor.product_id = hardware_id(ids, L"PID_");
        devices.push_back(std::move(descriptor));
    }
    std::sort(devices.begin(), devices.end(), [](const auto& a, const auto& b) { return a.path < b.path; });
    return devices;
}

void DeviceClient::connect(const std::wstring& device_path) {
    if (device_path.empty() || device_path.find(L'\0') != std::wstring::npos)
        throw DeviceError(DeviceErrorCode::invalid_argument, "Select an enumerated Exoboot USB interface");
    const auto devices = enumerate();
    const auto selected = std::find_if(devices.begin(), devices.end(), [&](const auto& d) {
        return CompareStringOrdinal(d.path.c_str(), -1, device_path.c_str(), -1, TRUE) == CSTR_EQUAL;
    });
    if (selected == devices.end())
        throw DeviceError(DeviceErrorCode::unavailable, "The selected Exoboot interface is no longer present");
    std::lock_guard lock(impl_->mutex);
    impl_->close_session();
    impl_->cancelled.store(false);
    ResetEvent(impl_->cancel_event);
    try {
        impl_->file = CreateFileW(selected->path.c_str(), GENERIC_READ | GENERIC_WRITE,
                                 0, nullptr, OPEN_EXISTING,
                                 FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
        if (impl_->file == INVALID_HANDLE_VALUE) native_error("Open Exoboot USB interface", GetLastError());
        if (!WinUsb_Initialize(impl_->file, &impl_->usb)) native_error("Initialize WinUSB", GetLastError());
        USB_INTERFACE_DESCRIPTOR descriptor{};
        if (!WinUsb_QueryInterfaceSettings(impl_->usb, 0, &descriptor))
            native_error("Read USB interface descriptor", GetLastError());
        if (descriptor.bInterfaceNumber != 0 || descriptor.bAlternateSetting != 0 ||
            descriptor.bInterfaceClass != 0xff || descriptor.bInterfaceSubClass != 0 ||
            descriptor.bInterfaceProtocol != 1 || descriptor.bNumEndpoints != 2)
            throw DeviceError(DeviceErrorCode::protocol, "USB interface does not match the Exoboot MEAPI contract");
        UCHAR current_alt = 0xff;
        if (!WinUsb_GetCurrentAlternateSetting(impl_->usb, &current_alt))
            native_error("Read USB alternate setting", GetLastError());
        if (current_alt != 0)
            throw DeviceError(DeviceErrorCode::protocol, "Exoboot USB alternate setting is not zero");
        bool found_in = false, found_out = false;
        for (UCHAR i = 0; i < descriptor.bNumEndpoints; ++i) {
            WINUSB_PIPE_INFORMATION pipe{};
            if (!WinUsb_QueryPipe(impl_->usb, 0, i, &pipe)) native_error("Read USB endpoint", GetLastError());
            if (pipe.PipeType != UsbdPipeTypeBulk ||
                (pipe.MaximumPacketSize != 64 && pipe.MaximumPacketSize != 512))
                throw DeviceError(DeviceErrorCode::protocol, "Invalid Exoboot bulk endpoint descriptor");
            if (pipe.PipeId == pipe_in && !found_in) found_in = true;
            else if (pipe.PipeId == pipe_out && !found_out) found_out = true;
            else throw DeviceError(DeviceErrorCode::protocol, "Unexpected or duplicate Exoboot USB endpoint");
        }
        if (!found_in || !found_out) throw DeviceError(DeviceErrorCode::protocol, "Exoboot bulk endpoint pair is incomplete");
        ULONG write_ms = write_timeout_ms, read_ms = read_timeout_ms;
        if (!WinUsb_SetPipePolicy(impl_->usb, pipe_out, PIPE_TRANSFER_TIMEOUT, sizeof(write_ms), &write_ms) ||
            !WinUsb_SetPipePolicy(impl_->usb, pipe_in, PIPE_TRANSFER_TIMEOUT, sizeof(read_ms), &read_ms))
            native_error("Set USB transfer deadlines", GetLastError());
        impl_->generation = fresh_generation(impl_->previous_generation);
        impl_->previous_generation = impl_->generation;
        const auto receipt = impl_->exchange(protocol::hello(impl_->generation), 0);
        if (receipt.status != protocol::LinkStatus::ok || receipt.a != 512 || receipt.b != 4 || !receipt.data.empty())
            throw DeviceError(DeviceErrorCode::protocol, "Unexpected MEAPI HELLO response");
        impl_->selected_path = selected->path;
        impl_->online.store(true);
    } catch (...) {
        impl_->close_session();
        throw;
    }
}

void DeviceClient::disconnect() noexcept {
    impl_->signal_cancel();
    std::lock_guard lock(impl_->mutex);
    impl_->close_session();
}
bool DeviceClient::connected() const noexcept { return impl_->online.load(); }
bool DeviceClient::authenticated() const noexcept { return impl_->verified.load(); }
bool DeviceClient::has_key() const noexcept { return impl_->key_present.load(); }
std::wstring DeviceClient::path() const {
    std::lock_guard lock(impl_->mutex);
    return impl_->selected_path;
}
void DeviceClient::set_key(std::span<const std::uint8_t> key) {
    if (key.size() != 32) throw DeviceError(DeviceErrorCode::invalid_argument, "Management key must contain exactly 32 bytes");
    std::lock_guard lock(impl_->mutex);
    impl_->wipe_key();
    std::copy(key.begin(), key.end(), impl_->key.begin());
    impl_->key_present.store(true);
}
void DeviceClient::clear_key() noexcept {
    std::lock_guard lock(impl_->mutex);
    impl_->wipe_key();
}
void DeviceClient::cancel() noexcept { impl_->signal_cancel(); }

PingStatus DeviceClient::ping() {
    std::lock_guard lock(impl_->mutex);
    const auto reply = impl_->request(protocol::words({op_ping}), false);
    if (reply.a != 1 || reply.b != 3 || !reply.data.empty()) impl_->bad_protocol("Unexpected MEAPI PING response");
    return {reply.a, reply.b};
}
BasicStatus DeviceClient::status() {
    std::lock_guard lock(impl_->mutex);
    const auto reply = impl_->request(protocol::words({op_status}), false);
    if (reply.b > 1 || !reply.data.empty()) impl_->bad_protocol("Unexpected MEAPI STATUS response");
    return {reply.a, reply.b != 0};
}
DeviceInfo DeviceClient::info() {
    std::lock_guard lock(impl_->mutex);
    const auto reply = impl_->request(protocol::words({op_info}), true);
    if (reply.data.size() != 8 || !reply.a || protocol::read_u32(reply.data, 4) > 1)
        impl_->bad_protocol("Unexpected MEAPI INFO response");
    return {reply.a, reply.b, protocol::read_u32(reply.data), protocol::read_u32(reply.data, 4) != 0};
}
AbStatus DeviceClient::ab_status() {
    std::lock_guard lock(impl_->mutex);
    return impl_->read_ab();
}
WatchdogStatus DeviceClient::watchdog_status() {
    std::lock_guard lock(impl_->mutex);
    const auto reply = impl_->request(protocol::words({op_watchdog}), true);
    if (reply.a != 1 || reply.b != 12 || reply.data.size() != 12)
        impl_->bad_protocol("Unexpected watchdog counter envelope");
    const WatchdogStatus result{protocol::read_u32(reply.data), protocol::read_u32(reply.data, 4),
                                protocol::read_u32(reply.data, 8)};
    if (result.overruns > result.completed_polls || (!result.completed_polls && result.max_poll_ms) ||
        (result.overruns != 0) != (result.max_poll_ms >= WatchdogStatus::threshold_ms))
        impl_->bad_protocol("Invalid watchdog observation counters");
    return result;
}
WatchdogEvidence DeviceClient::watchdog_evidence() {
    std::lock_guard lock(impl_->mutex);
    const auto reply = impl_->request(protocol::words({op_watchdog, 2}), true);
    if (reply.a != 2 || reply.b != 8 || reply.data.size() != 8)
        impl_->bad_protocol("Unexpected watchdog register envelope");
    const WatchdogEvidence result{protocol::read_u32(reply.data), protocol::read_u32(reply.data, 4)};
    if (result.timer9_ptv_raw == 0xffffffffu || result.wdt4_config_raw == 0xffffffffu)
        impl_->bad_protocol("Invalid watchdog register observation");
    return result;
}
exui_wire_capabilities DeviceClient::interface_capabilities() {
    std::lock_guard lock(impl_->mutex);
    impl_->interface_negotiated=false;
    auto reply=impl_->interface_request(EXUI_WIRE_PROBE);
    impl_->interface_negotiated=true;
    return reply.capabilities;
}
exui_theme_snapshot DeviceClient::theme_snapshot() {
    std::lock_guard lock(impl_->mutex);
    return impl_->interface_request(EXUI_WIRE_SNAPSHOT).snapshot;
}
std::vector<exui_theme_event> DeviceClient::theme_events(exui_version after,std::uint64_t origin,std::uint64_t transaction) {
    std::lock_guard lock(impl_->mutex);
    exui_theme_request touch{};touch.origin=origin;touch.transaction=transaction;
    auto reply=impl_->interface_request(EXUI_WIRE_EVENTS,after,origin?&touch:nullptr);
    return {reply.events,reply.events+reply.event_count};
}
exui_theme_event DeviceClient::theme_apply(const exui_theme_request& request) {
    std::lock_guard lock(impl_->mutex);
    auto reply=impl_->interface_request(EXUI_WIRE_MUTATE,{},&request);
    return reply.events[0];
}
FeatureObservation DeviceClient::feature_read(const std::string& id){std::lock_guard lock(impl_->mutex);auto r=impl_->feature_request(id,nullptr);return {r.feature_value,r.feature_version};}
exui_version DeviceClient::feature_change(const std::string& id,const exui_change& change){std::lock_guard lock(impl_->mutex);return impl_->feature_request(id,&change).feature_version;}
TelemetrySnapshotV1 DeviceClient::telemetry_snapshot() {
    std::lock_guard lock(impl_->mutex);
    try {return DecodeTelemetryV1(impl_->request(kTelemetryV1Request,true));}
    catch(const protocol::ProtocolError& error){impl_->bad_protocol(error.what());}
}
AbPreflight DeviceClient::inspect_staged_update(const Digest& digest) {
    std::lock_guard lock(impl_->mutex);
    if (std::all_of(digest.begin(), digest.end(), [](auto v) { return v == 0; }))
        throw DeviceError(DeviceErrorCode::invalid_argument, "The candidate SHA256 is empty");
    const auto before = impl_->read_ab();
    const auto good = static_cast<unsigned>(before.confirmed);
    const auto target = 1u - good;
    if (before.running != before.confirmed || before.trial != Slot::none)
        throw DeviceError(DeviceErrorCode::safety_gate, "A/B is not running its confirmed slot without a pending trial");
    if (!before.slots[good].matches_journal)
        throw DeviceError(DeviceErrorCode::safety_gate, "The confirmed slot's integrity is not established");
    if (!before.slots[target].image_valid || before.slots[target].sha256 != digest)
        throw DeviceError(DeviceErrorCode::safety_gate, "The specified candidate is not already present in the inactive slot");
    auto body = protocol::words({op_update_preflight});
    body.insert(body.end(), digest.begin(), digest.end());
    const auto receipt = impl_->request(body, true);
    if (receipt.a || receipt.b != target || !receipt.data.empty())
        impl_->bad_protocol("Unexpected A/B preflight receipt");
    if (impl_->read_ab() != before)
        throw DeviceError(DeviceErrorCode::safety_gate, "A/B state changed during inspection; no activation occurred");
    return {before, static_cast<Slot>(target), digest};
}

ManualUpdateReceipt DeviceClient::install_manual_risk(std::span<const std::uint8_t> bytes,
    const Digest& digest, const AbStatus& expected_before, ManualUpdateRisk risk,
    const ManualUpdateProgressCallback& progress) {
    if (risk != ManualUpdateRisk::accept_unqualified_rollback)
        throw DeviceError(DeviceErrorCode::safety_gate,
                          "Manual update requires explicit acknowledgement of unqualified rollback");
    if (!protocol::native_nyx_image_compatible(bytes))
        throw DeviceError(DeviceErrorCode::invalid_argument,
                          "Only a Native Nyx image with its GCTC header and supported profile tag can be staged");
    const auto total = static_cast<std::uint32_t>(bytes.size());
    const auto notify = [&](ManualUpdatePhase next, std::uint32_t transferred) noexcept {
        if (progress) {
            try { progress({next, transferred, total}); }
            catch (...) { /* Observational UI callbacks cannot change a mutation outcome. */ }
        }
    };
    notify(ManualUpdatePhase::validating, 0);
    // Own the exact checked bytes for the entire transaction; the service also
    // retains the validated archive, explicit consent, and its session epoch.
    const std::vector<std::uint8_t> image(bytes.begin(), bytes.end());
    if (!protocol::native_nyx_image_compatible(image) || image_sha256(image) != digest ||
        std::all_of(digest.begin(), digest.end(), [](auto v) { return v == 0; }))
        throw DeviceError(DeviceErrorCode::invalid_argument, "The immutable Nyx image SHA256 does not match its validation receipt");
    if (!protocol::ab_update_ready(expected_before))
        throw DeviceError(DeviceErrorCode::safety_gate,
                          "A/B must be running its verified confirmed slot, without a pending trial and with journal sequence space");

    std::lock_guard lock(impl_->mutex);
    bool mutation_started = false;
    bool storage_may_have_changed = false;
    bool activation_may_have_committed = false;
    try {
        notify(ManualUpdatePhase::checking_state, 0);
        const auto before = impl_->read_ab();
        if (before != expected_before || !protocol::ab_update_ready(before))
            throw DeviceError(DeviceErrorCode::safety_gate,
                              "A/B changed since the approved observation; no update was sent");
        const auto target = 1u - static_cast<unsigned>(before.confirmed);
        constexpr std::uint32_t chunk_size = 472;
        const auto requests_needed = (total + chunk_size - 1u) / chunk_size + 7u;
        if (impl_->sequence > UINT32_MAX - 1u - requests_needed) {
            impl_->close_session();
            throw DeviceError(DeviceErrorCode::session_lost,
                              "MEAPI sequence space is insufficient for one uninterrupted update; reconnect first");
        }
        const auto check_receipt = [&](const protocol::Reply& reply, std::uint32_t a, std::uint32_t b) {
            if (reply.a != a || reply.b != b || !reply.data.empty())
                impl_->bad_protocol("Unexpected native update receipt; no request was replayed");
        };
        notify(ManualUpdatePhase::uploading, 0);
        impl_->check_cancelled();
        mutation_started = true;
        check_receipt(impl_->request(protocol::words({op_update_begin, total}), true), chunk_size, total);
        for (std::uint32_t offset = 0; offset < total;) {
            const auto count = std::min(chunk_size, total - offset);
            auto body = protocol::words({op_update_data, offset});
            body.insert(body.end(), image.begin() + offset, image.begin() + offset + count);
            check_receipt(impl_->request(body, true), offset + count, total);
            offset += count;
            notify(ManualUpdatePhase::uploading, offset);
        }
        auto finish = protocol::words({op_update_finish});
        finish.insert(finish.end(), digest.begin(), digest.end());
        notify(ManualUpdatePhase::staging, total);
        impl_->check_cancelled();
        storage_may_have_changed = true;
        check_receipt(impl_->request(finish, true), total, 0);

        // A/B v1 must exist before BEGIN, so the firmware's legacy file-promotion
        // fallback is not offered as an update mode. FINISH writes only the
        // inactive native slot; it never changes the A/B journal.
        notify(ManualUpdatePhase::preflight, total);
        const auto staged = impl_->read_ab();
        if (!protocol::ab_staging_preserves_confirmed(before, staged, digest))
            throw DeviceError(DeviceErrorCode::safety_gate,
                              "Staging did not prove the candidate and unchanged confirmed slot");
        auto preflight = protocol::words({op_update_preflight});
        preflight.insert(preflight.end(), digest.begin(), digest.end());
        check_receipt(impl_->request(preflight, true), 0, target);
        if (impl_->read_ab() != staged)
            throw DeviceError(DeviceErrorCode::safety_gate,
                              "A/B changed during preflight; activation was not sent");

        auto activate = protocol::words({op_update_activate});
        activate.insert(activate.end(), digest.begin(), digest.end());
        notify(ManualUpdatePhase::activating, total);
        impl_->check_cancelled();
        activation_may_have_committed = true;
        check_receipt(impl_->request(activate, true), 0, target);
        notify(ManualUpdatePhase::verifying, total);
        const auto after = impl_->read_ab();
        if (!protocol::ab_activation_matches(staged, after, digest))
            throw DeviceError(DeviceErrorCode::safety_gate,
                              "Activation readback did not prove the expected native A/B transition");
        notify(ManualUpdatePhase::complete, total);
        return {before, after, static_cast<Slot>(target), digest};
    } catch (const std::exception& error) {
        if (!mutation_started) throw;
        impl_->close_session();
        const auto effect = activation_may_have_committed
            ? "The trial may already be armed. "
            : storage_may_have_changed ? "The inactive image may have changed; activation was not sent. "
                                       : "No completed SD staging was proved; activation was not sent. ";
        throw DeviceError(DeviceErrorCode::indeterminate,
            std::string("Manual update has no verified completion. ") + effect +
            "Reconnect and inspect A/B before a new explicit decision; no mutation was retried. Cause: " + error.what());
    } catch (...) {
        if (mutation_started) {
            impl_->close_session();
            throw DeviceError(DeviceErrorCode::indeterminate,
                              "Manual update interrupted without verified completion; reconnect and inspect A/B. No mutation was retried");
        }
        throw;
    }
}

} // namespace companion
