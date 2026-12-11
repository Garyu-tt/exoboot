/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_NONCE_H
#define EXO_WLAN_NONCE_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
/* Reference lifecycle only. The trusted backend must implement durable,
 * rollback-resistant compare-and-reserve, bound to a non-reused key ID.
 * One serialized writer, no cloned live lease, no ordinary FAT substitute.
 * A successful reserve burns the entire range even if power is lost.
 * No key creation, hardware operation, persistent implementation or reset. */
#define WN_ID 16u
#define WN_BYTES 12u
#define WN_BATCH 64u
enum wn_state { WN_EMPTY, WN_ACTIVE, WN_FAULT };
struct wn_ops {
    int (*read)(void *,const uint8_t[WN_ID],uint64_t *);
    int (*reserve)(void *,const uint8_t[WN_ID],uint64_t expected,uint64_t exclusive);
};
struct wn_lease {
    const struct wn_ops *ops;
    void *ctx;
    uint8_t key_id[WN_ID];
    uint64_t next,end;
    enum wn_state state;
};
static inline int wn_bind(struct wn_lease *s,const struct wn_ops *ops,
    void *ctx,const uint8_t key_id[WN_ID])
{
    if(!s||s->state!=WN_EMPTY||!ops||!ops->read||!ops->reserve||!key_id)return 0;
    unsigned v=0;for(unsigned i=0;i<WN_ID;i++)v|=key_id[i];
    if(!v)return 0;
    uint64_t high=0;
    if(ops->read(ctx,key_id,&high)!=1||high==UINT64_MAX){
        s->state=WN_FAULT;return 0;
    }
    s->ops=ops;s->ctx=ctx;memcpy(s->key_id,key_id,WN_ID);
    s->next=s->end=high;s->state=WN_ACTIVE;return 1;
}
/* wc_crypto.nonce-compatible. Counter starts at durable high water mark.
 * 32-bit fixed domain followed by big-endian 64-bit counter.
 * This key must be dedicated to this exact nonce domain/allocator.
 * UINT64_MAX is the exclusive limit, never an issued counter. */
static inline int wn_next(void *ctx,uint8_t out[WN_BYTES])
{
    struct wn_lease *s=ctx;
    if(!s||!out||s->state!=WN_ACTIVE)return 0;
    if(s->next==s->end){
        if(s->end>UINT64_MAX-WN_BATCH||
           s->ops->reserve(s->ctx,s->key_id,s->end,s->end+WN_BATCH)!=1){
            s->state=WN_FAULT;return 0;
        }
        s->end+=WN_BATCH;
    }
    uint64_t value=s->next++;
    uint8_t b[WN_BYTES]={'W','C','R','1'};
    for(unsigned i=0;i<8;i++)b[4+i]=(uint8_t)(value>>(56-8*i));
    memcpy(out,b,sizeof b);return 1;
}
#endif
