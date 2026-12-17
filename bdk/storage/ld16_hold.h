/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef BDK_LD16_HOLD_H
#define BDK_LD16_HOLD_H
#ifdef EXO_LD16_HOLD
#include <stdint.h>
#if !defined(EXO_LD16_WINDOW) || !defined(EXO_LD16_RAM_GUARD)
#error "The post-retirement hold requires the guarded input window"
#endif
/* Serialized BPMP callers only. Never an address grant or a hardware lock. */
int ld16_drivers_blocked(void);
int ld16_drivers_pin(uint32_t ticket);
int ld16_drivers_pinned(uint32_t ticket);
int ld16_drivers_unpin(uint32_t ticket);
#else
static inline int ld16_drivers_blocked(void) { return 0; }
#endif
#endif
