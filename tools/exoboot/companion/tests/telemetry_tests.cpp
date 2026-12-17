// SPDX-License-Identifier: GPL-2.0-only
#include "companion/telemetry.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
unsigned checks;
void Check(bool condition) {
    ++checks;
    if (!condition) throw std::runtime_error("Telemetry check failed: " + std::to_string(checks));
}
void Put(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (i * 8));
}
template<class Action> void Reject(Action action) {
    bool rejected = false;
    try { action(); } catch (const companion::protocol::ProtocolError&) { rejected = true; }
    Check(rejected);
}
}

int main() {
    using namespace companion;
    try {
        std::vector<std::uint8_t> bytes(kTelemetryV1Bytes);
        Put(bytes, 0, 1); Put(bytes, 4, 9); Put(bytes, 8, 10000);
        constexpr std::array<std::int32_t, 9> values{
            4162, 3900, -250000, -975, 0, 35, 1020000, 204000, 1600000};
        for (std::size_t i = 0; i < 9; ++i) {
            Put(bytes, 12 + 16 * i, static_cast<std::uint32_t>(i));
            Put(bytes, 16 + 16 * i, 9000);
            Put(bytes, 20 + 16 * i, std::bit_cast<std::uint32_t>(values[i]));
            Put(bytes, 24 + 16 * i, 1);
        }
        auto snapshot = DecodeTelemetryV1(bytes);
        Check(snapshot.device_ms == 10000);
        for (std::size_t i = 0; i < 9; ++i) Check(snapshot.metrics[i].raw == values[i]);
        Check(snapshot.FreshRaw(TelemetryMetric::BatteryMicroamps, 10000) == -250000);
        Check(snapshot.FreshRaw(TelemetryMetric::UiMicroseconds, 10000) == 0);
        Check(snapshot.FreshRaw(TelemetryMetric::SocCentiCelsius, 23999) == 4162);
        Check(!snapshot.FreshRaw(TelemetryMetric::SocCentiCelsius, 24000));
        Check(snapshot.FreshRaw(TelemetryMetric::CpuKilohertz, 53999) == 1020000);
        Check(!snapshot.FreshRaw(TelemetryMetric::CpuKilohertz, 54000));
        Check(!snapshot.Get(static_cast<TelemetryMetric>(99)));
        for (std::size_t length = 0; length < bytes.size(); ++length)
            Reject([&] { DecodeTelemetryV1(std::span(bytes).first(length)); });
        auto changed = bytes; changed.push_back(0);
        Reject([&] { DecodeTelemetryV1(changed); });
        for (std::size_t i = 0; i < 9; ++i) {
            changed = bytes; Put(changed, 12 + 16 * i, static_cast<std::uint32_t>((i + 1) % 9));
            Reject([&] { DecodeTelemetryV1(changed); });
            changed = bytes; Put(changed, 24 + 16 * i, 4);
            Reject([&] { DecodeTelemetryV1(changed); });
            changed = bytes; Put(changed, 20 + 16 * i, 0x80000000);
            Reject([&] { DecodeTelemetryV1(changed); });
            for (std::uint32_t state : {0u, 2u, 3u}) {
                changed = bytes; Put(changed, 24 + 16 * i, state);
                Reject([&] { DecodeTelemetryV1(changed); });
                Put(changed, 20 + 16 * i, 0x80000000);
                if (!state) {
                    Reject([&] { DecodeTelemetryV1(changed); });
                    Put(changed, 16 + 16 * i, 0);
                }
                const auto missing = DecodeTelemetryV1(changed);
                Check(!missing.metrics[i].raw);
                Check(!missing.FreshRaw(static_cast<TelemetryMetric>(i), 10000));
            }
        }
        changed = bytes; Put(changed, 0, 4);
        Reject([&] { DecodeTelemetryV1(changed); });
        changed = bytes; Put(changed, 4, 8);
        Reject([&] { DecodeTelemetryV1(changed); });
        changed = bytes; Put(changed, 8, 50); Put(changed, 16, 0xfffffff0);
        auto wrapped = DecodeTelemetryV1(changed);
        Check(wrapped.FreshRaw(TelemetryMetric::SocCentiCelsius, 50) == 4162);
        Check(!wrapped.FreshRaw(TelemetryMetric::SocCentiCelsius, 14984));
        protocol::Reply reply{protocol::LinkStatus::ok, 1, kTelemetryV1Bytes, bytes};
        Check(DecodeTelemetryV1(reply) == snapshot);
        reply.status = protocol::LinkStatus::denied;
        Reject([&] { DecodeTelemetryV1(reply); });
        reply.status = protocol::LinkStatus::ok; reply.a = 2;
        Reject([&] { DecodeTelemetryV1(reply); });
        reply.a = 1; --reply.b;
        Reject([&] { DecodeTelemetryV1(reply); });
        std::cout << "Telemetry v1: " << checks << " checks passed (synthetic reply bytes only)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
