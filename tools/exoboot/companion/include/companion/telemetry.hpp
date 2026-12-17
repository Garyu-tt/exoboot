// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "companion/protocol.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace companion {

// Existing authenticated read contract in Exoboot branch
// 46b741f4f51efd6525c22e1aa53caa2538a34815, retained by merge 575b521d.
// Absent on the original fbf9cde4 baseline; rejection means unsupported.
inline constexpr std::uint32_t kTelemetrySnapshotOpcode = 0x21c;
inline constexpr std::uint32_t kTelemetryV1 = 1;
inline constexpr std::size_t kTelemetryV1Count = 9;
inline constexpr std::size_t kTelemetryV1Bytes = 12 + 16 * kTelemetryV1Count;
// MA_TELEMETRY_SNAPSHOT with no version word requests the firmware's v1 ABI.
// DeviceClient appends the existing HMAC; this is not a public/Guest command.
inline constexpr std::array<std::uint8_t, 4> kTelemetryV1Request{0x1c, 0x02, 0x00, 0x00};

enum class TelemetryMetric : std::uint32_t {
    SocCentiCelsius, BatteryMillivolts, BatteryMicroamps, BatteryMilliwatts,
    UiMicroseconds, PcbCelsius, CpuKilohertz, SystemKilohertz, EmcKilohertz
};
enum class TelemetryState : std::uint32_t { Unobserved, Valid, Failed, Stale };

struct TelemetrySample {
    std::uint32_t at_ms{};
    std::optional<std::int32_t> raw;
    TelemetryState state{TelemetryState::Unobserved};
    bool operator==(const TelemetrySample&) const = default;
};

struct TelemetrySnapshotV1 {
    std::uint32_t device_ms{};
    std::array<TelemetrySample, kTelemetryV1Count> metrics;

    const TelemetrySample* Get(TelemetryMetric) const noexcept;
    // Uses firmware's wrap-safe uint32 time subtraction and 3x interval.
    // Zero and negative measured values are retained. Failed/unobserved/stale
    // samples, or samples that aged since the observation, have no fresh value.
    std::optional<std::int32_t> FreshRaw(TelemetryMetric, std::uint32_t now_device_ms) const noexcept;
    bool operator==(const TelemetrySnapshotV1&) const = default;
};

// Ephemeral observation, bound to the caller's current authenticated session.
// Capture the monotonic host time before requesting the source snapshot. The
// full request/delivery delay consumes freshness; receiving a delayed response
// never resets the lifetime of an already old device sample.
struct ObservedTelemetryV1 {
    TelemetrySnapshotV1 snapshot{};
    std::uint64_t request_started_ms{};
    std::uint64_t session_epoch{};

    std::optional<std::int32_t> FreshRaw(TelemetryMetric,
        std::uint64_t now_host_ms, std::uint64_t current_session_epoch) const noexcept;
    bool operator==(const ObservedTelemetryV1&) const = default;
};

std::uint32_t TelemetryIntervalMs(TelemetryMetric) noexcept;
// Payload only; transport additionally validates success/a=1/b=156 below.
// Throws protocol::ProtocolError for malformed lengths, IDs, states or sentinel.
TelemetrySnapshotV1 DecodeTelemetryV1(std::span<const std::uint8_t>);
TelemetrySnapshotV1 DecodeTelemetryV1(const protocol::Reply&);

} // namespace companion
