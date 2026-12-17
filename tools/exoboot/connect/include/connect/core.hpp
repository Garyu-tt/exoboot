// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace exoboot::connect {

// The existing server binds the numeric IPv4 loopback address, expects its
// exact Host authority and exposes a root console. No DNS, paths or redirects.
struct Endpoint {
    std::uint16_t port{8765};
    std::string authority() const;
    std::string url() const;
    bool operator==(const Endpoint&) const = default;
};
std::optional<Endpoint> ParseEndpoint(std::string_view url, std::string& error);

enum class Source { DesktopSession, HeadlessSession, Demo };
struct Capabilities {
    bool status{}, snapshot{}, input{}, power{}, update{}, websocket{};
    bool operator==(const Capabilities&) const = default;
};
struct GatewayStatus {
    Source source{Source::Demo};
    bool connected{}, frame_available{};
    std::uint64_t epoch{}, frame_id{};
    std::optional<std::uint64_t> frame_age_ms, wire_bytes, capture_ms;
    std::string message, power_state, power_message;
    Capabilities capabilities;
    bool operator==(const GatewayStatus&) const = default;
};

// Bounded strict JSON: duplicate keys, malformed UTF-8, invalid integers,
// excessive nesting, unknown schema/source and contradictory frames fail.
std::optional<GatewayStatus> ParseStatus(std::string_view json, std::string& error);

enum class ResultKind { None, Success, Unavailable, Denied, Unsupported, Error };
struct Observation {
    ResultKind kind{ResultKind::None};
    std::optional<GatewayStatus> gateway;
    std::string detail;
    Endpoint endpoint;
    std::uint64_t configuration{}, received_ms{};
    unsigned http_status{}, native_error{};
};
enum class Phase {
    OfflinePreview, Paused, Checking, WaitingForDevice, DeviceDetected,
    MultipleDevices, GatewayUnavailable, GatewayError, AccessDenied,
    Unsupported, Demonstration, GuestObservation, WaitingForSession,
    Reconnecting, Ready
};
struct Inputs {
    bool offline{}, paused{}, guest{}, checking{}, previously_online{};
    unsigned present_devices{};
    std::uint64_t configuration{}, now_ms{};
};
struct ViewState {
    Phase phase{Phase::Checking};
    bool may_open{}, show_frame_wait{}, current_observation{};
    std::uint64_t epoch{};
};
inline constexpr std::uint64_t kObservationLifetimeMs=6500;
ViewState Reduce(const Inputs&, const Observation&);

struct OpenIntent {
    Endpoint endpoint;
    std::uint64_t configuration{}, epoch{}, request_ticket{};
};
// A click queues another status read; a stale notification cannot open a
// different connection, a synthetic source or a newly configured authority.
bool CanCompleteOpen(const OpenIntent&, const Inputs&, const Observation&,
                     std::uint64_t completed_request_ticket);

// Presentation dedup only; it never participates in device authorization.
struct TransitionKey {
    Phase phase{};
    std::uint64_t configuration{}, epoch{};
    bool operator==(const TransitionKey&) const = default;
};
TransitionKey NotificationKey(const Inputs&, const ViewState&);
bool ShouldNotify(const TransitionKey* previous, const TransitionKey& current,
                  bool enabled, bool guest, bool offline);

} // namespace exoboot::connect
