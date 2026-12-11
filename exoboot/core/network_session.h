/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NETWORK_SESSION_H
#define EXO_NETWORK_SESSION_H
#include <stdint.h>
#include <string.h>
#include "../../bdk/net/meapi_wlan.h"
#include "virtio_net_config.h"
/* Serialized preboot control plane. Inputs are qualified backend observations,
 * not raw radio events. No hardware, secret acquisition, socket or DMA I/O.
 * Never infer authentication from scan data. */
enum ns_phase { NS_IDLE,NS_ASSOCIATING,NS_ADDRESSING,NS_ONLINE,NS_DRAINING,NS_FAULT };
enum ns_mode { NS_ISOLATED,NS_NAT,NS_PROXY,NS_BRIDGE };
enum ns_proof { NS_BACKEND=1,NS_EXCLUSIVE=2,NS_LINK_AUTH=4,NS_ADDR_CHECKED=8,
    NS_FORWARDING=16,NS_PROXY_OK=32,NS_FOUR_ADDR=64 };
#define NS_ASSOC_MS 15000u
#define NS_ADDR_MS 30000u
#define NS_DRAIN_MS 5000u
#define NS_MAX_LEASE_MS 86400000u
struct ns_target { uint8_t ssid[32],bssid[6],length,security; };
struct ns_lease { uint32_t address,mask,gateway,dns,server,duration; };
struct ns_session {
    enum ns_phase phase;
    enum ns_mode mode;
    uint64_t generation;
    uint32_t started,lease_at;
    struct ns_target target;
    struct ns_lease lease;
};
static inline int ns_unicast(uint32_t a)
{
    unsigned first=a>>24;
    return first>0&&first<224&&first!=127&&a!=0xffffffffu;
}
static inline int ns_lease_valid(const struct ns_lease *l)
{
    if(!l||!ns_unicast(l->address)||!ns_unicast(l->gateway)||
       !ns_unicast(l->server)||(l->dns&&!ns_unicast(l->dns))||
       !l->duration||l->duration>NS_MAX_LEASE_MS)return 0;
    uint32_t host=~l->mask;
    return l->mask&&host>=3&&!(host&(host+1u))&&
        (l->address&host)&&(l->address&host)!=host&&
        (l->gateway&host)&&(l->gateway&host)!=host&&
        (l->address&l->mask)==(l->gateway&l->mask)&&l->address!=l->gateway;
}
static inline void ns_down(struct ns_session *s,enum ns_phase phase,uint32_t now)
{
    s->phase=phase;s->mode=NS_ISOLATED;s->started=now;
    s->lease=(struct ns_lease){0};s->lease_at=0;
}
static inline void ns_tick(struct ns_session *s,uint32_t now)
{
    if(!s)return;
    uint32_t age=now-s->started;
    if((s->phase==NS_ASSOCIATING&&age>=NS_ASSOC_MS)||
       (s->phase==NS_ADDRESSING&&age>=NS_ADDR_MS)||
       (s->phase==NS_ONLINE&&(uint32_t)(now-s->lease_at)>=s->lease.duration))
        ns_down(s,NS_DRAINING,now);
    else if(s->phase==NS_DRAINING&&age>=NS_DRAIN_MS)
        ns_down(s,NS_FAULT,now);
}
static inline int ns_begin(struct ns_session *s,const struct nw_cache *c,
    unsigned row,uint32_t now,unsigned proof,uint64_t *ticket)
{
    if(!s||!ticket||s->phase!=NS_IDLE||
       (proof&(NS_BACKEND|NS_EXCLUSIVE))!=(NS_BACKEND|NS_EXCLUSIVE)||
       nw_view_state(c,now)!=NW_VIEW_AVAILABLE||row>=c->count)return 0;
    const struct nw_ap *a=&c->ap[row];
    unsigned mac=0;for(unsigned i=0;i<6;i++)mac|=a->bssid[i];
    if(!mac||(a->bssid[0]&1)||!a->ssid_len||a->ssid_len>32||
       (a->security!=NW_OPEN&&a->security!=NW_WPA2&&a->security!=NW_WPA3))return 0;
    for(unsigned i=a->ssid_len;i<32;i++)if(a->ssid[i])return 0;
    if(s->generation==UINT64_MAX){ns_down(s,NS_FAULT,now);return 0;}
    s->generation++;
    s->target=(struct ns_target){.length=a->ssid_len,.security=a->security};
    memcpy(s->target.ssid,a->ssid,32);memcpy(s->target.bssid,a->bssid,6);
    ns_down(s,NS_ASSOCIATING,now);*ticket=s->generation;return 1;
}
static inline int ns_matches(const struct ns_session *s,uint64_t ticket)
{return s&&ticket&&ticket==s->generation;}
static inline int ns_associated(struct ns_session *s,uint64_t ticket,
    const struct ns_target *actual,unsigned proof,uint32_t now)
{
    if(!ns_matches(s,ticket))return 0;
    ns_tick(s,now);
    if(s->phase!=NS_ASSOCIATING)return 0;
    unsigned required=NS_BACKEND|NS_EXCLUSIVE|NS_LINK_AUTH;
    if(!actual||(proof&required)!=required||
       actual->length!=s->target.length||actual->security!=s->target.security||
       memcmp(actual->ssid,s->target.ssid,32)||memcmp(actual->bssid,s->target.bssid,6)){
        ns_down(s,NS_DRAINING,now);return 0;
    }
    ns_down(s,NS_ADDRESSING,now);return 1;
}
static inline enum ns_mode ns_select_mode(unsigned proof)
{
    if(!(proof&NS_FORWARDING))return NS_ISOLATED;
    return proof&NS_FOUR_ADDR?NS_BRIDGE:proof&NS_PROXY_OK?NS_PROXY:NS_NAT;
}
/* A lease must already have passed DHCP transaction and conflict checks.
 * Renewal cannot silently change topology; reconnect for address changes. */
static inline int ns_address(struct ns_session *s,uint64_t ticket,
    const struct ns_lease *l,unsigned proof,uint32_t now)
{
    if(!ns_matches(s,ticket))return 0;
    ns_tick(s,now);
    if(s->phase!=NS_ADDRESSING&&s->phase!=NS_ONLINE)return 0;
    unsigned required=NS_BACKEND|NS_EXCLUSIVE|NS_LINK_AUTH|NS_ADDR_CHECKED;
    enum ns_mode mode=ns_select_mode(proof);
    if(!ns_lease_valid(l)||(proof&required)!=required||
       (s->phase==NS_ONLINE&&(s->mode!=mode||s->lease.address!=l->address||
        s->lease.mask!=l->mask||s->lease.gateway!=l->gateway||s->lease.server!=l->server))){
        ns_down(s,NS_DRAINING,now);return 0;
    }
    s->lease=*l;s->lease_at=now;s->mode=mode;s->phase=NS_ONLINE;return 1;
}
static inline int ns_disconnect(struct ns_session *s,uint64_t ticket,uint32_t now)
{
    if(!ns_matches(s,ticket)||s->phase<NS_ASSOCIATING||s->phase>NS_ONLINE)return 0;
    ns_down(s,NS_DRAINING,now);return 1;
}
static inline int ns_retire(struct ns_session *s,uint64_t ticket,int drained,uint32_t now)
{
    if(!ns_matches(s,ticket))return 0;
    ns_tick(s,now);
    if(s->phase!=NS_DRAINING)return 0;
    ns_down(s,drained==1?NS_IDLE:NS_FAULT,now);
    memset(&s->target,0,sizeof s->target);return drained==1;
}
/* Link projection only. Backend must quiesce queues, clear old packets,
 * and establish actual guest forwarding before providing NS_FORWARDING.
 * Guest does not receive the management endpoint's IP lease. */
static inline int ns_project(struct ns_session *s,struct vnc_device *d,uint32_t now)
{
    if(!s)return 0;
    ns_tick(s,now);
    return vnc_link(d,s->phase==NS_ONLINE&&s->mode!=NS_ISOLATED);
}
#endif
