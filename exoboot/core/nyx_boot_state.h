/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_BOOT_STATE_H
#define EXO_NYX_BOOT_STATE_H
#include <stdint.h>
#include <string.h>
#define NB_MAGIC 0x314a424eu
#define NB_LIMIT 2u
#define NB_WAIT_MS 2000u
struct nb_state {
    uint32_t magic,seq,pending,failures;
    uint8_t digest[32];
    uint32_t checksum;
};
_Static_assert(sizeof(struct nb_state)==52,"journal ABI");
static inline uint32_t nb_checksum(const struct nb_state *s){
    const uint8_t *p=(const uint8_t *)s;uint32_t h=2166136261u;
    for(unsigned i=0;i<48;i++)h=(h^p[i])*16777619u;
    return h;
}
static inline int nb_valid(const struct nb_state *s){
    return s->magic==NB_MAGIC&&s->seq&&s->pending<=1&&s->failures<=NB_LIMIT&&
           s->checksum==nb_checksum(s);
}
/* Refuse ambiguous equal-sequence records. Sequence never wraps. */
static inline int nb_latest(const struct nb_state *a,const struct nb_state *b){
    int va=nb_valid(a),vb=nb_valid(b);
    if(!va&&!vb)return -1;
    if(va&&vb&&a->seq==b->seq)return -2;
    return va&&(!vb||a->seq>b->seq)?0:1;
}
static inline int nb_prepare(struct nb_state *out,const struct nb_state *prev,const uint8_t *digest){
    uint32_t seq=prev?prev->seq:0,fail=0;
    if(seq==UINT32_MAX)return 0;
    if(prev&&!memcmp(prev->digest,digest,32)){
        fail=prev->failures+prev->pending;
        if(fail>=NB_LIMIT)return 0;
    }
    memset(out,0,sizeof *out);out->magic=NB_MAGIC;out->seq=seq+1;
    out->pending=1;out->failures=fail;memcpy(out->digest,digest,32);
    out->checksum=nb_checksum(out);return 1;
}
static inline int nb_confirm(struct nb_state *out,const struct nb_state *prev,const struct nb_state *handoff){
    if(!nb_valid(prev)||!nb_valid(handoff)||!prev->pending||prev->seq==UINT32_MAX||
       memcmp(prev,handoff,sizeof *prev))return 0;
    *out=*prev;out->seq++;out->pending=0;out->failures=0;
    out->checksum=nb_checksum(out);return 1;
}
#endif
