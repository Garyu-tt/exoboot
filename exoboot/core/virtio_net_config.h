/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_VIRTIO_NET_CONFIG_H
#define EXO_VIRTIO_NET_CONFIG_H
#include "virtio_net.h"

/* Transport-independent modern VirtIO 1.2 initialization subset.
 * Trusted serialized supervisor owns all state and stable guest RAM.
 * No PCI/MMIO access, concurrent guest execution or IRQ delivery. */
#define VNC_F_MAC (UINT64_C(1)<<5)
#define VNC_F_STATUS (UINT64_C(1)<<16)
#define VNC_F_VERSION_1 (UINT64_C(1)<<32)
#define VNC_FEATURES (VNC_F_MAC|VNC_F_STATUS|VNC_F_VERSION_1)
enum { VNC_ACK=1,VNC_DRIVER=2,VNC_DRIVER_OK=4,VNC_FEATURES_OK=8,
       VNC_NEEDS_RESET=64,VNC_FAILED=128 };
struct vnc_device {
    struct vn_device net;
    uint64_t accepted;
    uint32_t generation;
    uint8_t mac[6],status,link,config_generation,queues;
};
static inline int vnc_init(struct vnc_device *d,const uint8_t mac[6],uint32_t generation)
{
    if(!d||!mac||!generation||(mac[0]&1))return 0;
    unsigned bits=0;
    for(unsigned i=0;i<6;i++)bits|=mac[i];
    if(!bits)return 0;
    struct vnc_device n={0};
    memcpy(n.mac,mac,6);n.generation=generation;*d=n;return 1;
}
/* Reset is synchronous only with guest stopped and backend quiesced.
 * Keep the physical-link observation and stable device MAC. */
static inline int vnc_reset(struct vnc_device *d)
{
    if(!d||!d->generation||d->generation==UINT32_MAX)return 0;
    struct vnc_device n={0};
    n.generation=d->generation+1;n.link=d->link;
    memcpy(n.mac,d->mac,6);*d=n;return 1;
}
static inline int vnc_features(struct vnc_device *d,uint64_t features)
{
    if(!d||!d->generation||d->status!=(VNC_ACK|VNC_DRIVER))return 0;
    d->accepted=features;return 1;
}
/* The driver writes cumulative status bits. An unsupported feature set
 * leaves FEATURES_OK clear on readback; the driver may reset and retry.
 * Restricted sequence: no batching of initialization transitions. */
static inline int vnc_status(struct vnc_device *d,unsigned status)
{
    if(!d||!d->generation||status>255)return 0;
    if(!status)return vnc_reset(d);
    if(d->status&(VNC_FAILED|VNC_NEEDS_RESET))return 0;
    if(status==(unsigned)(d->status|VNC_FAILED)){
        d->status=(uint8_t)status;return 1;
    }
    if(status==d->status)return 1;
    switch(d->status){
    case 0:
        if(status!=VNC_ACK)return 0;
        break;
    case VNC_ACK:
        if(status!=(VNC_ACK|VNC_DRIVER))return 0;
        break;
    case VNC_ACK|VNC_DRIVER:
        if(status!=(VNC_ACK|VNC_DRIVER|VNC_FEATURES_OK)||
           !(d->accepted&VNC_F_VERSION_1)||(d->accepted&~VNC_FEATURES))return 0;
        break;
    case VNC_ACK|VNC_DRIVER|VNC_FEATURES_OK:
        if(status!=(VNC_ACK|VNC_DRIVER|VNC_FEATURES_OK|VNC_DRIVER_OK)||!d->queues)return 0;
        break;
    default:return 0;
    }
    d->status=(uint8_t)status;return 1;
}
static inline int vnc_configure(struct vnc_device *d,const struct exo_gmem *m,
    struct vn_layout rx,struct vn_layout tx)
{
    if(!d||d->status!=(VNC_ACK|VNC_DRIVER|VNC_FEATURES_OK)||d->queues||
       !vn_init(&d->net,m,rx,tx,d->generation))return 0;
    d->queues=1;return 1;
}
static inline int vnc_link(struct vnc_device *d,unsigned up)
{
    if(!d||!d->generation||up>1)return 0;
    if(d->link!=up){d->link=(uint8_t)up;d->config_generation++;}
    return 1;
}
/* Byte snapshot of the offered MAC and link status configuration.
 * A transport must gate guest fields by negotiated features as needed. */
static inline int vnc_config_read(const struct vnc_device *d,unsigned offset,
    unsigned char *out,size_t length)
{
    if(!d||!d->generation||!out||!length||offset>=8||length>8-offset)return 0;
    unsigned char config[8];
    memcpy(config,d->mac,6);vq_put16(config+6,d->link);
    memcpy(out,config+offset,length);return 1;
}
static inline int vnc_ready(const struct vnc_device *d,uint32_t generation)
{
    return d&&generation&&d->generation==generation&&d->queues&&
        d->status==(VNC_ACK|VNC_DRIVER|VNC_FEATURES_OK|VNC_DRIVER_OK);
}
static inline enum vn_result vnc_tx(struct vnc_device *d,uint32_t generation,vn_sink sink,void *ctx)
{
    if(!vnc_ready(d,generation)||!sink)return VN_INVALID;
    if(!d->link)return VN_BUSY;
    enum vn_result r=vn_tx(&d->net,generation,sink,ctx);
    if(r==VN_INVALID)d->status|=VNC_NEEDS_RESET;
    return r;
}
static inline enum vn_result vnc_rx(struct vnc_device *d,uint32_t generation,
    const unsigned char *frame,size_t length)
{
    if(!vnc_ready(d,generation))return VN_INVALID;
    if(!d->link)return VN_BUSY;
    if(!frame||length<VN_MIN_FRAME||length>VN_MAX_FRAME)return VN_INVALID;
    enum vn_result r=vn_rx(&d->net,generation,frame,length);
    if(r==VN_INVALID)d->status|=VNC_NEEDS_RESET;
    return r;
}
#endif
