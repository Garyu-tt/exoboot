/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_LD16_RETAIN_H
#define EXO_LD16_RETAIN_H

/* Private to the serialized input reader. The allocation belongs to Nyx.
 * No fixed guest address, second file pass or USB pointer. */
struct ld16_retention {
    void *allocation;
    uint8_t *data[2];
    uint32_t copied[2], ticket;
    const struct exo_sha256_stream_ops *ops;
    uint8_t digest[2][32];
    unsigned checked, released;
};
static struct ld16_retention ld16_copy;

static inline void ld16_retain_begin(uint32_t ticket,const struct exo_sha256_stream_ops *ops)
{
    struct ld16_retention *c=&ld16_copy;
    if (!ticket || c->ticket || c->allocation || !ram_disk_guard_held(ticket)) return;
    const uint64_t stride=((uint64_t)ld16_inputs[0].size+63u)&~UINT64_C(63);
    const uint64_t bytes=stride+(((uint64_t)ld16_inputs[1].size+63u)&~UINT64_C(63))+63u;
    if (bytes>UINT32_MAX) return;
    void *base=heap_ld16_alloc((u32)bytes);
    if (!base) return; /* The ordinary streaming receipt remains available. */
    c->allocation=base;
    c->ticket=ticket;
    c->ops=ops;
    c->data[0]=(uint8_t *)(((uintptr_t)base+63u)&~(uintptr_t)63u);
    c->data[1]=c->data[0]+(size_t)stride;
}

static inline int ld16_retain_piece(uint32_t ticket,const struct exo_ld16_input *input,
                                    uint32_t offset,const uint8_t *data,uint32_t bytes)
{
    struct ld16_retention *c=&ld16_copy;
    if (!c->allocation) return !c->ticket;
    const unsigned i=input==ld16_inputs?0:1;
    if (c->ticket!=ticket || !ram_disk_guard_held(ticket) || c->released ||
        input!=ld16_inputs+i || !bytes || !data || !c->data[i] ||
        offset!=c->copied[i] || offset>input->size || bytes>input->size-offset) return 0;
    memcpy(c->data[i]+offset,data,bytes);
    c->copied[i]+=bytes;
    return 1;
}

/* After sample 64, SD stopped and driver pin still held. Use the Profile14
 * synchronous memory hash outside the sampling interval. A provider failure
 * leaves the allocation pinned. A clean mismatch only withholds the receipt. */
static inline int ld16_retain_recheck(uint32_t ticket,int (*idle)(void))
{
    struct ld16_retention *c=&ld16_copy;
    if (!c->allocation) return !c->ticket;
    if (ticket!=c->ticket || c->checked || c->released || !idle) return 0;
    for (unsigned i=0;i<2;++i) {
        if (!ld16_drivers_pinned(ticket) || idle()!=1 ||
            c->copied[i]!=ld16_inputs[i].size || !c->data[i] ||
            exo_sha256_stream_memory(c->digest[i],c->data[i],c->copied[i],c->ops) ||
            !ld16_drivers_pinned(ticket) || idle()!=1) return 0;
        if (!skr_r228_profile13_digest_matches(c->digest[i],ld16_inputs[i].sha256)) return 1;
    }
    c->checked=1;
    return 1;
}

static inline void ld16_retain_finish(void)
{
    struct ld16_retention *c=&ld16_copy;
    if (!c->allocation) return;
    free(c->allocation);
    c->allocation=NULL;
    c->data[0]=c->data[1]=NULL;
    c->ops=NULL;
    c->released=1;
}
#endif
