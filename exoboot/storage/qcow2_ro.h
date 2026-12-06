/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_QCOW2_RO_H
#define EXO_QCOW2_RO_H
#include "../core/block.h"
#include <string.h>
#define EXO_QC_OFFSET UINT64_C(0x00fffffffffffe00)
#define EXO_QC_COPIED (UINT64_C(1)<<63)
struct exo_qcow2 {
    const struct exo_block *source;
    unsigned char *scratch;
    uint64_t bytes, virtual_bytes, cluster, l1, l1_bytes, ref, ref_bytes;
    uint32_t version, l1_count;
};
static inline uint32_t exo_qc_be32(const unsigned char *p)
{return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static inline uint64_t exo_qc_be64(const unsigned char *p)
{return ((uint64_t)exo_qc_be32(p)<<32)|exo_qc_be32(p+4);}
static inline int exo_qc_span(const struct exo_qcow2 *q,uint64_t off,uint64_t len)
{return off>=q->cluster && !(off%q->cluster) && off<=q->bytes && len<=q->bytes-off;}
static inline int exo_qc_overlap(uint64_t a,uint64_t n,uint64_t b,uint64_t m)
{return a<b+m && b<a+n;}
static inline int exo_qc_data_span(const struct exo_qcow2 *q,uint64_t off)
{
    return exo_qc_span(q,off,q->cluster) &&
      !exo_qc_overlap(off,q->cluster,q->l1,q->l1_bytes) &&
      !exo_qc_overlap(off,q->cluster,q->ref,q->ref_bytes);
}
static inline int exo_qc_entry(struct exo_qcow2 *q,uint64_t off,uint64_t *value)
{
    if(exo_block_read(q->source,off/512,1,q->scratch,512))return -1;
    *value=exo_qc_be64(q->scratch+off%512);return 0;
}
/* Read-only standalone v2/v3 standard clusters. Source and scratch remain
 * caller-owned and immutable/exclusive respectively, with serialized calls.
 * Scratch must satisfy source DMA alignment, and must not alias output.
 * No compressed data, backing chains, external files, snapshots or encryption.
 * This is not a refcount/metadata integrity checker; use qemu-img check
 * before attachment. Reads may partially fill destination on failure. */
static inline int exo_qc_read(void *ctx,uint64_t off,void *buf,size_t len)
{
    struct exo_qcow2 *q=ctx;
    if(!q||!buf||!len||off%512||len%512||off>q->virtual_bytes||
       len>q->virtual_bytes-off)return -1;
    unsigned char *out=buf;
    while(len){
        uint64_t c=off/q->cluster, within=off%q->cluster;
        uint64_t entries=q->cluster/8, i=c/entries, l1e,l2e=0,table=0;
        if(i>=q->l1_count||exo_qc_entry(q,q->l1+8*i,&l1e)||
           (l1e&~(EXO_QC_OFFSET|EXO_QC_COPIED)))return -1;
        table=l1e&EXO_QC_OFFSET;
        if(!table&&l1e)return -1;
        if(table&&(!exo_qc_data_span(q,table)||
           exo_qc_entry(q,table+8*(c%entries),&l2e)))return -1;
        uint64_t allowed=EXO_QC_OFFSET|EXO_QC_COPIED|(q->version==3?1u:0u);
        if(l2e&~allowed)return -1;
        uint64_t data=l2e&EXO_QC_OFFSET;
        if((!data&&(l2e&EXO_QC_COPIED))||
           (data&&(!exo_qc_data_span(q,data)||data==table)))return -1;
        size_t n=(q->cluster-within<len)?(size_t)(q->cluster-within):len;
        if(!data||(l2e&1))memset(out,0,n);
        else {
            /* Bounce one sector at a time: no DMA alignment assumption on out. */
            for(size_t j=0;j<n;j+=512){
                if(exo_block_read(q->source,(data+within+j)/512,1,q->scratch,512))return -1;
                memcpy(out+j,q->scratch,512);
            }
        }
        off+=n;out+=n;len-=n;
    }
    return 0;
}
static const struct exo_block_ops exo_qc_ops={exo_qc_read,0,0};
static inline int exo_qcow2_attach(struct exo_qcow2 *q,struct exo_block *out,
    const struct exo_block *source,void *scratch,size_t capacity)
{
    if(!q||!out||out==source||!exo_block_valid(source)||!source->readonly||
       source->sector_size!=512||!scratch||capacity<512||source->ops==&exo_qc_ops)
        return EXO_BLK_INVALID;
    int rc=exo_block_read(source,0,1,scratch,capacity);
    if(rc)return rc;
    const unsigned char *p=scratch;
    struct exo_qcow2 v={0};
    if(exo_qc_be32(p)!=0x514649fb)return EXO_BLK_INVALID;
    v.version=exo_qc_be32(p+4);
    if(v.version!=2&&v.version!=3)return EXO_BLK_UNSUPPORTED;
    unsigned bits=exo_qc_be32(p+20);
    if(bits<9||bits>21)return EXO_BLK_UNSUPPORTED;
    v.cluster=UINT64_C(1)<<bits;v.bytes=source->sectors*512;
    v.virtual_bytes=exo_qc_be64(p+24);
    if(exo_qc_be64(p+8)||exo_qc_be32(p+32)||exo_qc_be32(p+60)||
       exo_qc_be64(p+64))return EXO_BLK_UNSUPPORTED;
    if(v.version==3){
        uint32_t h=exo_qc_be32(p+100);
        if(exo_qc_be64(p+72)||exo_qc_be64(p+88)||exo_qc_be32(p+96)!=4||
           h<104||h>v.cluster||h%8)return EXO_BLK_UNSUPPORTED;
    }
    v.l1_count=exo_qc_be32(p+36);v.l1=exo_qc_be64(p+40);
    v.ref=exo_qc_be64(p+48);v.ref_bytes=(uint64_t)exo_qc_be32(p+56)*v.cluster;
    uint64_t l1_need=(uint64_t)v.l1_count*8;
    v.l1_bytes=(l1_need+v.cluster-1)&~(v.cluster-1);
    if(!v.virtual_bytes||v.virtual_bytes%512||!v.l1_count||!v.ref_bytes||
       (v.virtual_bytes-1)/v.cluster/(v.cluster/8)>=v.l1_count||
       !exo_qc_span(&v,v.l1,v.l1_bytes)||!exo_qc_span(&v,v.ref,v.ref_bytes)||
       exo_qc_overlap(v.l1,v.l1_bytes,v.ref,v.ref_bytes))return EXO_BLK_INVALID;
    v.source=source;v.scratch=scratch;
    *q=v;*out=(struct exo_block){&exo_qc_ops,q,v.virtual_bytes/512,512,1};
    return EXO_BLK_OK;
}
#endif
