/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_OWNER_H
#define EXO_WLAN_OWNER_H
#include "credential_entropy.h"
#define WO_ARENA_SIZE (64u*1024u)
enum wo_phase { WO_IDLE,WO_ACTIVE,WO_FAULT };
/* Single serialized platform owner. Entropy and clock evidence must be
 * independently qualified. Provider remains alive until retirement.
 * No hardware operation, automatic startup or network authorization. */
int wo_begin(struct er_provider *source,uint32_t raw,int continuous,
    uint64_t utc,unsigned usec,uint64_t *ticket);
int wo_ready(uint64_t ticket);
int wo_poll(uint64_t ticket,uint32_t raw,int continuous,unsigned budget);
int wo_end(uint64_t ticket,int retired);
enum wo_phase wo_status(void);
size_t wo_peak(void);
#endif
