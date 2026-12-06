/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_SEGMENTED_H
#define EXO_SEGMENTED_H
#include "../core/block.h"
#define EXO_SEG_MAX 128u
/* Concatenate caller-owned block devices with identical sector geometry.
 * Parts may differ in size. No allocation, automatic discovery, filesystem
 * mutation or ownership transfer. Do not mutate parts while attached.
 * Caller serializes operations and must not alias backing files. */
struct exo_segments {
    const struct exo_block *parts;
    size_t count;
    uint64_t sectors;
    uint32_t sector_size;
    unsigned writable;
};
static inline int exo_segments_io(void *ctx,uint64_t off,void *rd,const void *wr,size_t len)
{
    struct exo_segments *s=ctx;
    if(!s || !s->parts || !s->sector_size || !len ||
        (!!rd==!!wr) || (wr && !s->writable) ||
        off%s->sector_size || len%s->sector_size) return -1;
    uint64_t lba=off/s->sector_size;
    size_t remaining=len/s->sector_size;
    if(lba>=s->sectors || remaining>s->sectors-lba) return -1;
    unsigned char *out=rd;
    const unsigned char *in=wr;
    for(size_t i=0;i<s->count && remaining;i++){
        const struct exo_block *p=&s->parts[i];
        if(lba>=p->sectors){lba-=p->sectors;continue;}
        uint64_t available=p->sectors-lba;
        size_t n=available<remaining?(size_t)available:remaining;
        size_t bytes=n*s->sector_size;
        int rc=out?exo_block_read(p,lba,n,out,bytes):exo_block_write(p,lba,n,in,bytes);
        if(rc) return -1;
        if(out)out+=bytes;else in+=bytes;
        remaining-=n;lba=0;
    }
    return remaining?-1:0;
}
static inline int exo_segments_read(void *c,uint64_t o,void *p,size_t n)
{return exo_segments_io(c,o,p,NULL,n);}
static inline int exo_segments_write(void *c,uint64_t o,const void *p,size_t n)
{return exo_segments_io(c,o,NULL,p,n);}
static inline int exo_segments_flush(void *ctx)
{
    struct exo_segments *s=ctx;
    if(!s || !s->parts || !s->writable)return -1;
    int failed=0;
    /* Attempt every flush even if an earlier part fails. */
    for(size_t i=0;i<s->count;i++)if(exo_block_flush(&s->parts[i]))failed=1;
    return failed?-1:0;
}
static const struct exo_block_ops exo_segments_ops={exo_segments_read,exo_segments_write,exo_segments_flush};
static inline int exo_segments_attach(struct exo_segments *s,struct exo_block *out,
    const struct exo_block *parts,size_t count,int writable)
{
    if(!s || !out || !parts || !count || count>EXO_SEG_MAX)return EXO_BLK_INVALID;
    uint64_t total=0;
    uint32_t ss=parts[0].sector_size;
    for(size_t i=0;i<count;i++){
        const struct exo_block *p=&parts[i];
        if(p==out || p->ops==&exo_segments_ops || !exo_block_valid(p) ||
            p->sector_size!=ss)return EXO_BLK_INVALID;
        if(writable && (p->readonly || ss==2048))return EXO_BLK_READONLY;
        if(writable && (!p->ops->write || !p->ops->flush))return EXO_BLK_UNSUPPORTED;
        if(p->sectors>UINT64_MAX/ss-total)return EXO_BLK_RANGE;
        total+=p->sectors;
    }
    *s=(struct exo_segments){parts,count,total,ss,!!writable};
    *out=(struct exo_block){&exo_segments_ops,s,total,ss,!writable};
    return EXO_BLK_OK;
}
#endif
