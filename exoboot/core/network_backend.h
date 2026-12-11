/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NETWORK_BACKEND_H
#define EXO_NETWORK_BACKEND_H
#include "network_transport.h"
#include "../../bdk/net/meapi_fullmac.h"
/* Normalized backend adapter. Requires an independently qualified transport.
 * No bus commands, firmware loading, radio control or secret capture.
 * All observations are serialized and supplied by the trusted backend;
 * scan results never imply an authenticated association. */
#define NB_HEALTH_MS 2000u
struct nb_backend {
    struct nt_transport net;
    struct nw_cache cache;
    uint32_t epoch,last_seen,event;
    unsigned attached,fault;
};
static inline int nb_attach(struct nb_backend *b,uint32_t epoch,uint32_t now,
    nt_send send,void *ctx)
{
    if(!b||b->attached||b->fault||!epoch||epoch<=b->epoch||!send)return 0;
    if(!b->net.send&&!nt_init(&b->net,send,ctx))return 0;
    if(b->net.send!=send||b->net.ctx!=ctx||b->net.fabric.uplink.phase!=NS_IDLE)return 0;
    nw_reset(&b->cache,epoch);
    b->epoch=epoch;b->last_seen=now;b->event=0;b->attached=1;return 1;
}
static inline void nb_fail(struct nb_backend *b,uint32_t now)
{
    b->fault=1;b->attached=0;
    nw_reset(&b->cache,0);
    if(b->net.fabric.uplink.phase!=NS_IDLE)
        ns_down(&b->net.fabric.uplink,NS_FAULT,now);
    b->net.fabric.dhcp=(struct dc_client){0};
    b->net.probe=(struct ap_probe){0};
    nf_tick(&b->net.fabric,now);
}
static inline int nb_live(struct nb_backend *b,uint32_t epoch,uint32_t now)
{
    if(!b||!b->attached||b->fault||b->net.busy||epoch!=b->epoch)return 0;
    if((uint32_t)(now-b->last_seen)>=NB_HEALTH_MS){nb_fail(b,now);return 0;}
    nf_tick(&b->net.fabric,now);
    if(b->net.fabric.uplink.phase==NS_FAULT){nb_fail(b,now);return 0;}
    return 1;
}
static inline int nb_event(struct nb_backend *b,uint32_t epoch,uint32_t event,uint32_t now)
{
    if(!nb_live(b,epoch,now)||!event||event<=b->event)return 0;
    b->event=event;return 1;
}
static inline int nb_health(struct nb_backend *b,uint32_t epoch,uint32_t event,
    int healthy,uint32_t now)
{
    if(!nb_event(b,epoch,event,now))return 0;
    if(healthy!=1){nb_fail(b,now);return 0;}
    b->last_seen=now;return 1;
}
static inline int nb_scan(struct nb_backend *b,uint32_t epoch,uint32_t sequence,
    const struct fm_record *records,unsigned count,uint32_t now)
{
    return nb_live(b,epoch,now)&&fm_publish(&b->cache,epoch,sequence,records,count,now);
}
static inline int nb_select(struct nb_backend *b,uint32_t epoch,uint32_t sequence,
    const struct wp_list *profiles,const uint8_t id[16],unsigned row,
    unsigned proof,uint32_t now,uint64_t *ticket)
{
    if(!nb_live(b,epoch,now)||sequence!=b->cache.sequence)return 0;
    return nf_begin(&b->net.fabric,profiles,id,&b->cache,row,proof,now,ticket);
}
static inline int nb_associated(struct nb_backend *b,uint32_t epoch,uint32_t event,
    uint64_t ticket,const struct ns_target *actual,unsigned proof,
    uint32_t xid,const uint8_t mac[6],uint32_t now)
{
    if(!nb_live(b,epoch,now)||!ns_matches(&b->net.fabric.uplink,ticket)||
       !nb_event(b,epoch,event,now))return 0;
    if(!ns_associated(&b->net.fabric.uplink,ticket,actual,proof,now))return 0;
    if((mac&&b->net.fabric.role!=NF_NONE&&!memcmp(mac,b->net.fabric.guest.mac,6))||
       !nf_dhcp_begin(&b->net.fabric,ticket,xid,mac,now)){
        nt_link_lost(&b->net,ticket,now);return 0;
    }
    return 1;
}
static inline int nb_poll(struct nb_backend *b,uint32_t epoch,uint32_t now)
{
    if(!nb_live(b,epoch,now))return 0;
    if(b->net.fabric.dhcp.phase==DC_BOUND)
        return nt_probe_poll(&b->net,b->net.fabric.uplink.generation,now);
    return nt_poll(&b->net,now);
}
static inline int nb_ingress(struct nb_backend *b,uint32_t epoch,uint64_t ticket,
    const uint8_t *frame,size_t n,uint32_t now)
{
    if(!nb_live(b,epoch,now)||!frame||n<14)return 0;
    if(de_u16(frame+12)==0x0806)return nt_probe_rx(&b->net,ticket,now,frame,n);
    return nt_dhcp_rx(&b->net,ticket,now,frame,n);
}
static inline int nb_commit(struct nb_backend *b,uint32_t epoch,uint64_t ticket,
    unsigned proof,int complete,uint32_t now)
{
    return nb_live(b,epoch,now)&&nt_commit(&b->net,ticket,proof,complete,now);
}
static inline int nb_lost(struct nb_backend *b,uint32_t epoch,uint32_t event,
    uint64_t ticket,uint32_t now)
{
    if(!nb_live(b,epoch,now)||!ns_matches(&b->net.fabric.uplink,ticket)||
       !nb_event(b,epoch,event,now))return 0;
    return nt_link_lost(&b->net,ticket,now);
}
static inline int nb_retire(struct nb_backend *b,uint32_t epoch,uint32_t event,
    uint64_t ticket,int drained,uint32_t now)
{
    if(!nb_live(b,epoch,now)||!ns_matches(&b->net.fabric.uplink,ticket)||
       !nb_event(b,epoch,event,now))return 0;
    int ok=ns_retire(&b->net.fabric.uplink,ticket,drained,now);
    if(b->net.fabric.uplink.phase==NS_FAULT)nb_fail(b,now);
    return ok;
}
static inline int nb_detach(struct nb_backend *b,uint32_t epoch,int drained,uint32_t now)
{
    if(!nb_live(b,epoch,now)||b->net.fabric.uplink.phase!=NS_IDLE||drained!=1)return 0;
    b->attached=0;nw_reset(&b->cache,0);return 1;
}
static inline int nb_guest_prepare(struct nb_backend *b,uint32_t epoch,enum nf_role role,
    const uint8_t mac[6],int retired,uint32_t now)
{
    if(!nb_live(b,epoch,now))return 0;
    if(role!=NF_NONE&&(!mac||(b->net.fabric.dhcp.generation&&
       !memcmp(mac,b->net.fabric.dhcp.mac,6))))return 0;
    return nf_guest(&b->net.fabric,role,mac,retired);
}
static inline int nb_guest_bind(struct nb_backend *b,uint32_t epoch,uint64_t ticket,
    uint32_t generation,int drained,uint32_t now)
{
    return nb_live(b,epoch,now)&&nf_bind_guest(&b->net.fabric,ticket,generation,drained,now);
}
static inline enum vn_result nb_guest_tx(struct nb_backend *b,uint32_t epoch,
    uint32_t generation,uint32_t now)
{
    return nb_live(b,epoch,now)?nt_tx(&b->net,generation,now):VN_INVALID;
}
static inline enum vn_result nb_guest_rx(struct nb_backend *b,uint32_t epoch,uint64_t ticket,
    uint32_t generation,const uint8_t *frame,size_t n,uint32_t now)
{
    return nb_live(b,epoch,now)?nt_rx(&b->net,ticket,generation,frame,n,now):VN_INVALID;
}
#endif
