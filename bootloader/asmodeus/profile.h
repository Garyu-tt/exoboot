/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef ASMODEUS_PROFILE_H
#define ASMODEUS_PROFILE_H
#include <stdint.h>

/* R01: pure profile precedence; no MMIO, firmware or OS calls. */
enum as_mode { AS_HANDHELD, AS_CHARGING, AS_USB, AS_OFFICIAL, AS_DOCKED, AS_MODE_COUNT };
enum as_domain { AS_CPU, AS_GPU, AS_EMC, AS_LCD, AS_DOMAIN_COUNT };
enum as_source { AS_STOCK, AS_GLOBAL, AS_APP, AS_TEMP };
enum as_charger { AS_NO_CHARGER, AS_GENERIC_CHARGER, AS_USB_CHARGER, AS_OFFICIAL_CHARGER };
struct as_profile { uint32_t target[AS_MODE_COUNT][AS_DOMAIN_COUNT]; };
struct as_context { unsigned docked; enum as_charger charger; };
struct as_choice { uint32_t requested; enum as_source source; enum as_mode mode; };

/* 0 means inherit. Targets are requests, not validated hardware settings.
 * Candidate order is an explicit R01 interpretation pending trace parity.
 * No fallthrough from USB to official (or vice versa).
 */
static inline struct as_choice as_resolve(const uint32_t *temporary,
    const struct as_profile *app, const struct as_profile *global,
    struct as_context ctx, enum as_domain domain)
{
    struct as_choice result = {0, AS_STOCK, AS_HANDHELD};
    enum as_mode modes[4];
    unsigned n = 0;
    if ((unsigned)domain >= AS_DOMAIN_COUNT || ctx.docked > 1 ||
        (unsigned)ctx.charger > AS_OFFICIAL_CHARGER) return result;
    if (ctx.docked) modes[n++] = AS_DOCKED;
    if (ctx.charger == AS_USB_CHARGER) modes[n++] = AS_USB;
    if (ctx.charger == AS_OFFICIAL_CHARGER) modes[n++] = AS_OFFICIAL;
    if (ctx.charger != AS_NO_CHARGER) modes[n++] = AS_CHARGING;
    modes[n++] = AS_HANDHELD;
    if (temporary && temporary[domain]) {
        result.requested = temporary[domain]; result.source = AS_TEMP;
        result.mode = modes[0]; return result;
    }
    const struct as_profile *profiles[2] = {app, global};
    for (unsigned p = 0; p < 2; ++p) {
        if (!profiles[p]) continue;
        for (unsigned m = 0; m < n; ++m) {
            uint32_t value = profiles[p]->target[modes[m]][domain];
            if (value) {
                result.requested = value; result.source = p == 0 ? AS_APP : AS_GLOBAL;
                result.mode = modes[m]; return result;
            }
        }
    }
    return result;
}
#endif
