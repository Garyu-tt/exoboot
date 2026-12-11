/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_OWNED_BLOCK_H
#define EXO_OWNED_BLOCK_H
#include "../core/block.h"
#include "../../bdk/storage/storage_owner.h"
/* Offline adapter for a single serialized physical backing medium.
 * OK and ERROR mean the backend has fully retired the operation;
 * UNCERTAIN means buffers or device state may still be in use.
 * Backend owns DMA-safe buffers and retirement. No hardware binding. */
enum ob_completion { OB_OK,OB_ERROR,OB_UNCERTAIN };
struct ob_ops {
    enum ob_completion (*read)(void *,uint64_t,void *,size_t);
    enum ob_completion (*write)(void *,uint64_t,const void *,size_t);
    enum ob_completion (*flush)(void *);
};
struct ob_context {
    struct so_medium *medium;
    struct so_ticket ticket;
    const struct ob_ops *ops;
    void *ctx;
    uint64_t bytes;
    uint32_t sector;
    unsigned writable;
};
static inline int ob_span(const struct ob_context *c,uint64_t off,size_t n)
{
    return c&&c->medium&&c->ops&&c->sector&&n&&
        !(off%c->sector)&&!(n%c->sector)&&off<c->bytes&&n<=c->bytes-off;
}
static inline int ob_finish(struct ob_context *c,enum ob_completion r)
{
    return so_end(c->medium,&c->ticket,r==OB_OK||r==OB_ERROR)&&r==OB_OK?0:-1;
}
static inline int ob_read(void *ctx,uint64_t off,void *buf,size_t n)
{
    struct ob_context *c=ctx;
    if(!buf||!ob_span(c,off,n)||!so_begin(c->medium,&c->ticket,SO_READ))return -1;
    return ob_finish(c,c->ops->read(c->ctx,off,buf,n));
}
static inline int ob_write(void *ctx,uint64_t off,const void *buf,size_t n)
{
    struct ob_context *c=ctx;
    if(!buf||!ob_span(c,off,n)||!c->writable||!c->ops->write||
       !so_begin(c->medium,&c->ticket,SO_WRITE))return -1;
    return ob_finish(c,c->ops->write(c->ctx,off,buf,n));
}
static inline int ob_flush(void *ctx)
{
    struct ob_context *c=ctx;
    if(!c||!c->medium||!c->ops||!c->ops->flush||!c->writable||
       !so_begin(c->medium,&c->ticket,SO_WRITE))return -1;
    return ob_finish(c,c->ops->flush(c->ctx));
}
static const struct exo_block_ops ob_block_ops={ob_read,ob_write,ob_flush};
/* Caller owns a live ticket and binds a fresh context/output. Never copies
 * tickets across media, aliases contexts or restores live RAM snapshots.
 * The supervisor, not this wrapper, owns claim/drain/flush/unmount/release.
 * Flush writable backing before drain; retired errors may modify media. */
static inline int ob_attach(struct ob_context *out,struct exo_block *b,
    struct so_medium *m,const struct so_ticket *t,const struct ob_ops *ops,
    void *ctx,uint64_t sectors,uint32_t sector,unsigned writable)
{
    if(!out||!b||!so_verify(m)||!so_match(m,t)||m->state!=SO_HELD||m->inflight||
       !ops||!ops->read||writable>1||
       !(m->access&SO_READ))return EXO_BLK_INVALID;
    if(writable&&(!(m->access&SO_WRITE)||!ops->write||!ops->flush))
        return EXO_BLK_READONLY;
    struct exo_block candidate={&ob_block_ops,out,sectors,sector,!writable};
    if(!exo_block_valid(&candidate))return EXO_BLK_INVALID;
    *out=(struct ob_context){m,*t,ops,ctx,sectors*sector,sector,writable};
    *b=candidate;return EXO_BLK_OK;
}
#endif
