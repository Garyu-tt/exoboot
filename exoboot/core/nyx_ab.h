/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_AB_H
#define EXO_NYX_AB_H
#include <stdint.h>
#include <string.h>
#define AB_MAGIC 0x3142584eu
#define AB_NONE 2u
#define AB_TRIES 2u
#define AB_HANDOFF_OFFSET 64u
#define AB_RUNTIME_OFFSET 160u
struct ab_state {uint32_t magic,seq,good,trial,tries;uint8_t digest[2][32];uint32_t checksum;};
_Static_assert(sizeof(struct ab_state)==88,"AB journal ABI");
static inline uint32_t ab_checksum(const struct ab_state *s){
    const uint8_t *p=(const uint8_t *)s;uint32_t h=2166136261u;
    for(unsigned i=0;i<84;i++)h=(h^p[i])*16777619u;
    return h;
}
static inline int ab_hash_valid(const uint8_t *p){
    unsigned v=0;for(unsigned i=0;i<32;i++)v|=p[i];return v!=0;
}
static inline int ab_valid(const struct ab_state *s){
    return s->magic==AB_MAGIC&&s->seq&&s->good<2&&s->trial<=AB_NONE&&
      (s->trial==AB_NONE?s->tries==0:(s->trial!=s->good&&s->tries<=AB_TRIES&&ab_hash_valid(s->digest[s->trial])))&&
      ab_hash_valid(s->digest[s->good])&&s->checksum==ab_checksum(s);
}
static inline int ab_latest(const struct ab_state *a,const struct ab_state *b){
    int va=ab_valid(a),vb=ab_valid(b);
    if(!va&&!vb)return -1;
    if(va&&vb&&a->seq==b->seq)return -2;
    return va&&(!vb||a->seq>b->seq)?0:1;
}
static inline int ab_next(struct ab_state *out,const struct ab_state *s){
    if(!ab_valid(s)||s->seq==UINT32_MAX)return 0;
    *out=*s;out->seq++;return 1;
}
static inline int ab_arm(struct ab_state *out,const struct ab_state *s,const uint8_t *digest){
    /* Reserve sequence space for arm, both attempts and final confirm/rollback. */
    if(!ab_valid(s)||s->trial!=AB_NONE||s->seq>UINT32_MAX-(AB_TRIES+2u)||
       !ab_hash_valid(digest)||!ab_next(out,s))return 0;
    out->trial=1u-s->good;out->tries=AB_TRIES;
    memcpy(out->digest[out->trial],digest,32);out->checksum=ab_checksum(out);return 1;
}
static inline int ab_attempt(struct ab_state *out,const struct ab_state *s){
    if(!ab_valid(s)||s->trial==AB_NONE||!s->tries||!ab_next(out,s))return 0;
    out->tries--;out->checksum=ab_checksum(out);return 1;
}
/* Single desktop attempt. Only a fresh activation can enter this path. */
static inline int ab_attempt_once(struct ab_state *out,const struct ab_state *s){
    if(s->tries!=AB_TRIES||!ab_attempt(out,s))return 0;
    out->tries=0;out->checksum=ab_checksum(out);return 1;
}
static inline int ab_rollback(struct ab_state *out,const struct ab_state *s){
    if(!ab_valid(s)||s->trial==AB_NONE||!ab_next(out,s))return 0;
    memset(out->digest[s->trial],0,32);out->trial=AB_NONE;out->tries=0;
    out->checksum=ab_checksum(out);return 1;
}
static inline int ab_confirm(struct ab_state *out,const struct ab_state *s,const struct ab_state *handoff){
    if(!ab_valid(s)||!ab_valid(handoff)||s->trial==AB_NONE||s->tries>=AB_TRIES||
       memcmp(s,handoff,sizeof *s)||!ab_next(out,s))return 0;
    out->good=s->trial;out->trial=AB_NONE;out->tries=0;out->checksum=ab_checksum(out);return 1;
}
/* A handoff belongs only to the trial that was actually launched. */
static inline int ab_trial_running(const struct ab_state *h,uint32_t marker){
    return h&&ab_valid(h)&&h->trial<2&&h->tries<AB_TRIES&&
        marker==0xa0u+h->trial;
}
static inline int ab_confirm_running(struct ab_state *out,const struct ab_state *s,
    const struct ab_state *handoff,uint32_t marker){
    return ab_trial_running(handoff,marker)&&ab_confirm(out,s,handoff);
}
#endif
