/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_LINK_TELEMETRY_H
#define EXO_LINK_TELEMETRY_H
#include <stdint.h>
#include "../../../../../bdk/net/meapi_wlan.h"
#include "../../../../../bdk/usb/usb_session.h"

#define EXO_LINK_RATE_NA UINT32_MAX
static inline uint32_t exo_link_rate(uint64_t prev, uint64_t now, uint32_t ms)
{
    if (ms < 1000u || ms > 10000u || now < prev) return EXO_LINK_RATE_NA;
    uint64_t delta = now - prev;
    if (delta > UINT64_MAX / 1000u) return EXO_LINK_RATE_NA;
    uint64_t rate = delta * 1000u / ms;
    return rate >= UINT32_MAX ? EXO_LINK_RATE_NA : (uint32_t)rate;
}
static inline const char *exo_link_owner_label(unsigned owner)
{
    switch (owner) {
    case EXO_USB_NONE: return "none";
    case EXO_USB_UMS: return "mass storage";
    case EXO_USB_HID: return "HID";
    case EXO_USB_REMOTE: return "remote";
    case EXO_USB_PASSIVE: return "passive service";
    default: return "unknown";
    }
}
static inline const char *exo_link_phase_label(unsigned phase)
{
    switch (phase) {
    case EXO_USB_IDLE: return "idle";
    case EXO_USB_STARTING: return "starting";
    case EXO_USB_RUNNING: return "running";
    case EXO_USB_STOPPING: return "stopping";
    default: return "unknown";
    }
}
static inline const char *exo_link_wlan_label(enum nw_view_state state)
{
    switch (state) {
    case NW_VIEW_NO_SAMPLE: return "no sample";
    case NW_VIEW_EXPIRED: return "expired";
    case NW_VIEW_EMPTY: return "empty scan";
    case NW_VIEW_AVAILABLE: return "cached scan";
    default: return "invalid";
    }
}
#endif
