// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "companion/ui_model.hpp"

namespace companion {

struct UiTelemetryProjection {
    std::vector<UiMetric> metrics;
    std::optional<double> temperature_c;
    std::optional<double> battery_voltage_v;
};

bool CanShowConsoleTelemetry(const UiState&) noexcept;

// Pure projection of the one received v1 observation. No I/O, sampler, saved
// configuration, battery-percentage estimate or cached formatted owner values.
UiTelemetryProjection ProjectTelemetry(const UiState&, std::uint64_t now_host_ms);

} // namespace companion
