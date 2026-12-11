/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_SD_IDENTITY_H
#define EXO_SD_IDENTITY_H
#include <stdint.h>
#include <string.h>
/* Volatile identity of one initialized SD session. CID is cached by
 * the driver, not a cryptographic identity or fresh card challenge.
 * Serialized caller invalidates before any reinitialization/end,
 * and on observed absence. No persistence or forced recovery. */
struct sd_identity {
    uint64_t epoch;
    uint32_t sectors;
    uint8_t cid[16];
};
struct sd_identity_state {
    struct sd_identity current;
    unsigned valid;
};
static inline void sdi_invalidate(struct sd_identity_state *s)
{
    if(s)s->valid=0;
}
static inline int sdi_init(struct sd_identity_state *s,const uint8_t cid[16],uint32_t sectors)
{
    if(!s)return 0;
    s->valid=0;
    if(!cid||!sectors||s->current.epoch==UINT64_MAX)return 0;
    unsigned nonzero=0;
    for(unsigned i=0;i<16;i++)nonzero|=cid[i];
    if(!nonzero)return 0;
    s->current.epoch++;
    s->current.sectors=sectors;
    memcpy(s->current.cid,cid,16);s->valid=1;return 1;
}
static inline int sdi_observe(struct sd_identity_state *s,int present,int initialized,
    const uint8_t cid[16],uint32_t sectors)
{
    if(!s||!s->valid)return 0;
    if(present!=1||initialized!=1||!cid||sectors!=s->current.sectors||
       memcmp(cid,s->current.cid,16)){sdi_invalidate(s);return 0;}
    return 1;
}
static inline int sdi_snapshot(const struct sd_identity_state *s,struct sd_identity *out)
{
    if(!s||!s->valid||!out)return 0;
    *out=s->current;return 1;
}
static inline int sdi_matches(const struct sd_identity_state *s,const struct sd_identity *id)
{
    return s&&s->valid&&id&&id->epoch&&id->epoch==s->current.epoch&&
        id->sectors==s->current.sectors&&!memcmp(id->cid,s->current.cid,16);
}
#endif
