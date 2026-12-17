// SPDX-License-Identifier: GPL-2.0-only
// Windows-only transport regression: real GatewayClient / WinHTTP, a private
// ephemeral loopback socket and the common in-memory theme owner. No USB,
// owner key, normal settings, gateway process or physical console is opened.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include "companion/gateway.hpp"
#include "exo_ui/catalog.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {
using namespace companion;
using Clock = std::chrono::steady_clock;
unsigned checks;

void require(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
[[noreturn]] void socket_error(const char* operation) {
    throw std::runtime_error(std::string(operation) + ": Winsock " + std::to_string(WSAGetLastError()));
}
class Winsock final {
public:
    Winsock() { WSADATA data{}; if (WSAStartup(MAKEWORD(2, 2), &data)) throw std::runtime_error("WSAStartup failed"); }
    ~Winsock() { WSACleanup(); }
    Winsock(const Winsock&) = delete;
    Winsock& operator=(const Winsock&) = delete;
};
class Socket final {
public:
    explicit Socket(SOCKET value = INVALID_SOCKET) : value_(value) {}
    ~Socket() { if (value_ != INVALID_SOCKET) closesocket(value_); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    SOCKET get() const { return value_; }
private:
    SOCKET value_;
};
void nonblocking(SOCKET socket) {
    u_long enabled = 1;
    if (ioctlsocket(socket, FIONBIO, &enabled)) socket_error("FIONBIO");
}
std::uint32_t word(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1]) << 8) |
        (static_cast<std::uint32_t>(bytes[offset + 2]) << 16) |
        (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
}
enum class Fault { none, not_sent, stale_session, unknown, dropped, malformed,
    content_type, oversized, missing_epoch, changed_epoch, conflict };

class LoopbackFixture final {
public:
    explicit LoopbackFixture(Fault fault = Fault::none,
        std::uint32_t target = EXUI_WIRE_MUTATE)
        : listener_(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)), fault_(fault), target_(target) {
        if (listener_.get() == INVALID_SOCKET) socket_error("socket");
        BOOL exclusive = TRUE;
        if (setsockopt(listener_.get(), SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
            reinterpret_cast<const char*>(&exclusive), sizeof(exclusive))) socket_error("SO_EXCLUSIVEADDRUSE");
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        if (bind(listener_.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address))) socket_error("bind");
        int address_size = sizeof(address);
        if (getsockname(listener_.get(), reinterpret_cast<sockaddr*>(&address), &address_size)) socket_error("getsockname");
        port_ = ntohs(address.sin_port);
        if (listen(listener_.get(), 2)) socket_error("listen");
        nonblocking(listener_.get());
        exui_theme_values defaults{};
        exui_theme_defaults(&defaults);
        if (exui_theme_owner_init(&owner_, 8128, &defaults, EXUI_THEME_ALL, nullptr, nullptr) != EXUI_OK)
            throw std::runtime_error("Synthetic theme owner initialization failed");
        worker_ = std::thread([this] { run(); });
    }
    ~LoopbackFixture() { stop(); }
    LoopbackFixture(const LoopbackFixture&) = delete;
    LoopbackFixture& operator=(const LoopbackFixture&) = delete;
    std::wstring url() const { return L"http://127.0.0.1:" + std::to_wstring(port_) + L"/"; }
    unsigned requests() const { return requests_.load(); }
    unsigned mutations() const { return mutations_.load(); }
    std::uint64_t revision() const { return revision_.load(); }
    void finish() {
        stop();
        std::lock_guard lock(error_mutex_);
        if (!error_.empty()) throw std::runtime_error("Loopback fixture: " + error_);
    }
private:
    Socket listener_;
    Fault fault_;
    std::uint32_t target_;
    unsigned short port_{};
    bool fault_used_{}; // Worker-only.
    exui_theme_owner owner_{}; // Worker-only after construction.
    std::thread worker_;
    std::atomic<bool> stopping_{};
    std::atomic<unsigned> requests_{}, mutations_{};
    std::atomic<std::uint64_t> revision_{1};
    std::mutex error_mutex_;
    std::string error_;

    void stop() noexcept {
        stopping_.store(true);
        if (worker_.joinable()) worker_.join();
    }
    bool ready(SOCKET socket, bool writing, Clock::time_point deadline) {
        while (!stopping_.load() && Clock::now() < deadline) {
            fd_set set; FD_ZERO(&set); FD_SET(socket, &set);
            const auto ms = std::min<std::int64_t>(50,
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count());
            if (ms <= 0) return false;
            timeval timeout{0, static_cast<long>(ms * 1000)};
            const int result = select(0, writing ? nullptr : &set, writing ? &set : nullptr, nullptr, &timeout);
            if (result > 0) return true;
            if (result == SOCKET_ERROR && WSAGetLastError() != WSAEINTR) socket_error("select");
        }
        return false;
    }
    int receive(SOCKET socket, char* data, int capacity, Clock::time_point deadline) {
        while (ready(socket, false, deadline)) {
            const int size = recv(socket, data, capacity, 0);
            if (size > 0) return size;
            if (size == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) continue;
            throw std::runtime_error("Incomplete HTTP request");
        }
        throw std::runtime_error("HTTP request deadline exceeded");
    }
    std::vector<std::uint8_t> request(SOCKET socket, Clock::time_point deadline) {
        std::string received;
        std::array<char, 1024> buffer{};
        std::size_t end = std::string::npos;
        while ((end = received.find("\r\n\r\n")) == std::string::npos) {
            received.append(buffer.data(), receive(socket, buffer.data(), static_cast<int>(buffer.size()), deadline));
            if (received.size() > 8192) throw std::runtime_error("HTTP fixture header bound exceeded");
        }
        std::istringstream headers(received.substr(0, end));
        std::string line;
        std::getline(headers, line);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line != "POST /api/interface HTTP/1.1") throw std::runtime_error("Unexpected fixture request line");
        std::map<std::string, std::string> fields;
        while (std::getline(headers, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const auto colon = line.find(':');
            if (colon == std::string::npos) throw std::runtime_error("Malformed fixture request header");
            auto key = line.substr(0, colon), value = line.substr(colon + 1);
            std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            const auto first = value.find_first_not_of(" \t"), last = value.find_last_not_of(" \t");
            value = first == std::string::npos ? "" : value.substr(first, last - first + 1);
            if (!fields.emplace(std::move(key), std::move(value)).second) throw std::runtime_error("Duplicate fixture request header");
        }
        const auto authority = "127.0.0.1:" + std::to_string(port_);
        if (fields["host"] != authority || fields["origin"] != "http://" + authority ||
            fields["content-type"] != "application/octet-stream" || fields["x-exoboot-interface"] != "1" ||
            fields.contains("transfer-encoding")) throw std::runtime_error("Unexpected fixture HTTP origin/framing");
        const auto& length = fields["content-length"];
        unsigned size = 0;
        const auto parsed = std::from_chars(length.data(), length.data() + length.size(), size);
        if (parsed.ec != std::errc{} || parsed.ptr != length.data() + length.size() || size < 12 || size > EXUI_WIRE_LIMIT)
            throw std::runtime_error("Invalid fixture body length");
        std::string body = received.substr(end + 4);
        if (body.size() > size) throw std::runtime_error("Unexpected HTTP bytes after fixture body");
        while (body.size() < size) {
            const auto remaining = static_cast<int>(size - body.size());
            body.append(buffer.data(), receive(socket, buffer.data(), remaining, deadline));
        }
        std::vector<std::uint8_t> result(body.begin(), body.end());
        const auto epoch = fields.find("x-exoboot-gateway-epoch");
        if (word(result, 4) == EXUI_WIRE_PROBE) {
            if (epoch != fields.end() && epoch->second != "7") throw std::runtime_error("Wrong optional PROBE epoch header");
        } else if (epoch == fields.end() || epoch->second != "7") {
            throw std::runtime_error("Expected gateway epoch was not bound to the request");
        }
        return result;
    }
    void send_reply(SOCKET socket, int status, const std::vector<std::uint8_t>& body,
        const char* type = "application/octet-stream", const char* outcome = nullptr,
        const char* epoch = "7") {
        std::string bytes = "HTTP/1.1 " + std::to_string(status) + (status == 200 ? " OK\r\n" : " Unavailable\r\n");
        bytes += "Connection: close\r\nContent-Type: " + std::string(type) +
            "\r\nContent-Length: " + std::to_string(body.size()) + "\r\n";
        if (epoch) bytes += "X-Exoboot-Gateway-Epoch: " + std::string(epoch) + "\r\n";
        if (outcome) bytes += "X-Exoboot-Outcome: " + std::string(outcome) + "\r\n";
        bytes += "\r\n";
        bytes.append(body.begin(), body.end());
        const auto deadline = Clock::now() + std::chrono::seconds(3);
        std::size_t offset = 0;
        while (offset < bytes.size() && ready(socket, true, deadline)) {
            const int sent = send(socket, bytes.data() + offset, static_cast<int>(bytes.size() - offset), 0);
            if (sent > 0) offset += static_cast<std::size_t>(sent);
            else if (sent != SOCKET_ERROR || WSAGetLastError() != WSAEWOULDBLOCK) socket_error("send");
        }
        if (offset != bytes.size()) throw std::runtime_error("HTTP response deadline exceeded");
    }
    void respond(SOCKET socket, const std::vector<std::uint8_t>& body) {
        if (word(body, 0) != EXUI_MEAPI_INTERFACE) throw std::runtime_error("Non-interface request reached fixture");
        const auto command = word(body, 4);
        ++requests_;
        if (command == EXUI_WIRE_MUTATE || command == EXUI_WIRE_FEATURE_CHANGE) ++mutations_;
        const auto fault = !fault_used_ && command == target_ ? fault_ : Fault::none;
        if (fault != Fault::none) fault_used_ = true;
        if (fault == Fault::not_sent || fault == Fault::stale_session) {
            send_reply(socket, fault == Fault::not_sent ? 503 : 409, {}, "application/json", "not-sent");
            return; // The synthetic owner really was not called.
        }
        if (fault == Fault::conflict) {
            exui_theme_request other{};
            other.operation = EXUI_THEME_PREVIEW; other.expected = owner_.live.version;
            other.origin = 22; other.request_id = 1; other.transaction = 22;
            other.changed = UINT64_C(1) << EXUI_THEME_ACCENT;
            other.values.value[EXUI_THEME_ACCENT] = 0x334455;
            exui_theme_event event{};
            if (exui_theme_apply(&owner_, &other, &event) != EXUI_OK) throw std::runtime_error("Synthetic concurrent edit failed");
        }
        exui_wire_context context{};
        context.theme = &owner_; context.capabilities = EXUI_CAP_THEME;
        context.authenticated = 1; context.can_write = 1;
        // Authentication here is a fixture flag, never a key or device claim.
        std::array<std::uint8_t, EXUI_WIRE_LIMIT> encoded{};
        std::size_t size = 0;
        if (exui_wire_handle(&context, body.data(), body.size(), encoded.data(), encoded.size(), &size) != EXUI_OK)
            throw std::runtime_error("Shared fixture encoder rejected request");
        revision_.store(owner_.live.version.revision);
        std::vector<std::uint8_t> result(encoded.begin(), encoded.begin() + size);
        if (fault == Fault::dropped) return; // Owner ran; no receipt reaches the client.
        if (fault == Fault::unknown) { send_reply(socket, 503, {}, "application/json", "unknown"); return; }
        if (fault == Fault::malformed) result.assign(16, 0);
        if (fault == Fault::oversized) result.assign(EXUI_WIRE_LIMIT + 1, 0);
        send_reply(socket, 200, result, fault == Fault::content_type ?
            "application/octet-stream; charset=binary" : "application/octet-stream", nullptr,
            fault == Fault::missing_epoch ? nullptr : fault == Fault::changed_epoch ? "8" : "7");
    }
    void run() noexcept {
        try {
            const auto lifetime = Clock::now() + std::chrono::seconds(30);
            while (!stopping_.load() && Clock::now() < lifetime) {
                if (!ready(listener_.get(), false, Clock::now() + std::chrono::milliseconds(100))) continue;
                sockaddr_in peer{}; int size = sizeof(peer);
                Socket accepted(accept(listener_.get(), reinterpret_cast<sockaddr*>(&peer), &size));
                if (accepted.get() == INVALID_SOCKET) {
                    if (WSAGetLastError() == WSAEWOULDBLOCK) continue;
                    socket_error("accept");
                }
                if (peer.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) throw std::runtime_error("Non-loopback fixture peer");
                nonblocking(accepted.get());
                respond(accepted.get(), request(accepted.get(), Clock::now() + std::chrono::seconds(3)));
            }
            if (!stopping_.load()) throw std::runtime_error("Fixture lifetime exceeded");
        } catch (const std::exception& error) {
            if (!stopping_.load()) { std::lock_guard lock(error_mutex_); error_ = error.what(); }
        }
    }
};

exui_theme_request preview(exui_version expected) {
    exui_theme_request result{};
    result.operation = EXUI_THEME_PREVIEW; result.expected = expected;
    result.origin = 11; result.request_id = 1; result.transaction = 99;
    result.changed = UINT64_C(1) << EXUI_THEME_ACCENT;
    result.values.value[EXUI_THEME_ACCENT] = 0x8de1d3;
    return result;
}
template<class F> void expect_error(F&& operation, DeviceErrorCode expected) {
    bool caught = false;
    try { operation(); }
    catch (const DeviceError& error) {
        caught = true;
        require(error.code() == expected, "Unexpected GatewayClient error classification");
    }
    require(caught, "GatewayClient accepted an injected failure");
}
void valid_exchange() {
    LoopbackFixture fixture;
    GatewayClient client;
    client.connect(fixture.url()); // Includes a real PROBE exchange.
    const auto state = client.theme_snapshot();
    require(client.connected() && state.version.epoch == 8128 && state.version.revision == 1, "Valid snapshot failed");
    require(state.supported_fields == EXUI_THEME_ALL && state.values.value[EXUI_THEME_ACCENT] == 0x65cfff, "Snapshot contents differ");
    require(client.theme_events(state.version).empty(), "Current version returned unexpected events");
    const auto event = client.theme_apply(preview(state.version));
    require(event.version.revision == 2 && event.values.value[EXUI_THEME_ACCENT] == 0x8de1d3, "Valid preview receipt failed");
    const auto events = client.theme_events(state.version);
    require(events.size() == 1 && events[0].version.revision == 2, "Valid delta sequence failed");
    client.disconnect(); fixture.finish();
    require(fixture.requests() == 5 && fixture.mutations() == 1, "Unexpected valid-path retransmission");
}
void mutation_failure(Fault fault, DeviceErrorCode expected, std::uint64_t expected_revision) {
    LoopbackFixture fixture(fault);
    GatewayClient client;
    client.connect(fixture.url());
    const auto state = client.theme_snapshot();
    expect_error([&] { (void)client.theme_apply(preview(state.version)); }, expected);
    require(!client.connected(), "Failed/indeterminate delivery did not retire gateway session");
    fixture.finish();
    require(fixture.requests() == 3 && fixture.mutations() == 1, "A failed mutation was replayed");
    require(fixture.revision() == expected_revision, "Synthetic delivery outcome is not the intended case");
}
void invalid_observation(Fault fault, DeviceErrorCode expected = DeviceErrorCode::protocol) {
    LoopbackFixture fixture(fault, EXUI_WIRE_SNAPSHOT);
    GatewayClient client;
    client.connect(fixture.url());
    expect_error([&] { (void)client.theme_snapshot(); }, expected);
    require(!client.connected(), "Malformed observation kept gateway session alive");
    fixture.finish();
    require(fixture.requests() == 2 && fixture.mutations() == 0 && fixture.revision() == 1,
        "Observation failure caused a write or retry");
}
void verified_conflict() {
    LoopbackFixture fixture(Fault::conflict);
    GatewayClient client;
    client.connect(fixture.url());
    const auto state = client.theme_snapshot();
    expect_error([&] { (void)client.theme_apply(preview(state.version)); }, DeviceErrorCode::conflict);
    require(client.connected(), "Verified owner conflict was treated as a broken transport");
    const auto current = client.theme_snapshot();
    require(current.version.revision == 2 && current.values.value[EXUI_THEME_ACCENT] == 0x334455,
        "Conflict refresh did not preserve the other editor's state");
    client.disconnect(); fixture.finish();
    require(fixture.requests() == 4 && fixture.mutations() == 1, "Conflict caused an automatic write retry");
}
} // namespace

int main() {
    try {
        Winsock winsock;
        valid_exchange();
        mutation_failure(Fault::not_sent, DeviceErrorCode::unavailable, 1);
        mutation_failure(Fault::stale_session, DeviceErrorCode::unavailable, 1);
        mutation_failure(Fault::unknown, DeviceErrorCode::indeterminate, 2);
        mutation_failure(Fault::dropped, DeviceErrorCode::indeterminate, 2);
        mutation_failure(Fault::malformed, DeviceErrorCode::indeterminate, 2);
        mutation_failure(Fault::missing_epoch, DeviceErrorCode::indeterminate, 2);
        mutation_failure(Fault::changed_epoch, DeviceErrorCode::indeterminate, 2);
        invalid_observation(Fault::content_type);
        invalid_observation(Fault::oversized);
        invalid_observation(Fault::missing_epoch);
        invalid_observation(Fault::changed_epoch, DeviceErrorCode::session_lost);
        verified_conflict();
        std::printf("Gateway transport: %u checks passed (own ephemeral loopback, synthetic owner; no USB/settings/keys)\n", checks);
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "Gateway transport test failed: %s\n", error.what());
        return 1;
    }
}
