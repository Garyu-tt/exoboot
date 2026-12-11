/* SPDX-License-Identifier: GPL-2.0-only */
#include "wlan_supplicant_runtime.h"
#include "wlan_supplicant_time.h"
#include "wlan_supplicant_memory.h"
#include "wlan_runtime.h"
static struct er_provider *source;
static uint64_t generation;
static unsigned active,fault,polling,random_busy;
int wsr_ready(uint64_t ticket)
{
    return active&&!fault&&ticket==generation&&
        !wso_faulted()&&!wsm_faulted()&&er_ready(source)&&
        source->ops->evidence(source->ctx)==ER_ALL;
}
int wsr_begin(void *arena,size_t size,struct er_provider *entropy,
    uint32_t raw,int continuous,uint64_t *ticket)
{
    if(!ticket||active||fault||generation==UINT64_MAX||continuous!=1||
       !er_ready(entropy)||entropy->ops->evidence(entropy->ctx)!=ER_ALL)return 0;
    if(!wsm_begin(arena,size))return 0;
    if(!wso_begin()){
        wsm_end(1);fault=1;return 0;
    }
    if(wso_poll_counter(raw,continuous,1)!=0){
        wso_end();wsm_end(1);fault=1;return 0;
    }
    source=entropy;active=1;*ticket=++generation;return 1;
}
int wsr_poll(uint64_t ticket,uint32_t raw,int continuous,unsigned budget)
{
    if(!active||ticket!=generation||polling||random_busy||!budget||budget>WR_MAX_DISPATCH)return -1;
    if(!wsr_ready(ticket)){fault=1;return -1;}
    polling=1;
    int n=wso_poll_counter(raw,continuous,1),count=0;
    /* Recheck every callback: a memory or entropy failure in the
     * first callback must not dispatch the rest of the ready queue. */
    while(n==1&&wsr_ready(ticket)){
        if(++count==(int)budget)break;
        n=wso_dispatch(1);
    }
    polling=0;
    if(n<0||!wsr_ready(ticket)){fault=1;return -1;}
    return count;
}
/* Stop the upstream state machines first, cancel timers, then release.
 * On pending timers keep memory intact, even after a fault. An owner
 * may cancel remaining callbacks and retry retirement, not reopen. */
int wsr_end(uint64_t ticket,int retired)
{
    if(!active||ticket!=generation||polling||random_busy||retired!=1)return 0;
    int ok=wsr_ready(ticket);
    int time_ok=wso_end();
    if(wso_active()){fault=1;return 0;}
    int memory_ok=wsm_end(1);
    active=0;source=NULL;
    fault=!(ok&&time_ok&&memory_ok);return !fault;
}
/* Upstream os ABI, using only the admitted provider. All-or-nothing
 * output. No fallback entropy and no implicit provider reset. */
int os_get_random(unsigned char *out,size_t n)
{
    if(!active||random_busy)return -1;
    if(!wsr_ready(generation)){fault=1;return -1;}
    if(!n)return 0;
    if(!out||n>WR_RANDOM_MAX){fault=1;return -1;}
    random_busy=1;
    int ok=wr_entropy(source,out,n);
    random_busy=0;
    if(!ok){fault=1;return -1;}
    return 0;
}
/* Same bytewise equality reduction as upstream os_unix.c. */
int os_memcmp_const(const void *a,const void *b,size_t n)
{
    const unsigned char *x=a,*y=b;unsigned char result=0;
    for(size_t i=0;i<n;i++)result|=x[i]^y[i];
    return result;
}
