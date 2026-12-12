/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_PLATFORM_H
#define EXO_WLAN_PLATFORM_H
#include <stdint.h>

/* Qualification of observed platform state only. No register operations,
 * no permission to change power or clocks. Trusted serialized producer. */
enum wp_phase { WP_IDLE, WP_QUALIFYING, WP_READY, WP_RELEASING, WP_FAULT };
enum wp_evidence {
    WP_BOARD=1u, WP_EXCLUSIVE=2u, WP_USB_PRESERVED=4u,
    WP_THERMAL_OK=8u, WP_POWER_STABLE=16u, WP_CLOCK_STABLE=32u,
    WP_PHY_READY=64u, WP_LINK_READY=128u, WP_DMA_DISABLED=256u
};
#define WP_ALL 511u
#define WP_REQUIRED (WP_BOARD|WP_EXCLUSIVE|WP_USB_PRESERVED|WP_THERMAL_OK|WP_DMA_DISABLED)
#define WP_QUALIFY_MS 2000u
#define WP_RELEASE_MS 1000u
struct wp_state {
    uint32_t epoch,started,last_seen,evidence;
    enum wp_phase phase;
};
/* Fresh local lifecycle only; cannot be used to reset a live state. */
int wp_init(struct wp_state *s,uint32_t epoch);
int wp_begin(struct wp_state *s,uint32_t epoch,uint32_t now,uint32_t evidence);
int wp_observe(struct wp_state *s,uint32_t epoch,uint32_t now,uint32_t evidence);
int wp_release(struct wp_state *s,uint32_t epoch,uint32_t now);
int wp_released(struct wp_state *s,uint32_t epoch,uint32_t now,int restored,int drained);
void wp_tick(struct wp_state *s,uint32_t now);
#endif
