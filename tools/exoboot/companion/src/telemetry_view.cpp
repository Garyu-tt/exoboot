// SPDX-License-Identifier: GPL-2.0-only
#include "companion/telemetry_view.hpp"
#include <iomanip>
#include <iterator>
#include <locale>
#include <sstream>
#include <utility>

namespace companion {

bool CanShowConsoleTelemetry(const UiState& state) noexcept {
    return state.connection == UiConnection::Connected && !state.offline_mode &&
        !state.guest_mode && !state.guest_transition && !state.gateway_mode &&
        state.key_imported && state.session_epoch != 0;
}

UiTelemetryProjection ProjectTelemetry(const UiState& state, std::uint64_t now_host_ms) {
    UiTelemetryProjection result;
    if (!CanShowConsoleTelemetry(state) || !state.telemetry_observation ||
        state.telemetry_observation->session_epoch != state.session_epoch) return result;

    const auto& observation = *state.telemetry_observation;
    const bool russian = state.language == UiLanguage::Russian;
    constexpr const wchar_t* english[]{L"SoC temperature", L"Battery voltage", L"Battery current",
        L"Battery power", L"UI time", L"PCB temperature", L"CPU clock", L"System clock", L"Memory clock"};
    constexpr const wchar_t* translated[]{L"Температура SoC", L"Напряжение аккумулятора", L"Ток аккумулятора",
        L"Мощность аккумулятора", L"Время UI", L"Температура платы", L"Частота CPU", L"Системная частота", L"Частота памяти"};
    constexpr const wchar_t* units[]{L"°C", L"V", L"A", L"W", L"ms", L"°C", L"MHz", L"MHz", L"MHz"};
    constexpr double divisors[]{100.0, 1000.0, 1000000.0, 1000.0, 1000.0, 1.0, 1000.0, 1000.0, 1000.0};
    static_assert(std::size(english) == kTelemetryV1Count && std::size(translated) == kTelemetryV1Count &&
                  std::size(units) == kTelemetryV1Count && std::size(divisors) == kTelemetryV1Count);
    result.metrics.reserve(kTelemetryV1Count);
    for (std::size_t index = 0; index < kTelemetryV1Count; ++index) {
        const auto metric = static_cast<TelemetryMetric>(index);
        const auto raw = observation.FreshRaw(metric, now_host_ms, state.session_epoch);
        std::wstring value;
        if (raw) {
            const auto scaled = static_cast<double>(*raw) / divisors[index];
            std::wostringstream formatted;
            formatted.imbue(std::locale::classic());
            formatted << std::fixed << std::setprecision(2) << scaled;
            value = formatted.str();
            if (metric == TelemetryMetric::SocCentiCelsius) result.temperature_c = scaled;
            if (metric == TelemetryMetric::BatteryMillivolts) result.battery_voltage_v = scaled;
        } else if (observation.snapshot.metrics[index].state == TelemetryState::Failed) {
            value = russian ? L"Ошибка чтения" : L"Read failed";
        } else if (observation.snapshot.metrics[index].state == TelemetryState::Unobserved) {
            value = russian ? L"Нет измерения" : L"No observation";
        } else {
            value = russian ? L"Устаревшее измерение" : L"Stale observation";
        }
        result.metrics.push_back({russian ? translated[index] : english[index], std::move(value),
            raw ? units[index] : L"", "meapi.telemetry.v1." + std::to_string(index)});
    }
    return result;
}

} // namespace companion
