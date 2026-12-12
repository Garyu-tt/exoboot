/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NETWORK_BACKEND_H
#define EXO_NETWORK_BACKEND_H
#include "network_transport.h"
#include "../../bdk/net/meapi_fullmac.h"
#include "../../bdk/net/meapi_fullmac_event.h"
/* Normalized backend adapter. Requires an independently qualified transport.
 * No bus commands, firmware loading, radio control or secret capture.
 * All observations are serialized and supplied by the trusted backend;
 * scan results never imply an authenticated association. */
#define NB_HEALTH_MS 2000u
/* Optional host-owned runtime health; callback is read-only, bounded,
 * serialized and must not reenter the backend. */
typedef int (*nb_scope_check)(void *,uint64_t);
struct nb_backend {
    struct nt_transport net;
    struct nw_cache cache;
    struct fm_escan scan;
    uint32_t epoch,last_seen,event;
    unsigned attached,fault;
    nb_scope_check scope_check;
    void *scope_ctx;
    uint64_t scope_ticket,scope_uplink;
};
static inline int nb_attach(struct nb_backend *b,uint32_t epoch,uint32_t now,
    nt_send send,void *ctx)
{
    if(!b||b->attached||b->fault||!epoch||epoch<=b->epoch||!send)return 0;
    if(!b->net.send&&!nt_init(&b->net,send,ctx))return 0;
    if(b->net.send!=send||b->net.ctx!=ctx||b->net.fabric.uplink.phase!=NS_IDLE)return 0;
    nw_reset(&b->cache,epoch);
    memset(&b->scan,0,sizeof b->scan);
    b->epoch=epoch;b->last_seen=now;b->event=0;b->attached=1;return 1;
}
static inline void nb_fail(struct nb_backend *b,uint32_t now)
{
    b->fault=1;b->attached=0;
    b->scope_check=NULL;b->scope_ctx=NULL;b->scope_ticket=0;b->scope_uplink=0;
    nw_reset(&b->cache,0);
    memset(&b->scan,0,sizeof b->scan);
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
    if(b->scope_check&&(b->scope_uplink!=b->net.fabric.uplink.generation||
       b->scope_check(b->scope_ctx,b->scope_ticket)!=1)){
        nb_fail(b,now);return 0;
    }
    if(b->scan.active&&(uint32_t)(now-b->scan.started)>=FM_ESCAN_TIMEOUT_MS)
        fm_escan_accept(&b->scan,&b->cache,b->scan.epoch,b->scan.sequence,
            b->scan.sync_id,FM_ESCAN_ABORT,NULL,0,now);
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
    return nb_live(b,epoch,now)&&!b->scan.active&&
        (b->scan.epoch!=epoch||sequence>b->scan.sequence)&&
        fm_publish(&b->cache,epoch,sequence,records,count,now);
}
/* Completed public scan snapshots only. No scan commands or radio I/O.
 * Do not publish partial events or select from an in-progress scan. */
static inline int nb_scan_begin(struct nb_backend *b,uint32_t epoch,uint32_t sequence,
    uint16_t sync_id,uint32_t version,uint32_t now)
{
    return nb_live(b,epoch,now)&&
        fm_escan_begin(&b->scan,&b->cache,epoch,sequence,sync_id,version,now);
}
static inline enum fm_escan_result nb_scan_event(struct nb_backend *b,uint32_t epoch,
    uint32_t sequence,uint16_t sync_id,enum fm_escan_event event,
    const uint8_t *data,size_t n,uint32_t now)
{
    if(!nb_live(b,epoch,now))return FM_ESCAN_IGNORED;
    return fm_escan_accept(&b->scan,&b->cache,epoch,sequence,sync_id,event,data,n,now);
}
/* Only transport-tagged firmware scan events for the expected interface.
 * Do not use this adapter for arbitrary LAN frames. */
static inline enum fm_escan_result nb_scan_wire(struct nb_backend *b,uint32_t epoch,
    uint32_t sequence,uint16_t sync,uint8_t ifidx,uint8_t bsscfg,
    const uint8_t *frame,size_t n,uint32_t now)
{
    struct fe_event e;enum fm_escan_event kind;
    const uint8_t *data;size_t size;
    if(!nb_live(b,epoch,now)||!b->scan.active||b->scan.sequence!=sequence||
       b->scan.sync_id!=sync||!fe_decode(frame,n,&e)||e.ifidx!=ifidx||e.bsscfg!=bsscfg||
       !fe_scan(&e,b->scan.version,sync,&kind,&data,&size))return FM_ESCAN_IGNORED;
    return nb_scan_event(b,epoch,sequence,sync,kind,data,size,now);
}
static inline int nb_select(struct nb_backend *b,uint32_t epoch,uint32_t sequence,
    const struct wp_list *profiles,const uint8_t id[16],unsigned row,
    unsigned proof,uint32_t now,uint64_t *ticket)
{
    if(!nb_live(b,epoch,now)||b->scan.active||sequence!=b->cache.sequence)return 0;
    return nf_begin(&b->net.fabric,profiles,id,&b->cache,row,proof,now,ticket);
}
/* Bind a host-managed authentication runtime to the selected uplink.
 * This proves liveness only, not successful authentication or key installation.
 * Firmware-offload users continue to supply independent association evidence. */
static inline int nb_bind_scope(struct nb_backend *b,uint32_t epoch,uint64_t uplink,
    uint64_t scope,nb_scope_check check,void *ctx,uint32_t now)
{
    if(!nb_live(b,epoch,now)||b->scope_check||!scope||!check||
       !ns_matches(&b->net.fabric.uplink,uplink)||
       b->net.fabric.uplink.phase!=NS_ASSOCIATING||check(ctx,scope)!=1)return 0;
    b->scope_check=check;b->scope_ctx=ctx;b->scope_ticket=scope;
    b->scope_uplink=uplink;return 1;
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
/* Link UP is not authentication and never starts DHCP. Only a separately
 * qualified association observation may do so. Matching loss/failure
 * events can retire the current connection, not a replacement session. */
static inline int nb_link_wire(struct nb_backend *b,uint32_t epoch,uint32_t event,
    uint64_t ticket,uint8_t ifidx,uint8_t bsscfg,const uint8_t *frame,size_t n,uint32_t now)
{
    struct fe_event e;
    if(!nb_live(b,epoch,now)||!ns_matches(&b->net.fabric.uplink,ticket)||
       !fe_decode(frame,n,&e)||e.ifidx!=ifidx||e.bsscfg!=bsscfg||
       memcmp(e.peer,b->net.fabric.uplink.target.bssid,6))return 0;
    if(e.kind!=FE_LINK_DOWN&&(e.kind!=FE_JOIN_FAILED||
       b->net.fabric.uplink.phase!=NS_ASSOCIATING))return 0;
    return nb_lost(b,epoch,event,ticket,now);
}
static inline int nb_retire(struct nb_backend *b,uint32_t epoch,uint32_t event,
    uint64_t ticket,int drained,uint32_t now)
{
    if(!nb_live(b,epoch,now)||!ns_matches(&b->net.fabric.uplink,ticket)||
       !nb_event(b,epoch,event,now))return 0;
    int ok=ns_retire(&b->net.fabric.uplink,ticket,drained,now);
    if(b->net.fabric.uplink.phase==NS_FAULT)nb_fail(b,now);
    if(ok){b->scope_check=NULL;b->scope_ctx=NULL;b->scope_ticket=0;b->scope_uplink=0;}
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
