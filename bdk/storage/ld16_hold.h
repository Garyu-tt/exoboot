/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef BDK_LD16_HOLD_H
#define BDK_LD16_HOLD_H
#ifdef EXO_LD16_FENCE
#ifndef EXO_LD16_RETAIN
#error "The LD16 handoff interval must follow retained input verification"
#endif
/* Only the serialized holder may open and close this interval. */
int ld16_se_submissions_blocked(void);
typedef int (*ld16_fenced_task)(void *context, unsigned ticket);
int ld16_with_fence(unsigned ticket, ld16_fenced_task run, void *context);
/* Cooperative high address reservations. No physical access right is
 * implied. The enclosing fence owns retirement, never a client callback. */
struct exo_ld16_bank;
int ld16_banks_pin(unsigned ticket,const struct exo_ld16_bank *banks,unsigned count);
int ld16_banks_held(unsigned ticket,const struct exo_ld16_bank *banks,unsigned count);
int ld16_banks_busy(void);
#endif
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
