/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_CACHE_RANGE_H
#define EXOBOOT_P0_CACHE_RANGE_H
#include <stdint.h>
#include <stddef.h>
struct p0_cache_range { uintptr_t first,last,step; };
/* Inclusive first/last cache lines. Avoid rounding end upward, which
 * could wrap at the top of the address space. */
static inline int p0_cache_range(uintptr_t start,size_t bytes,unsigned log_words,
    struct p0_cache_range *out){
    if(!out||!bytes||log_words>15||bytes-1>UINTPTR_MAX-start)return 0;
    uintptr_t step=(uintptr_t)4<<log_words;
    struct p0_cache_range r={start&~(step-1),(start+bytes-1)&~(step-1),step};
    *out=r;return 1;
}
#endif
