/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ZEPHYR_NATIVE_CAPS_H
#define EXO_ZEPHYR_NATIVE_CAPS_H
#include "zephyr_modules.h"
#include "../../../../exoboot/core/zephyr_capabilities.h"

/* Nyx observes the existence of native menu routes, not live hardware.
 * No runtime provider is registered by this adapter. */
static inline int exo_zephyr_native_snapshot(struct exo_zcap_registry *r)
{
    if(exo_zcap_init(r,EXO_ZCTX_PREBOOT,1))return -1;
    static const struct {unsigned id;enum exo_zcap_state state;} observations[]={
        {EXO_ZCAP_MEDIA_INSPECT,EXO_ZCAP_MENU_ONLY},
        {EXO_ZCAP_MEDIA_HOTPLUG,EXO_ZCAP_UNAVAILABLE},
        {EXO_ZCAP_USB_TOOLS,EXO_ZCAP_MENU_ONLY},
        {EXO_ZCAP_WIFI_PROFILES,EXO_ZCAP_MENU_ONLY},
        {EXO_ZCAP_WIFI_LINK,EXO_ZCAP_UNAVAILABLE},
        {EXO_ZCAP_MEAPI_LOCAL,EXO_ZCAP_MENU_ONLY},
        {EXO_ZCAP_MEAPI_REMOTE,EXO_ZCAP_UNKNOWN},
        {EXO_ZCAP_HARDWARE_INFO,EXO_ZCAP_READ_ONLY},
        {EXO_ZCAP_DIAGNOSTICS,EXO_ZCAP_MENU_ONLY},
        {EXO_ZCAP_SETTINGS,EXO_ZCAP_MENU_ONLY},
        {EXO_ZCAP_POWER_MENU,EXO_ZCAP_MENU_ONLY},
        {EXO_ZCAP_ASMODEUS_TELEMETRY,EXO_ZCAP_UNAVAILABLE},
        {EXO_ZCAP_ASMODEUS_POLICY,EXO_ZCAP_UNAVAILABLE},
        {EXO_ZCAP_BLUETOOTH,EXO_ZCAP_UNAVAILABLE},
        {EXO_ZCAP_AUDIO,EXO_ZCAP_UNAVAILABLE},
        {EXO_ZCAP_DISPLAY,EXO_ZCAP_UNAVAILABLE},
        {EXO_ZCAP_ETHERNET,EXO_ZCAP_UNAVAILABLE}
    };
    for(unsigned i=0;i<sizeof observations/sizeof observations[0];++i){
        unsigned id=observations[i].id;
        if(exo_zcap_publish(r,id,exo_zcap_owner_for(id),r->epoch,1,observations[i].state))return -1;
    }
    return 0;
}
static inline unsigned exo_zephyr_primary_cap(unsigned module)
{
    static const unsigned ids[EXO_ZEPHYR_COUNT]={
        EXO_ZCAP_MEDIA_INSPECT, EXO_ZCAP_USB_TOOLS, EXO_ZCAP_MEAPI_LOCAL,
        EXO_ZCAP_HARDWARE_INFO, EXO_ZCAP_DIAGNOSTICS, EXO_ZCAP_SETTINGS,
        EXO_ZCAP_POWER_MENU, EXO_ZCAP_ASMODEUS_TELEMETRY, EXO_ZCAP_BLUETOOTH,
        EXO_ZCAP_AUDIO, EXO_ZCAP_DISPLAY, EXO_ZCAP_ETHERNET
    };
    return module<EXO_ZEPHYR_COUNT?ids[module]:EXO_ZCAP_COUNT;
}
static inline unsigned exo_zephyr_native_route(const struct exo_zcap_registry *r,unsigned module)
{
    if(!exo_zcap_valid(r)||r->context!=EXO_ZCTX_PREBOOT)return EXO_PAGE_COUNT;
    enum exo_zcap_state state=exo_zcap_get(r,exo_zephyr_primary_cap(module));
    if(state!=EXO_ZCAP_MENU_ONLY&&state!=EXO_ZCAP_READ_ONLY)return EXO_PAGE_COUNT;
    return exo_zephyr_route_for(module);
}
#endif
