/* SPDX-License-Identifier: GPL-2.0-only */
/* QEMU user-mode test runtime ONLY. No Nyx, real interface, or real secrets.
 * Virtual time is driven by the test, and entropy comes from Linux getrandom.
 * Never link into a production target. */
#ifndef EXO_ARM_LAB
#error Test-only runtime
#endif
#include "utils/common.h"
#include "utils/eloop.h"
#include <assert.h>
#include <limits.h>
#include "../exoboot/core/wlan_supplicant_time.h"
#include "../exoboot/core/wlan_supplicant_memory.h"
#include "../exoboot/core/wlan_supplicant_runtime.h"
#include "../exoboot/core/wlan_owner.h"
extern int exo_lab_random(void *,size_t);
/* This provider is explicitly test-only. Its evidence refers to the
 * Linux user-mode laboratory, not the Switch hardware. */
static int lab_start(void *ctx){(void)ctx;return 1;}
static enum er_result lab_poll(void *ctx){(void)ctx;return ER_DONE;}
static int lab_collect(void *ctx,unsigned char *buf)
{
    (void)ctx;return exo_lab_random(buf,ER_BLOCK)==ER_BLOCK;
}
static unsigned lab_evidence(void *ctx){(void)ctx;return ER_ALL;}
static const struct er_ops ops={lab_start,lab_poll,lab_collect,lab_evidence};
static struct er_provider provider={.ops=&ops,.budget=1};
static uint64_t ticket,previous;
uint64_t exo_lab_ticket(void){return ticket;}
#define LAB_COUNTER_START (UINT32_MAX-100u)
int eloop_init(void)
{if(!wo_begin(&provider,LAB_COUNTER_START,1,1700000000u,0,&ticket))return -1;
    assert(ticket>previous&&wo_ready(ticket)&&!wo_ready(previous));
    assert(wo_poll(previous,LAB_COUNTER_START,1,1)==-1);
    return 0;}
int exo_lab_next_timeout(void)
{
    uint64_t due;
    if(!wso_next_due(&due))return 0;
    return wo_poll(ticket,LAB_COUNTER_START+(uint32_t)due,1,1)==1;
}
void eloop_destroy(void)
{
    assert(wo_ready(ticket)&&!wo_end(ticket,0));
    assert(wo_peak()>0&&wo_peak()<=WO_ARENA_SIZE);
    assert(wo_end(ticket,1)&&!wsm_faulted()&&!wso_faulted());
    previous=ticket;
    assert(!wo_ready(ticket));
    assert(wo_status()==WO_IDLE);
}
