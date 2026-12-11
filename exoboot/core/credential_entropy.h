/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_CREDENTIAL_ENTROPY_H
#define EXO_CREDENTIAL_ENTROPY_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define ER_BLOCK 16u
#define ER_MAX_POLLS 256u
enum er_result { ER_WAIT, ER_DONE, ER_ERROR };
enum er_state { ER_IDLE, ER_BUSY, ER_FAULT };
enum er_gate { ER_EXCLUSIVE=1, ER_CLOCK_READY=2, ER_ENTROPY_QUALIFIED=4,
    ER_BOUNDED_IO=8, ER_ALL=15 };
/* Trusted backend owns persistent DMA storage and all hardware operations.
 * No callback may block indefinitely or retain the caller's output pointer.
 * collect is allowed only after poll reports fully retired completion
 * (including memory visibility). No register writes are implemented here.
 * A timeout leaves the backend quarantined; no DMA buffer is freed/reset. */
struct er_ops {
    int (*start)(void *);
    enum er_result (*poll)(void *);
    int (*collect)(void *,unsigned char out[ER_BLOCK]);
    unsigned (*evidence)(void *);
};
struct er_provider {
    const struct er_ops *ops;
    void *ctx;
    unsigned budget,have_previous;
    enum er_state state;
    unsigned char previous[ER_BLOCK];
};
static inline void er_wipe(void *p,size_t n)
{
    volatile unsigned char *b=p;
    while(n--)*b++=0;
}
static inline int er_ready(const struct er_provider *p)
{
    return p&&p->state==ER_IDLE&&p->budget&&p->budget<=ER_MAX_POLLS&&
        p->ops&&p->ops->start&&p->ops->poll&&p->ops->collect&&p->ops->evidence;
}
/* iv_random compatible. Fixed single 128-bit sample. All-zero and immediate
 * duplicate rejection catch simple stuck-output faults only; these checks
 * do not establish entropy quality or replace source health testing. */
static inline int er_random(void *context,unsigned char *out,size_t n)
{
    struct er_provider *p=context;
    if(!out||n!=ER_BLOCK||!er_ready(p))return 0;
    if(p->ops->evidence(p->ctx)!=ER_ALL)return 0;
    unsigned char sample[ER_BLOCK]={0};
    int ok=0;
    p->state=ER_BUSY;
    if(p->ops->start(p->ctx)!=1)goto end;
    for(unsigned i=0;i<p->budget;i++){
        if(p->ops->evidence(p->ctx)!=ER_ALL)goto end;
        enum er_result r=p->ops->poll(p->ctx);
        if(r==ER_WAIT)continue;
        if(r!=ER_DONE||p->ops->evidence(p->ctx)!=ER_ALL)goto end;
        if(p->ops->collect(p->ctx,sample)!=1||
           p->ops->evidence(p->ctx)!=ER_ALL)goto end;
        unsigned bits=0,diff=0;
        for(unsigned j=0;j<ER_BLOCK;j++){
            bits|=sample[j];diff|=sample[j]^p->previous[j];
        }
        if(!bits||(p->have_previous&&!diff))goto end;
        memcpy(p->previous,sample,ER_BLOCK);p->have_previous=1;
        memcpy(out,sample,ER_BLOCK);ok=1;break;
    }
end:
    er_wipe(sample,sizeof sample);
    p->state=ok?ER_IDLE:ER_FAULT;
    return ok;
}
#endif
