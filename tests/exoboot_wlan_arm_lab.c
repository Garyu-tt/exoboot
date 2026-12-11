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
static _Alignas(16) unsigned char arena[65536];
extern int exo_lab_random(void *,size_t);
int os_get_random(unsigned char *buf,size_t len)
{
    while(len){
        int n=exo_lab_random(buf,len);
        if(n<=0||(size_t)n>len){return -1;}
        buf+=n;len-=(size_t)n;
    }
    return 0;
}
int os_memcmp_const(const void *a,const void *b,size_t n)
{
    const unsigned char *x=a,*y=b;unsigned char result=0;
    for(size_t i=0;i<n;i++)result|=x[i]^y[i];
    return result;
}
/* Lab only: authenticator uses a synthetic wall clock. */
int os_get_time(struct os_time *t)
{
    struct os_reltime now;
    if(os_get_reltime(&now))return -1;
    t->sec=now.sec;t->usec=now.usec;return 0;
}
/* Exercise the actual BDK-shaped counter adapter, including rollover
 * when the first authenticator retry advances virtual time. */
#define LAB_COUNTER_START (UINT32_MAX-100u)
int eloop_init(void)
{return wsm_begin(arena,sizeof arena)&&wso_begin()&&wso_poll_counter(LAB_COUNTER_START,1,1)==0?0:-1;}
int exo_lab_next_timeout(void)
{
    uint64_t due;
    if(!wso_next_due(&due))return 0;
    return wso_poll_counter(LAB_COUNTER_START+(uint32_t)due,1,1)==1;
}
void eloop_destroy(void)
{
    assert(wso_end()&&!wso_faulted());
    assert(wsm_peak()>0&&wsm_peak()<=sizeof arena);
    assert(wsm_end(1)&&!wsm_faulted());
    for(size_t i=0;i<sizeof arena;i++)assert(!arena[i]);
}
