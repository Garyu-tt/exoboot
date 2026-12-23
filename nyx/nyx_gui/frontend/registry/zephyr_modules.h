/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ZEPHYR_MODULES_H
#define EXO_ZEPHYR_MODULES_H
#include "root_routes.h"

/* Presentation registry: stable independent IDs, no hardware ownership.
 * A native route exposes existing tools only, not runtime capability.
 * Future providers must report qualified capabilities separately. */
enum exo_zephyr_module_id {
    EXO_ZEPHYR_MEDIA, EXO_ZEPHYR_CONNECTIVITY, EXO_ZEPHYR_MEAPI,
    EXO_ZEPHYR_HARDWARE, EXO_ZEPHYR_DIAGNOSTICS, EXO_ZEPHYR_SETTINGS,
    EXO_ZEPHYR_POWER, EXO_ZEPHYR_ASMODEUS, EXO_ZEPHYR_BLUETOOTH,
    EXO_ZEPHYR_AUDIO, EXO_ZEPHYR_DISPLAY, EXO_ZEPHYR_ETHERNET,
    EXO_ZEPHYR_COUNT
};
enum exo_zephyr_access {
    EXO_ZEPHYR_UNAVAILABLE, EXO_ZEPHYR_NATIVE_MENU, EXO_ZEPHYR_NATIVE_READ
};
struct exo_zephyr_module {
    unsigned id, route;
    enum exo_zephyr_access access;
    const char *key, *title, *description;
};
static const struct exo_zephyr_module exo_zephyr_modules[EXO_ZEPHYR_COUNT] = {
    {EXO_ZEPHYR_MEDIA, EXO_PAGE_VIRTUAL, EXO_ZEPHYR_NATIVE_MENU,
        "virtual-media", "Virtual Media", "ISO and disk inspection. Guest USB hotplug unavailable."},
    {EXO_ZEPHYR_CONNECTIVITY, EXO_PAGE_USB, EXO_ZEPHYR_NATIVE_MENU,
        "connectivity", "Connectivity", "USB tools and saved Wi-Fi profiles; live Wi-Fi not ready."},
    {EXO_ZEPHYR_MEAPI, EXO_PAGE_MANAGEMENT, EXO_ZEPHYR_NATIVE_MENU,
        "meapi", "MEAPI", "Existing authenticated management tools."},
    {EXO_ZEPHYR_HARDWARE, EXO_PAGE_HARDWARE, EXO_ZEPHYR_NATIVE_READ,
        "hardware", "Hardware", "Existing board and system information."},
    {EXO_ZEPHYR_DIAGNOSTICS, EXO_PAGE_DIAGNOSTICS, EXO_ZEPHYR_NATIVE_MENU,
        "diagnostics", "Diagnostics", "Existing tests and diagnostics."},
    {EXO_ZEPHYR_SETTINGS, EXO_PAGE_SETUP, EXO_ZEPHYR_NATIVE_MENU,
        "settings", "System Settings", "Existing firmware options."},
    {EXO_ZEPHYR_POWER, EXO_PAGE_POWER, EXO_ZEPHYR_NATIVE_MENU,
        "power", "Power", "Open existing restart and shutdown controls."},
    {EXO_ZEPHYR_ASMODEUS, EXO_PAGE_COUNT, EXO_ZEPHYR_UNAVAILABLE,
        "asmodeus", "ASMODEUS", "Runtime policy provider not integrated."},
    {EXO_ZEPHYR_BLUETOOTH, EXO_PAGE_COUNT, EXO_ZEPHYR_UNAVAILABLE,
        "bluetooth", "Bluetooth / Controllers", "Supported wireless controller adapter required."},
    {EXO_ZEPHYR_AUDIO, EXO_PAGE_COUNT, EXO_ZEPHYR_UNAVAILABLE,
        "audio", "Audio", "Supported OS audio adapter required."},
    {EXO_ZEPHYR_DISPLAY, EXO_PAGE_COUNT, EXO_ZEPHYR_UNAVAILABLE,
        "display", "Display", "Runtime display adapter required."},
    {EXO_ZEPHYR_ETHERNET, EXO_PAGE_COUNT, EXO_ZEPHYR_UNAVAILABLE,
        "ethernet", "Ethernet", "Supported network provider required."}
};
static inline const struct exo_zephyr_module *exo_zephyr_module_for(unsigned id)
{
    return id<EXO_ZEPHYR_COUNT?&exo_zephyr_modules[id]:0;
}
static inline unsigned exo_zephyr_route_for(unsigned id)
{
    const struct exo_zephyr_module *m=exo_zephyr_module_for(id);
    if(!m||(m->access!=EXO_ZEPHYR_NATIVE_MENU&&m->access!=EXO_ZEPHYR_NATIVE_READ)||
       m->route>=EXO_LEGACY_COUNT)return EXO_PAGE_COUNT;
    return m->route;
}
enum { EXO_ZEPHYR_ROW_START=88, EXO_ZEPHYR_ROW_STEP=62,
       EXO_ZEPHYR_BOTTOM_PAD=22 };
static inline unsigned exo_zephyr_content_height(void)
{
    return EXO_ZEPHYR_ROW_START+EXO_ZEPHYR_COUNT*EXO_ZEPHYR_ROW_STEP+
           EXO_ZEPHYR_BOTTOM_PAD;
}
#endif
