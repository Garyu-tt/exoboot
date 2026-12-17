#pragma once
#include "exoboot_ui/generated/vectors.h"

namespace companion::assets {
// Existing UI/route indices stay stable. Drawing now uses canonical SVG paths.
enum class Icon : unsigned {
    Overview, Connection, Meapi, Ipmi, Update, Key, Boot, Files,
    Diagnostics, Modules, Notifications, Settings,
    System, Platform, Administration, Companion, Back, Brand, Charge, StorageSd,
    MenuAbout, MenuBootManager, MenuStorage, MenuHardware, MenuSetup,
    MenuVirtual, MenuUsb, MenuRemote, MenuMaintenance, MenuDiagnostics,
    MenuSecurity, MenuPower, MenuHome, MenuBoot, MenuDevice, MenuConnections, MenuSettings
};
constexpr Icon MenuIcon(unsigned id) noexcept {
    return static_cast<Icon>(id<17?static_cast<unsigned>(Icon::MenuAbout)+id:37u);
}
inline exv_id GetVector(Icon icon) noexcept {
    static constexpr exv_id legacy[]{EXV_DEVICE,EXV_USB,EXV_MEAPI,EXV_IPMI,EXV_UPDATE,EXV_KEY,
        EXV_PAYLOAD,EXV_FILES,EXV_DIAGNOSTICS,EXV_VIRTUAL,EXV_NOTIFICATIONS,EXV_SETTINGS,EXV_HOME,
        EXV_CPU,EXV_MAINTENANCE,EXV_COMPANION_DEVICES,EXV_BACK,EXV_BRAND_EXOBOOT,EXV_BATTERY,EXV_SD_CARD};
    const auto index=static_cast<unsigned>(icon);
    if(index<20)return legacy[index];
    if(index<37)return exv_route_icons[index-20];
    return EXV_COUNT;
}
} // namespace companion::assets
