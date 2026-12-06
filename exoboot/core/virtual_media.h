/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_VIRTUAL_MEDIA_H
#define EXO_VIRTUAL_MEDIA_H
#include "block.h"
/* Synchronous controller-neutral storage service. Not an AHCI/NVMe/ATAPI
 * controller, not a wire ABI. Only trusted caller-owned bounce buffers;
 * a future guest adapter must separately validate DMA and guest memory.
 * No hotplug/concurrency; owner serializes and retains backing objects. */
enum exo_media_slot { EXO_MEDIA_SYSTEM=0,EXO_MEDIA_OPTICAL=1,EXO_MEDIA_COUNT=2 };
enum exo_media_op { EXO_MEDIA_READ=1,EXO_MEDIA_WRITE,EXO_MEDIA_FLUSH };
struct exo_media_bus { const struct exo_block *slots[EXO_MEDIA_COUNT]; };
struct exo_media_geometry { uint64_t sectors; uint32_t sector_size; unsigned readonly; };
static inline int exo_media_attach(struct exo_media_bus *bus,unsigned slot,
    const struct exo_block *b)
{
    if(!bus||slot>=EXO_MEDIA_COUNT||!exo_block_valid(b)||bus->slots[slot])
        return EXO_BLK_INVALID;
    if((slot==EXO_MEDIA_OPTICAL&&(b->sector_size!=2048||!b->readonly))||
       (slot==EXO_MEDIA_SYSTEM&&b->sector_size!=512&&b->sector_size!=4096))
        return EXO_BLK_INVALID;
    if(!b->readonly&&(!b->ops->write||!b->ops->flush))return EXO_BLK_UNSUPPORTED;
    for(unsigned i=0;i<EXO_MEDIA_COUNT;i++)if(bus->slots[i]==b)return EXO_BLK_INVALID;
    bus->slots[slot]=b;return EXO_BLK_OK;
}
static inline int exo_media_geometry(const struct exo_media_bus *bus,unsigned slot,
    struct exo_media_geometry *out)
{
    if(!bus||slot>=EXO_MEDIA_COUNT||!out)return EXO_BLK_INVALID;
    const struct exo_block *b=bus->slots[slot];
    if(!exo_block_valid(b))return EXO_BLK_UNSUPPORTED;
    *out=(struct exo_media_geometry){b->sectors,b->sector_size,b->readonly};
    return EXO_BLK_OK;
}
static inline int exo_media_io(const struct exo_media_bus *bus,unsigned slot,
    enum exo_media_op op,uint64_t lba,size_t count,void *buf,size_t capacity)
{
    if(!bus||slot>=EXO_MEDIA_COUNT)return EXO_BLK_INVALID;
    const struct exo_block *b=bus->slots[slot];
    if(!exo_block_valid(b))return EXO_BLK_UNSUPPORTED;
    switch(op){
    case EXO_MEDIA_READ:return exo_block_read(b,lba,count,buf,capacity);
    case EXO_MEDIA_WRITE:return exo_block_write(b,lba,count,buf,capacity);
    case EXO_MEDIA_FLUSH:
        if(lba||count||buf||capacity)return EXO_BLK_INVALID;
        return exo_block_flush(b);
    default:return EXO_BLK_INVALID;
    }
}
/* Flush before detaching writable disks; keep attachment on failure. */
static inline int exo_media_detach(struct exo_media_bus *bus,unsigned slot)
{
    if(!bus||slot>=EXO_MEDIA_COUNT||!bus->slots[slot])return EXO_BLK_INVALID;
    int rc=exo_block_flush(bus->slots[slot]);
    if(rc)return rc;
    bus->slots[slot]=NULL;return 0;
}
#endif
