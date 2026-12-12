/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_SD_STRICT_IO_H
#define EXO_SD_STRICT_IO_H
#include <stdint.h>
#include <stddef.h>
/* Synchronous serialized transfer. No automatic retry or reinit.
 * Failed transfers may have modified media or buffers; caller must
 * not treat failure as proof of DMA retirement. */
struct sd_strict_ops {
    int (*valid)(void *);
    int (*transfer)(void *,uint32_t,uint32_t,void *,uint32_t,uint32_t *);
    void (*fault)(void *);
};
static inline int sd_strict_io(const struct sd_strict_ops *ops,void *ctx,
    uint32_t sector,uint32_t count,uint32_t capacity,uint32_t limit,
    void *buf,uint32_t write)
{
    if(!ops||!ops->valid||!ops->transfer||!ops->fault||!buf||!count||
       !limit||write>1||sector>=capacity||count>capacity-sector||
       (uint64_t)count*512>SIZE_MAX)return 1;
    uint8_t *p=buf;
    while(count){
        uint32_t n=count<limit?count:limit,done=0;
        if(!ops->valid(ctx))goto fault;
        int rc=ops->transfer(ctx,sector,n,p,write,&done);
        if(!ops->valid(ctx)||rc||done!=n)goto fault;
        count-=n;sector+=n;
        if(count)p+=(size_t)n*512;
    }
    return 0;
fault:
    ops->fault(ctx);return 1;
}
#endif
