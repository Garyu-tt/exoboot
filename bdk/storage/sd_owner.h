/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_SD_OWNER_H
#define EXO_SD_OWNER_H
#include "sd_identity.h"
#include "storage_owner.h"
/* Serialized reference adapter. Provider samples the initialized
 * medium's identity; no live SD driver binding or DMA guarantees.
 * A bound object is never rebound in place, even when idle. */
struct sdo_medium {
    struct so_medium owner;
    struct sd_identity identity;
    int (*snapshot)(void *,struct sd_identity *);
    void *ctx;
};
static inline int sdo_valid(const struct sd_identity *id)
{
    unsigned nz=0;
    if(!id||!id->epoch||!id->sectors)return 0;
    for(unsigned i=0;i<16;i++)nz|=id->cid[i];
    return nz!=0;
}
static inline int sdo_same(const struct sd_identity *a,const struct sd_identity *b)
{
    return sdo_valid(a)&&sdo_valid(b)&&a->epoch==b->epoch&&
        a->sectors==b->sectors&&!memcmp(a->cid,b->cid,16);
}
static inline int sdo_verify_identity(void *ctx)
{
    struct sdo_medium *m=ctx;
    struct sd_identity id={0};
    return m&&m->snapshot&&m->snapshot(m->ctx,&id)==1&&sdo_same(&m->identity,&id);
}
static inline int sdo_bind(struct sdo_medium *m,
    int (*snapshot)(void *,struct sd_identity *),void *ctx)
{
    if(!m||m->snapshot||m->owner.verify||m->owner.generation||m->owner.state!=SO_IDLE||
       m->owner.owner!=SO_NONE||m->owner.inflight||!snapshot)return 0;
    struct sd_identity id={0};
    if(snapshot(ctx,&id)!=1||!sdo_valid(&id))return 0;
    m->identity=id;m->snapshot=snapshot;m->ctx=ctx;
    m->owner.verify=sdo_verify_identity;m->owner.verify_ctx=m;return 1;
}
static inline int sdo_check(struct sdo_medium *m)
{
    return m&&m->snapshot&&so_verify(&m->owner);
}
static inline int sdo_claim(struct sdo_medium *m,enum so_owner owner,
    unsigned access,unsigned evidence,struct so_ticket *out)
{
    return m&&m->snapshot&&so_claim(&m->owner,owner,access,evidence,out);
}
static inline int sdo_begin(struct sdo_medium *m,const struct so_ticket *t,unsigned access)
{
    return m&&m->snapshot&&so_begin(&m->owner,t,access);
}
static inline int sdo_end(struct sdo_medium *m,const struct so_ticket *t,int retired)
{
    /* A lost identity must never be treated as a retired operation. */
    return m&&m->snapshot&&so_end(&m->owner,t,retired);
}
static inline int sdo_drain(struct sdo_medium *m,const struct so_ticket *t)
{
    return m&&m->snapshot&&so_drain(&m->owner,t);
}
static inline int sdo_release(struct sdo_medium *m,const struct so_ticket *t,unsigned evidence)
{
    return m&&m->snapshot&&so_release(&m->owner,t,evidence);
}
#endif
