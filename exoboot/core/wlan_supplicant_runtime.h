/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_SUPPLICANT_RUNTIME_H
#define EXO_WLAN_SUPPLICANT_RUNTIME_H
#include "credential_entropy.h"
/* Single serialized supervisor; providers and arena must outlive the
 * scope and must not overlap. No external callbacks may reenter it.
 * Ticket protects supervisor events, not upstream raw C pointers. */
int wsr_begin(void *arena,size_t size,struct er_provider *entropy,
    uint32_t raw,int continuous,uint64_t *ticket);
int wsr_ready(uint64_t ticket);
int wsr_poll(uint64_t ticket,uint32_t raw,int continuous,unsigned budget);
int wsr_end(uint64_t ticket,int retired);
#endif
