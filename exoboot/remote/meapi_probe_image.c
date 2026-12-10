/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_probe_a64.h"
#include <stddef.h>
/* The trusted preboot caller supplies the stack, mapping and timer.
 * Entry is an ordinary AArch64 function, not a reset vector. */
__attribute__((section(".text.entry"),used,visibility("hidden")))
int meapi_probe_entry(volatile uint32_t *mailbox,uint32_t generation,
                      uint32_t (*clock_ms)(void *),void *clock_ctx,
                      struct meapi_probe_report *report)
{
    return meapi_a64_probe(mailbox,generation,clock_ms,clock_ctx,report);
}
__attribute__((visibility("hidden")))
void *memset(void *dest,int value,size_t count)
{
    volatile unsigned char *p=dest;
    while(count--)*p++=(unsigned char)value;
    return dest;
}
