/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_VIRTIO_NET_H
#define EXO_VIRTIO_NET_H
#include "virtqueue_split.h"

/* Modern VirtIO 1.2, one RX/TX pair, no negotiated offloads or merge.
 * Synthetic RAM only. Caller quiesces guest and serializes all calls.
 * Backend callback must not mutate guest RAM, mappings or queue state;
 * return 1 only after accepting/copying a complete immutable frame. */
#define VN_HDR 12u
#define VN_MIN_FRAME 14u
#define VN_MAX_FRAME 1514u
#define VN_MAX_PACKET (VN_HDR+VN_MAX_FRAME)
enum vn_result { VN_OK, VN_EMPTY, VN_SHORT, VN_INVALID, VN_BUSY };
struct vn_layout { unsigned size; uint64_t desc,avail,used; };
struct vn_device { struct vq_split rx,tx; uint32_t generation; };
typedef int (*vn_sink)(void *,const unsigned char *,size_t);
static inline int vn_disjoint(const struct vq_split *a,const struct vq_split *b)
{
    const struct vq_range ar[]={a->desc,a->avail,a->used};
    const struct vq_range br[]={b->desc,b->avail,b->used};
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)
        if(vq_overlap(ar[i],br[j]))return 0;
    return 1;
}
static inline int vn_init(struct vn_device *d,const struct exo_gmem *m,
    struct vn_layout rx,struct vn_layout tx,uint32_t generation)
{
    struct vn_device n={0};
    if(!d||!vq_init(&n.rx,m,rx.size,rx.desc,rx.avail,rx.used,generation)||
       !vq_init(&n.tx,m,tx.size,tx.desc,tx.avail,tx.used,generation)||
       !vn_disjoint(&n.rx,&n.tx))return 0;
    n.generation=generation;*d=n;return 1;
}
static inline enum vn_result vn_chain(const struct vn_device *d,uint32_t generation,
    int write,struct vq_chain *c)
{
    if(!d||!generation||d->generation!=generation)return VN_INVALID;
    const struct vq_split *q=write?&d->rx:&d->tx,*other=write?&d->tx:&d->rx;
    enum vq_result r=vq_inspect(q,generation,write,c);
    if(r!=VQ_OK)return r==VQ_EMPTY?VN_EMPTY:VN_INVALID;
    for(unsigned i=0;i<c->count;i++)
        if(vq_overlap(c->part[i],other->desc)||vq_overlap(c->part[i],other->avail)||
           vq_overlap(c->part[i],other->used))return VN_INVALID;
    return VN_OK;
}
static inline enum vn_result vn_tx(struct vn_device *d,uint32_t generation,
    vn_sink sink,void *ctx)
{
    if(!sink)return VN_INVALID;
    struct vq_chain c;
    enum vn_result r=vn_chain(d,generation,0,&c);
    if(r!=VN_OK)return r;
    if(c.total<VN_HDR+VN_MIN_FRAME||c.total>VN_MAX_PACKET)return VN_INVALID;
    unsigned char b[VN_MAX_PACKET];size_t pos=0;
    for(unsigned i=0;i<c.count;i++){
        if(exo_gmem_read(d->tx.mem,c.part[i].addr,b+pos,c.part[i].len))return VN_INVALID;
        pos+=c.part[i].len;
    }
    /* No checksum or segmentation offloads negotiated. Other TX hint
     * fields, including num_buffers, are unused in this subset. */
    if(b[0]||b[1])return VN_INVALID;
    if(sink(ctx,b+VN_HDR,c.total-VN_HDR)!=1)return VN_BUSY;
    vq_complete(&d->tx,c.head,0);return VN_OK;
}
static inline enum vn_result vn_rx(struct vn_device *d,uint32_t generation,
    const unsigned char *frame,size_t length)
{
    if(!frame||length<VN_MIN_FRAME||length>VN_MAX_FRAME)return VN_INVALID;
    struct vq_chain c;
    enum vn_result r=vn_chain(d,generation,1,&c);
    if(r!=VN_OK)return r;
    if(c.total<VN_HDR+length)return VN_SHORT;
    unsigned char b[VN_MAX_PACKET]={0};
    vq_put16(b+10,1);memcpy(b+VN_HDR,frame,length);
    size_t pos=0,total=VN_HDR+length;
    for(unsigned i=0;i<c.count&&pos<total;i++){
        size_t n=c.part[i].len;
        if(n>total-pos)n=total-pos;
        if(exo_gmem_write(d->rx.mem,c.part[i].addr,b+pos,n))return VN_INVALID;
        pos+=n;
    }
    vq_complete(&d->rx,c.head,(uint32_t)total);return VN_OK;
}
#endif
