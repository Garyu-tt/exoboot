/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_VIRTQUEUE_SPLIT_H
#define EXO_VIRTQUEUE_SPLIT_H
#include "guest_memory.h"

/* Serialized synthetic guest RAM, modern little-endian direct split ring.
 * No DMA, MMIO, interrupt delivery, indirect descriptors or EVENT_IDX.
 * Caller owns nonaliasing RAM mappings, queue metadata and bounce buffers.
 * Only a quiesced provisioning owner may initialize/reset a queue. */
#define VQ_MAX 64u
#define VQ_BUFFER_MAX 4096u
#define VQ_NEXT 1u
#define VQ_WRITE 2u
enum vq_result { VQ_OK, VQ_EMPTY, VQ_SHORT, VQ_INVALID };
struct vq_range { uint64_t addr; size_t len; };
struct vq_split {
    const struct exo_gmem *mem;
    struct vq_range desc,avail,used;
    uint16_t size,last_avail,last_used;
    uint32_t generation;
};
struct vq_chain {
    struct vq_range part[VQ_MAX];
    unsigned count;
    size_t total;
    uint16_t head;
};
static inline uint16_t vq_le16(const unsigned char *p)
{return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static inline uint32_t vq_le32(const unsigned char *p)
{return (uint32_t)vq_le16(p)|((uint32_t)vq_le16(p+2)<<16);}
static inline uint64_t vq_le64(const unsigned char *p)
{return (uint64_t)vq_le32(p)|((uint64_t)vq_le32(p+4)<<32);}
static inline void vq_put16(unsigned char *p,uint16_t n)
{p[0]=(unsigned char)n;p[1]=(unsigned char)(n>>8);}
static inline void vq_put32(unsigned char *p,uint32_t n)
{vq_put16(p,(uint16_t)n);vq_put16(p+2,(uint16_t)(n>>16));}
static inline int vq_overlap(struct vq_range a,struct vq_range b)
{return a.addr<b.addr+b.len&&b.addr<a.addr+a.len;}
static inline int vq_init(struct vq_split *q,const struct exo_gmem *m,
    unsigned size,uint64_t desc,uint64_t avail,uint64_t used,uint32_t generation)
{
    if(!q||!generation||!size||size>VQ_MAX||(size&(size-1))||
       desc%16||avail%2||used%4)return 0;
    struct vq_split next={.mem=m,.desc={desc,16u*size},
        .avail={avail,4u+2u*size},.used={used,4u+8u*size},
        .size=(uint16_t)size,.generation=generation};
    if(exo_gmem_span(m,desc,next.desc.len,EXO_GMEM_READ)||
       exo_gmem_span(m,avail,next.avail.len,EXO_GMEM_READ)||
       exo_gmem_span(m,used,next.used.len,EXO_GMEM_WRITE)||
       exo_gmem_span(m,used,4,EXO_GMEM_READ)||
       vq_overlap(next.desc,next.avail)||vq_overlap(next.desc,next.used)||
       vq_overlap(next.avail,next.used))return 0;
    unsigned char h[4];
    if(exo_gmem_read(m,avail,h,4)||vq_le16(h+2)||
       exo_gmem_read(m,used,h,4)||vq_le16(h+2))return 0;
    *q=next;return 1;
}
static inline enum vq_result vq_inspect(const struct vq_split *q,
    uint32_t generation,int write,struct vq_chain *out)
{
    if(!q||!out||!generation||q->generation!=generation||
       !q->size||q->size>VQ_MAX||(q->size&(q->size-1))||
       (write!=0&&write!=1))return VQ_INVALID;
    const struct exo_gmem *m=q->mem;
    unsigned char h[4],d[16];
    if(exo_gmem_read(m,q->avail.addr,h,4))return VQ_INVALID;
    uint16_t pending=(uint16_t)(vq_le16(h+2)-q->last_avail);
    if(pending>q->size||exo_gmem_read(m,q->used.addr,h,4)||
       vq_le16(h+2)!=q->last_used)return VQ_INVALID;
    if(!pending)return VQ_EMPTY;
    uint64_t entry=q->avail.addr+4+2u*(q->last_avail&(q->size-1));
    if(exo_gmem_read(m,entry,h,2))return VQ_INVALID;
    uint16_t index=vq_le16(h);
    struct vq_chain c={.head=index};
    uint64_t visited=0;
    for(;;){
        if(index>=q->size||(visited&(UINT64_C(1)<<index)))return VQ_INVALID;
        visited|=UINT64_C(1)<<index;
        if(exo_gmem_read(m,q->desc.addr+16u*index,d,16))return VQ_INVALID;
        struct vq_range r={vq_le64(d),vq_le32(d+8)};
        unsigned flags=vq_le16(d+12);
        if((flags&~(VQ_NEXT|VQ_WRITE))||!!(flags&VQ_WRITE)!=write||
           !r.len||r.len>VQ_BUFFER_MAX-c.total||
           exo_gmem_span(m,r.addr,r.len,write?EXO_GMEM_WRITE:EXO_GMEM_READ)||
           vq_overlap(r,q->desc)||vq_overlap(r,q->avail)||vq_overlap(r,q->used))
            return VQ_INVALID;
        for(unsigned i=0;i<c.count;i++)if(vq_overlap(r,c.part[i]))return VQ_INVALID;
        c.part[c.count++]=r;c.total+=r.len;
        if(!(flags&VQ_NEXT))break;
        index=vq_le16(d+14);
    }
    uint64_t slot=q->used.addr+4+8u*(q->last_used&(q->size-1));
    if(exo_gmem_span(m,slot,8,EXO_GMEM_WRITE)||
       exo_gmem_span(m,q->used.addr+2,2,EXO_GMEM_WRITE))return VQ_INVALID;
    *out=c;return VQ_OK;
}
/* Publication after copying. Caller guarantees immutable maps and rings
 * throughout this synchronous operation; no concurrent guest execution. */
static inline void vq_complete(struct vq_split *q,uint16_t head,uint32_t n)
{
    unsigned char b[8];
    vq_put32(b,head);vq_put32(b+4,n);
    (void)exo_gmem_write(q->mem,q->used.addr+4+8u*(q->last_used&(q->size-1)),b,8);
    q->last_used++;q->last_avail++;
    vq_put16(b,q->last_used);
    (void)exo_gmem_write(q->mem,q->used.addr+2,b,2);
}
/* TX consumes a chain only after copying all bytes into caller storage.
 * RX requires sufficient space; unused tail bytes remain unchanged.
 * used.len is zero on TX, exact bytes written on RX. */
static inline enum vq_result vq_tx(struct vq_split *q,uint32_t generation,
    unsigned char *out,size_t capacity,size_t *length)
{
    if(!out||!length)return VQ_INVALID;
    struct vq_chain c;
    enum vq_result r=vq_inspect(q,generation,0,&c);
    if(r!=VQ_OK)return r;
    if(c.total>capacity)return VQ_SHORT;
    size_t pos=0;
    for(unsigned i=0;i<c.count;i++){
        (void)exo_gmem_read(q->mem,c.part[i].addr,out+pos,c.part[i].len);
        pos+=c.part[i].len;
    }
    vq_complete(q,c.head,0);*length=pos;return VQ_OK;
}
static inline enum vq_result vq_rx(struct vq_split *q,uint32_t generation,
    const unsigned char *in,size_t length)
{
    if(!in||!length||length>VQ_BUFFER_MAX)return VQ_INVALID;
    struct vq_chain c;
    enum vq_result r=vq_inspect(q,generation,1,&c);
    if(r!=VQ_OK)return r;
    if(length>c.total)return VQ_SHORT;
    size_t pos=0;
    for(unsigned i=0;i<c.count&&pos<length;i++){
        size_t n=c.part[i].len;
        if(n>length-pos)n=length-pos;
        (void)exo_gmem_write(q->mem,c.part[i].addr,in+pos,n);pos+=n;
    }
    vq_complete(q,c.head,(uint32_t)length);return VQ_OK;
}
#endif
