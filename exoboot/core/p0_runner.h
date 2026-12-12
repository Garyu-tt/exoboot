/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_RUNNER_H
#define EXOBOOT_P0_RUNNER_H
#include <stdint.h>
#include <stddef.h>
/* Synchronous, trusted fixed-witness runner contract. The platform owns
 * the memory, visibility barriers, permission transitions and invocation.
 * No implementation of hardware mappings or launch is supplied here. */
enum p0_run_state { P0_RUN_IDLE, P0_RUN_BUSY, P0_RUN_QUARANTINED };
enum p0_run_result { P0_RUN_INVALID, P0_RUN_OK, P0_RUN_REFUSED, P0_RUN_UNCERTAIN };
struct p0_run_ops {
    int (*prepare)(void *,const uint8_t *,size_t);
    int (*publish)(void *,size_t);
    int (*invoke)(void *,void *);
    int (*retire)(void *);
    int (*clear)(void *);
};
struct p0_runner { enum p0_run_state state; unsigned invoked; };
/* A failed callback can have changed platform state. Do not reuse or
 * retry automatically; the platform must recover outside this object.
 * invoke returns 1 for successful completion, 0 for known completed
 * refusal, and any other value for uncertain completion. */
static inline enum p0_run_result p0_run_fixed(struct p0_runner *r,
    const struct p0_run_ops *ops,void *ctx,const uint8_t *code,size_t n,void *machine){
    if(!r||r->state!=P0_RUN_IDLE||!ops||!ctx||!code||!machine||
        !n||n>1024||n%4||!ops->prepare||!ops->publish||!ops->invoke||
        !ops->retire||!ops->clear)return P0_RUN_INVALID;
    const struct p0_run_ops o=*ops;
    r->state=P0_RUN_BUSY;r->invoked=0;
    if(o.prepare(ctx,code,n)!=1||o.publish(ctx,n)!=1)goto uncertain;
    r->invoked=1;
    int result=o.invoke(ctx,machine);
    if(result!=0&&result!=1)goto uncertain;
    if(o.retire(ctx)!=1||o.clear(ctx)!=1)goto uncertain;
    r->state=P0_RUN_IDLE;
    return result?P0_RUN_OK:P0_RUN_REFUSED;
uncertain:
    r->state=P0_RUN_QUARANTINED;return P0_RUN_UNCERTAIN;
}
#endif
