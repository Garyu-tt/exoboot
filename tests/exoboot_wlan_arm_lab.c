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
static union { uint64_t align; unsigned char data[262144]; } heap;
static size_t used;
struct _reent;
void *_sbrk_r(struct _reent *r,ptrdiff_t amount)
{
    (void)r;
    if(amount<0||(size_t)amount>sizeof heap.data-used)return (void *)-1;
    void *p=heap.data+used;used+=(size_t)amount;return p;
}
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
void *os_zalloc(size_t n){return calloc(1,n);}
void *os_memdup(const void *src,size_t n)
{
    void *p=malloc(n);if(p&&src)memcpy(p,src,n);return p;
}
int os_memcmp_const(const void *a,const void *b,size_t n)
{
    const unsigned char *x=a,*y=b;unsigned char result=0;
    for(size_t i=0;i<n;i++)result|=x[i]^y[i];
    return result;
}
struct timer { eloop_timeout_handler handler; void *a,*b; uint64_t due; };
static struct timer timers[64];
static uint64_t now;
static unsigned failed;
int os_get_time(struct os_time *t)
{t->sec=(long)(now/1000000);t->usec=(long)(now%1000000);return 0;}
int os_get_reltime(struct os_reltime *t)
{t->sec=(long)(now/1000000);t->usec=(long)(now%1000000);return 0;}
int eloop_init(void){memset(timers,0,sizeof timers);now=0;failed=0;return 0;}
static int match(const struct timer *t,eloop_timeout_handler h,void *a,void *b)
{return t->handler==h&&(a==ELOOP_ALL_CTX||t->a==a)&&(b==ELOOP_ALL_CTX||t->b==b);}
int eloop_register_timeout(unsigned s,unsigned u,eloop_timeout_handler h,void *a,void *b)
{
    uint64_t due=now+(uint64_t)s*1000000+u;
    if(!h||due<now){failed=1;return -1;}
    for(unsigned i=0;i<64;i++)if(!timers[i].handler){
        timers[i]=(struct timer){h,a,b,due};return 0;
    }
    failed=1;return -1;
}
int eloop_cancel_timeout(eloop_timeout_handler h,void *a,void *b)
{
    int n=0;
    for(unsigned i=0;i<64;i++)if(match(&timers[i],h,a,b)){
        timers[i]=(struct timer){0};n++;
    }
    return n;
}
int eloop_deplete_timeout(unsigned s,unsigned u,eloop_timeout_handler h,void *a,void *b)
{
    for(unsigned i=0;i<64;i++)if(match(&timers[i],h,a,b)){
        uint64_t due=now+(uint64_t)s*1000000+u;
        if(due<timers[i].due){timers[i].due=due;return 1;}
        return 0;
    }
    return -1;
}
/* Dispatch the earliest pending timer, at its exact virtual deadline.
 * Explicitly driven by test cases, never an unbounded event loop. */
int exo_lab_next_timeout(void)
{
    unsigned best=64;
    for(unsigned i=0;i<64;i++)if(timers[i].handler&&
        (best==64||timers[i].due<timers[best].due))best=i;
    if(best==64)return 0;
    struct timer t=timers[best];timers[best]=(struct timer){0};
    assert(t.due>=now);now=t.due;t.handler(t.a,t.b);return 1;
}
void eloop_destroy(void)
{
    for(unsigned i=0;i<64;i++)assert(!timers[i].handler);
    assert(!failed);
}
