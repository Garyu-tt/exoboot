/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_STACK_CALL_H
#define EXOBOOT_P0_STACK_CALL_H
#include <stddef.h>
#include <stdint.h>
typedef uint32_t (*exo_p0_stack_callback)(void *);
/* Geometry only. The caller must own an accessible, disjoint stack
 * with sufficient capacity, and arrange synchronous normal return. */
static inline int exo_p0_stack_top(uintptr_t base,size_t n,uintptr_t sp,uintptr_t *top){
    if(!top||!base||n<16||(base&15)||(n&15)||n>UINTPTR_MAX-base||
        (sp>=base&&sp<=base+n))return 0;
    *top=base+n;return 1;
}
#if defined(__aarch64__)
extern uint32_t exo_p0_a64_stack_call_raw(uintptr_t,exo_p0_stack_callback,void *);
static inline int exo_p0_a64_stack_call(void *base,size_t n,
    exo_p0_stack_callback fn,void *ctx,uint32_t *result){
    uintptr_t sp,top;
    if(!fn||!ctx||!result)return 0;
    __asm__ volatile("mov %0, sp":"=r"(sp)::"memory");
    if(!exo_p0_stack_top((uintptr_t)base,n,sp,&top))return 0;
    *result=exo_p0_a64_stack_call_raw(top,fn,ctx);return 1;
}
#endif
#endif
