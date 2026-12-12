/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_BUFFER_RUNNER_H
#define EXOBOOT_P0_BUFFER_RUNNER_H
#include "p0_runner.h"
enum p0_buffer_perm { P0_BUFFER_RW_NX, P0_BUFFER_RX };
struct p0_buffer_platform {
    int (*has)(void *,uint8_t *,size_t,enum p0_buffer_perm);
    int (*sync)(void *,uint8_t *,size_t);
    int (*change)(void *,uint8_t *,size_t,enum p0_buffer_perm,enum p0_buffer_perm);
    int (*invoke)(void *,uint8_t *,void *);
};
struct p0_buffer_call {
    uint8_t *page;
    size_t capacity;
    void *platform;
    struct p0_buffer_platform ops;
};
/* Ordinary caller-owned memory only. No allocation, MMU access, or
 * target launcher. Provider must establish ownership and permissions.
 * Same synchronous single-owner contract as p0_run_fixed. */
static inline int p0_buffer_prepare(void *opaque,const uint8_t *code,size_t n){
    struct p0_buffer_call *c=opaque;
    if(c->ops.has(c->platform,c->page,c->capacity,P0_BUFFER_RW_NX)!=1)return 0;
    for(size_t i=0;i<c->capacity;i++)c->page[i]=i<n?code[i]:0;
    return 1;
}
static inline int p0_buffer_publish(void *opaque,size_t n){
    struct p0_buffer_call *c=opaque;
    return c->ops.sync(c->platform,c->page,n)==1&&
        c->ops.change(c->platform,c->page,c->capacity,P0_BUFFER_RW_NX,P0_BUFFER_RX)==1&&
        c->ops.has(c->platform,c->page,c->capacity,P0_BUFFER_RX)==1;
}
static inline int p0_buffer_invoke(void *opaque,void *machine){
    struct p0_buffer_call *c=opaque;
    if(c->ops.has(c->platform,c->page,c->capacity,P0_BUFFER_RX)!=1)return -1;
    return c->ops.invoke(c->platform,c->page,machine);
}
static inline int p0_buffer_retire(void *opaque){
    struct p0_buffer_call *c=opaque;
    return c->ops.change(c->platform,c->page,c->capacity,P0_BUFFER_RX,P0_BUFFER_RW_NX)==1;
}
static inline int p0_buffer_clear(void *opaque){
    struct p0_buffer_call *c=opaque;
    if(c->ops.has(c->platform,c->page,c->capacity,P0_BUFFER_RW_NX)!=1)return 0;
    for(size_t i=0;i<c->capacity;i++)c->page[i]=0;
    return 1;
}
static inline enum p0_run_result p0_buffer_run(struct p0_runner *r,
    const struct p0_buffer_call *call,const uint8_t *code,size_t n,void *machine){
    if(!call||!call->page||call->capacity!=4096||!code||!n||n>1024||n%4||
        !call->platform||!call->ops.has||!call->ops.sync||!call->ops.change||
        !call->ops.invoke)return P0_RUN_INVALID;
    uintptr_t a=(uintptr_t)call->page,b=(uintptr_t)code;
    if((a&4095)||call->capacity-1>UINTPTR_MAX-a||n-1>UINTPTR_MAX-b||
        (a<=b+n-1&&b<=a+call->capacity-1))return P0_RUN_INVALID;
    struct p0_buffer_call local=*call;
    const struct p0_run_ops ops={p0_buffer_prepare,p0_buffer_publish,
        p0_buffer_invoke,p0_buffer_retire,p0_buffer_clear};
    return p0_run_fixed(r,&ops,&local,code,n,machine);
}
#endif
