#pragma once

#include <cstdint>
#include <span>

// Generated only from verified upstream pixels. Run the documented server-side
// generator with the matching res.pak; no substitute glyphs are bundled here.
#include "companion/generated/upstream_icon_data.hpp"

namespace companion::assets {

// The first twelve entries deliberately follow UiPage's existing leaf order.
// Existing entries retain their indices; additional source glyphs are appended.
enum class Icon : unsigned {
    Overview, Connection, Meapi, Ipmi, Update, Key, Boot, Files,
    Diagnostics, Modules, Notifications, Settings,
    System, Platform, Administration, Companion, Back, Brand,
    Charge, StorageSd,
    MenuAbout, MenuBootManager, MenuStorage, MenuHardware, MenuSetup,
    MenuVirtual, MenuUsb, MenuRemote, MenuMaintenance, MenuDiagnostics,
    MenuSecurity, MenuPower, MenuHome, MenuBoot, MenuDevice,
    MenuConnections, MenuSettings
};

struct IconBitmapView {
    unsigned width{}, height{};
    // Top-down, tightly packed, 8-bit coverage. Render with the requested theme
    // foreground color; this is an alpha mask, not premultiplied BGRA pixels.
    std::span<const std::uint8_t> alpha;
};

static_assert(detail::kIcons.size() == static_cast<unsigned>(Icon::MenuSettings) + 1);

// The shared catalog uses original Exoboot route IDs 0..16. An invalid route
// produces an empty bitmap through GetIcon, never an unrelated fallback glyph.
constexpr Icon MenuIcon(unsigned route_icon) noexcept {
    return static_cast<Icon>(route_icon < 17 ?
        static_cast<unsigned>(Icon::MenuAbout) + route_icon : detail::kIcons.size());
}

constexpr IconBitmapView GetIcon(Icon icon) noexcept {
    const auto index = static_cast<unsigned>(icon);
    if (index >= detail::kIcons.size()) return {};
    const auto& value = detail::kIcons[index];
    return {value.width, value.height,
            std::span<const std::uint8_t>(detail::kAlpha).subspan(value.offset, value.size)};
}

} // namespace companion::assets
