// SPDX-License-Identifier: GPL-2.0-only
#include "companion/telemetry.hpp"
#include <bit>
#include <limits>

namespace companion {

const TelemetrySample* TelemetrySnapshotV1::Get(TelemetryMetric metric) const noexcept {
    const auto id = static_cast<std::size_t>(metric);
    return id < metrics.size() ? &metrics[id] : nullptr;
}

std::uint32_t TelemetryIntervalMs(TelemetryMetric metric) noexcept {
    switch (metric) {
    case TelemetryMetric::PcbCelsius: return 10000;
    case TelemetryMetric::CpuKilohertz:
    case TelemetryMetric::SystemKilohertz:
    case TelemetryMetric::EmcKilohertz: return 15000;
    case TelemetryMetric::SocCentiCelsius:
    case TelemetryMetric::BatteryMillivolts:
    case TelemetryMetric::BatteryMicroamps:
    case TelemetryMetric::BatteryMilliwatts:
    case TelemetryMetric::UiMicroseconds: return 5000;
    default: return 0;
    }
}

std::optional<std::int32_t> TelemetrySnapshotV1::FreshRaw(
    TelemetryMetric metric, std::uint32_t now_device_ms) const noexcept {
    const auto* sample = Get(metric);
    const auto interval = TelemetryIntervalMs(metric);
    if (!sample || !interval || sample->state != TelemetryState::Valid ||
        !sample->raw || now_device_ms - sample->at_ms >= 3 * interval) return std::nullopt;
    return sample->raw;
}

std::optional<std::int32_t> ObservedTelemetryV1::FreshRaw(
    TelemetryMetric metric, std::uint64_t now_host_ms,
    std::uint64_t current_session_epoch) const noexcept {
    if (!session_epoch || current_session_epoch != session_epoch ||
        now_host_ms < request_started_ms) return std::nullopt;
    const auto value = snapshot.FreshRaw(metric, snapshot.device_ms);
    if (!value) return std::nullopt;
    // FreshRaw above proves that Get succeeds and source_age is below the
    // metric lifetime. Subtract the source age first: adding arbitrary host
    // elapsed time could overflow or revive an expired value after wraparound.
    const auto source_age = static_cast<std::uint32_t>(
        snapshot.device_ms - snapshot.Get(metric)->at_ms);
    const auto lifetime = std::uint64_t{3} * TelemetryIntervalMs(metric);
    const auto elapsed = now_host_ms - request_started_ms;
    if (elapsed >= lifetime - source_age) return std::nullopt;
    return value;
}

TelemetrySnapshotV1 DecodeTelemetryV1(std::span<const std::uint8_t> bytes) {
    if (bytes.size() != kTelemetryV1Bytes || protocol::read_u32(bytes) != kTelemetryV1 ||
        protocol::read_u32(bytes, 4) != kTelemetryV1Count)
        throw protocol::ProtocolError("Invalid telemetry v1 schema or length");
    TelemetrySnapshotV1 result;
    result.device_ms = protocol::read_u32(bytes, 8);
    for (std::size_t i = 0; i < result.metrics.size(); ++i) {
        const auto offset = 12 + 16 * i;
        if (protocol::read_u32(bytes, offset) != i)
            throw protocol::ProtocolError("Invalid telemetry metric identity");
        auto& sample = result.metrics[i];
        sample.at_ms = protocol::read_u32(bytes, offset + 4);
        const auto value = std::bit_cast<std::int32_t>(protocol::read_u32(bytes, offset + 8));
        const auto state = protocol::read_u32(bytes, offset + 12);
        const bool missing = value == std::numeric_limits<std::int32_t>::min();
        if (state > static_cast<std::uint32_t>(TelemetryState::Stale) ||
            (state == static_cast<std::uint32_t>(TelemetryState::Valid)) == missing ||
            (state == static_cast<std::uint32_t>(TelemetryState::Unobserved) && sample.at_ms))
            throw protocol::ProtocolError("Invalid telemetry sample state or sentinel");
        sample.state = static_cast<TelemetryState>(state);
        if (sample.state == TelemetryState::Valid) sample.raw = value;
    }
    return result;
}

TelemetrySnapshotV1 DecodeTelemetryV1(const protocol::Reply& reply) {
    if (reply.status != protocol::LinkStatus::ok || reply.a != kTelemetryV1 ||
        reply.b != kTelemetryV1Bytes || reply.data.size() != kTelemetryV1Bytes)
        throw protocol::ProtocolError("Invalid telemetry v1 reply envelope");
    return DecodeTelemetryV1(reply.data);
}

} // namespace companion
