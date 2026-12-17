// SPDX-License-Identifier: GPL-2.0-only
#include "companion/telemetry.hpp"
#include "companion/telemetry_view.hpp"
#include <array>
#include <bit>
#include <cmath>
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

void CheckObservedTelemetry(const companion::TelemetrySnapshotV1& snapshot) {
    using namespace companion;
    const ObservedTelemetryV1 observed{snapshot, 100000, 17};
    const auto original = observed;
    // These are the existing firmware freshness budgets, not a new host TTL.
    constexpr std::array<std::uint64_t, 9> lifetimes{
        15000, 15000, 15000, 15000, 15000, 30000, 45000, 45000, 45000};
    for (std::size_t i = 0; i < lifetimes.size(); ++i) {
        const auto metric = static_cast<TelemetryMetric>(i);
        // Every fixture sample is already 1000 ms old at source capture.
        const auto expires_at = observed.request_started_ms + lifetimes[i] - 1000;
        Check(observed.FreshRaw(metric, observed.request_started_ms, 17) == snapshot.metrics[i].raw);
        Check(observed.FreshRaw(metric, expires_at - 1, 17) == snapshot.metrics[i].raw);
        Check(!observed.FreshRaw(metric, expires_at, 17));
        Check(!observed.FreshRaw(metric, expires_at + 1, 17));
        Check(!observed.FreshRaw(metric, observed.request_started_ms + (std::uint64_t{1} << 32), 17));
        Check(!observed.FreshRaw(metric, std::numeric_limits<std::uint64_t>::max(), 17));

        auto expired_source = observed;
        expired_source.snapshot.metrics[i].at_ms = static_cast<std::uint32_t>(
            expired_source.snapshot.device_ms - lifetimes[i]);
        Check(!expired_source.FreshRaw(metric, expired_source.request_started_ms, 17));
    }
    // A reply arriving at the exact remaining lifetime is already stale,
    // although the wire sample alone was valid when the device encoded it.
    Check(snapshot.FreshRaw(TelemetryMetric::SocCentiCelsius, snapshot.device_ms) == 4162);
    Check(!observed.FreshRaw(TelemetryMetric::SocCentiCelsius, 114000, 17));
    Check(observed.FreshRaw(TelemetryMetric::BatteryMicroamps, 100030, 17) == -250000);
    Check(observed.FreshRaw(TelemetryMetric::BatteryMilliwatts, 100030, 17) == -975);
    Check(observed.FreshRaw(TelemetryMetric::UiMicroseconds, 100030, 17) == 0);
    Check(!observed.FreshRaw(TelemetryMetric::SocCentiCelsius, 99999, 17));
    Check(!observed.FreshRaw(TelemetryMetric::SocCentiCelsius, 100000, 0));
    Check(!observed.FreshRaw(TelemetryMetric::SocCentiCelsius, 100000, 18));
    Check(!observed.FreshRaw(static_cast<TelemetryMetric>(99), 100000, 17));
    auto changed = observed;
    changed.session_epoch = 0;
    Check(!changed.FreshRaw(TelemetryMetric::SocCentiCelsius, 100000, 17));
    changed = observed;
    changed.snapshot.metrics[0].raw.reset();
    Check(!changed.FreshRaw(TelemetryMetric::SocCentiCelsius, 100000, 17));
    changed = observed;
    changed.snapshot.metrics[0].at_ms = changed.snapshot.device_ms + 1;
    Check(!changed.FreshRaw(TelemetryMetric::SocCentiCelsius, 100000, 17));
    for (const auto state : {TelemetryState::Unobserved, TelemetryState::Failed, TelemetryState::Stale}) {
        changed = observed;
        changed.snapshot.metrics[0].state = state;
        Check(!changed.FreshRaw(TelemetryMetric::SocCentiCelsius, 100000, 17));
    }
    changed = observed;
    changed.snapshot.device_ms = 50;
    changed.snapshot.metrics[0].at_ms = 0xfffffff0;
    Check(changed.FreshRaw(TelemetryMetric::SocCentiCelsius, 114933, 17) == 4162);
    Check(!changed.FreshRaw(TelemetryMetric::SocCentiCelsius, 114934, 17));
    changed = observed;
    changed.request_started_ms = std::numeric_limits<std::uint64_t>::max() - 100;
    Check(changed.FreshRaw(TelemetryMetric::SocCentiCelsius,
        std::numeric_limits<std::uint64_t>::max(), 17) == 4162);
    Check(!changed.FreshRaw(TelemetryMetric::SocCentiCelsius, 25, 17));
    // Host uptime zero is legitimate; zero session identity is not.
    changed = observed;
    changed.request_started_ms = 0;
    Check(changed.FreshRaw(TelemetryMetric::SocCentiCelsius, 0, 17) == 4162);
    Check(!ObservedTelemetryV1{}.FreshRaw(TelemetryMetric::SocCentiCelsius, 0, 17));
    Check(observed == original);
}

void CheckTelemetryProjection(const companion::TelemetrySnapshotV1& snapshot) {
    using namespace companion;
    UiState state;
    state.connection = UiConnection::Connected;
    state.key_imported = true;
    state.session_epoch = 17;
    state.language = UiLanguage::English;
    state.telemetry_observation = ObservedTelemetryV1{snapshot, 100000, 17};
    // An exactly representable value avoids testing a decimal rounding tie.
    state.telemetry_observation->snapshot.metrics[3].raw = -1250;
    // Stale preformatted UI data must not become the telemetry source.
    state.temperature_c = 999.0;
    state.battery_voltage_v = 999.0;
    state.telemetry = {{L"Old formatted value", L"999", L"V", "fixture.old"}};
    const auto original = state;
    const std::array<UiMetric, 9> expected{{
        {L"SoC temperature", L"41.62", L"°C", "meapi.telemetry.v1.0"},
        {L"Battery voltage", L"3.90", L"V", "meapi.telemetry.v1.1"},
        {L"Battery current", L"-0.25", L"A", "meapi.telemetry.v1.2"},
        {L"Battery power", L"-1.25", L"W", "meapi.telemetry.v1.3"},
        {L"UI time", L"0.00", L"ms", "meapi.telemetry.v1.4"},
        {L"PCB temperature", L"35.00", L"°C", "meapi.telemetry.v1.5"},
        {L"CPU clock", L"1020.00", L"MHz", "meapi.telemetry.v1.6"},
        {L"System clock", L"204.00", L"MHz", "meapi.telemetry.v1.7"},
        {L"Memory clock", L"1600.00", L"MHz", "meapi.telemetry.v1.8"}
    }};
    Check(CanShowConsoleTelemetry(state));
    const auto fresh = ProjectTelemetry(state, 100030);
    Check(fresh.metrics.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) Check(fresh.metrics[i] == expected[i]);
    Check(fresh.temperature_c && std::abs(*fresh.temperature_c - 41.62) < 1e-9);
    Check(fresh.battery_voltage_v && std::abs(*fresh.battery_voltage_v - 3.9) < 1e-9);
    Check(!state.battery_percent);
    const auto repeated = ProjectTelemetry(state, 100030);
    Check(repeated.metrics == fresh.metrics);
    Check(repeated.temperature_c == fresh.temperature_c &&
        repeated.battery_voltage_v == fresh.battery_voltage_v);

    const std::array<const wchar_t*, 9> russian{
        L"Температура SoC", L"Напряжение аккумулятора", L"Ток аккумулятора",
        L"Мощность аккумулятора", L"Время UI", L"Температура платы",
        L"Частота CPU", L"Системная частота", L"Частота памяти"};
    auto changed = state;
    changed.language = UiLanguage::Russian;
    const auto translated = ProjectTelemetry(changed, 100030);
    Check(translated.metrics.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        Check(translated.metrics[i].label == russian[i]);
        Check(translated.metrics[i].value == expected[i].value);
        Check(translated.metrics[i].unit == expected[i].unit);
        Check(translated.metrics[i].id == expected[i].id);
    }

    // One received source ages in place without another worker publication.
    const auto expired = ProjectTelemetry(state, 114000);
    Check(expired.metrics.size() == fresh.metrics.size());
    Check(!expired.temperature_c && !expired.battery_voltage_v);
    for (std::size_t i = 0; i < 5; ++i) {
        Check(expired.metrics[i].label == fresh.metrics[i].label);
        Check(expired.metrics[i].id == fresh.metrics[i].id);
        Check(expired.metrics[i].value == L"Stale observation");
        Check(expired.metrics[i].unit.empty());
    }
    for (std::size_t i = 5; i < 9; ++i) Check(expired.metrics[i] == fresh.metrics[i]);
    const auto pcb_expired = ProjectTelemetry(state, 129000);
    Check(pcb_expired.metrics[5].value == L"Stale observation");
    Check(pcb_expired.metrics[5].unit.empty());
    Check(pcb_expired.metrics[6] == fresh.metrics[6]);
    const auto all_expired = ProjectTelemetry(state, 144000);
    for (std::size_t i = 0; i < all_expired.metrics.size(); ++i) {
        const auto& metric = all_expired.metrics[i];
        Check(metric.value == L"Stale observation");
        Check(metric.unit.empty());
        Check(metric.id == expected[i].id);
    }

    const auto masked = [](const UiState& denied, bool access_without_observation = false) {
        Check(CanShowConsoleTelemetry(denied) == access_without_observation);
        const auto result = ProjectTelemetry(denied, 100030);
        Check(result.metrics.empty());
        Check(!result.temperature_c && !result.battery_voltage_v);
    };
    for (const auto connection : {UiConnection::Disconnected, UiConnection::Discovering,
                                 UiConnection::Connecting, UiConnection::Error}) {
        changed = state; changed.connection = connection; masked(changed);
    }
    for (bool UiState::*flag : {&UiState::offline_mode, &UiState::guest_mode,
                              &UiState::guest_transition, &UiState::gateway_mode}) {
        changed = state; changed.*flag = true; masked(changed);
    }
    changed = state; changed.key_imported = false; masked(changed);
    changed = state; changed.session_epoch = 0; masked(changed);
    changed = state; ++changed.session_epoch; masked(changed, true);
    changed = state; changed.telemetry_observation->session_epoch = 0; masked(changed, true);
    changed = state; ++changed.telemetry_observation->session_epoch; masked(changed, true);
    changed = state; changed.telemetry_observation.reset(); masked(changed, true);

    changed = state;
    auto& samples = changed.telemetry_observation->snapshot.metrics;
    samples[0].state = TelemetryState::Failed; samples[0].raw.reset();
    samples[1].state = TelemetryState::Unobserved; samples[1].raw.reset(); samples[1].at_ms = 0;
    samples[2].state = TelemetryState::Stale; samples[2].raw.reset();
    const auto unavailable = ProjectTelemetry(changed, 100030);
    Check(!unavailable.temperature_c && !unavailable.battery_voltage_v);
    Check(unavailable.metrics[0].value == L"Read failed");
    Check(unavailable.metrics[1].value == L"No observation");
    Check(unavailable.metrics[2].value == L"Stale observation");
    for (std::size_t i = 0; i < 3; ++i) Check(unavailable.metrics[i].unit.empty());
    Check(unavailable.metrics[3] == fresh.metrics[3]);
    Check(unavailable.metrics[4] == fresh.metrics[4]);
    changed.language = UiLanguage::Russian;
    const auto unavailable_ru = ProjectTelemetry(changed, 100030);
    Check(unavailable_ru.metrics[0].value == L"Ошибка чтения");
    Check(unavailable_ru.metrics[1].value == L"Нет измерения");
    Check(unavailable_ru.metrics[2].value == L"Устаревшее измерение");

    changed = state;
    changed.telemetry_observation->snapshot.metrics[0].raw = 0;
    changed.telemetry_observation->snapshot.metrics[1].raw = 0;
    const auto zero = ProjectTelemetry(changed, 100030);
    Check(zero.temperature_c == 0.0 && zero.battery_voltage_v == 0.0);
    Check(zero.metrics[0].value == L"0.00" && zero.metrics[0].unit == L"°C");
    Check(zero.metrics[1].value == L"0.00" && zero.metrics[1].unit == L"V");
    Check(zero.metrics[2] == fresh.metrics[2]);
    Check(!changed.battery_percent);

    const auto backwards = ProjectTelemetry(state, 99999);
    Check(!backwards.temperature_c && !backwards.battery_voltage_v);
    Check(backwards.metrics.size() == 9);
    for (const auto& metric : backwards.metrics) {
        Check(metric.value == L"Stale observation");
        Check(metric.unit.empty());
    }
    Check(state == original);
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
        CheckObservedTelemetry(snapshot);
        CheckTelemetryProjection(snapshot);
        std::cout << "Telemetry v1: " << checks << " checks passed (synthetic replies and host-time UI projections only)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
