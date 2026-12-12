/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_CACHE_SYNC_H
#define EXOBOOT_P0_CACHE_SYNC_H
#include "../../core/p0_cache_range.h"
/* Same-thread synchronization of a caller-owned, mapped normal-memory
 * code buffer. Platform must permit these cache operations and ensure
 * no concurrent writer/executor. This is not a DMA or TLB barrier.
 * Reference: Arm, Caches and self-modifying code (implementing clear cache). */
#if defined(__aarch64__)
static inline int p0_a64_sync_code(void *start,size_t bytes){
    if(!start||!bytes||bytes-1>UINTPTR_MAX-(uintptr_t)start)return 0;
    uint64_t ctr;
    __asm__ volatile("mrs %0, ctr_el0":"=r"(ctr));
    struct p0_cache_range d,i;
    if(!p0_cache_range((uintptr_t)start,bytes,(unsigned)((ctr>>16)&15),&d)||
       !p0_cache_range((uintptr_t)start,bytes,(unsigned)(ctr&15),&i))return 0;
    for(uintptr_t at=d.first;;at+=d.step){
        __asm__ volatile("dc cvau, %0"::"r"(at):"memory");
        if(at==d.last)break;
    }
    __asm__ volatile("dsb ish":::"memory");
    for(uintptr_t at=i.first;;at+=i.step){
        __asm__ volatile("ic ivau, %0"::"r"(at):"memory");
        if(at==i.last)break;
    }
    __asm__ volatile("dsb ish\nisb":::"memory");
    return 1;
}
#endif
#endif
