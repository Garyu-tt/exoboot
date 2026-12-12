/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NETWORK_FABRIC_H
#define EXO_NETWORK_FABRIC_H
#include "dhcp_client.h"
#include "../../nyx/nyx_gui/frontend/widgets/wlan_profiles.h"
enum nf_role { NF_NONE,NF_HORIZON,NF_LINUX,NF_WINDOWS };
struct nf_fabric {
    struct ns_session uplink;
    struct dc_client dhcp;
    struct vnc_device guest;
    enum nf_role role;
    uint64_t guest_uplink;
    uint8_t profile_id[16];
};
/* Immutable profile metadata identifies an explicit selection only.
 * Backend must authenticate protected credentials separately. */
static inline int nf_begin(struct nf_fabric *f,const struct wp_list *profiles,
    const uint8_t id[16],const struct nw_cache *scan,unsigned row,
    unsigned proof,uint32_t now,uint64_t *ticket)
{
    if(!f||!profiles||!id||!scan||nw_view_state(scan,now)!=NW_VIEW_AVAILABLE||
       row>=scan->count)return 0;
    uint8_t canonical[WP_LIMIT];
    if(!wp_encode(profiles,canonical,sizeof canonical))return 0;
    int i=wp_find(profiles,id);
    if(i<0)return 0;
    const struct wp_profile *p=&profiles->item[i];
    const struct nw_ap *a=&scan->ap[row];
    unsigned security=p->security==WP_OPEN?NW_OPEN:p->security==WP_WPA2?NW_WPA2:
        p->security==WP_WPA3?NW_WPA3:NW_UNKNOWN;
    if(p->len!=a->ssid_len||memcmp(p->ssid,a->ssid,32)||security!=a->security)
        return 0;
    if(!ns_begin(&f->uplink,scan,row,now,proof,ticket))return 0;
    f->dhcp=(struct dc_client){0};
    memcpy(f->profile_id,id,16);
    return 1;
}
static inline int nf_dhcp_begin(struct nf_fabric *f,uint64_t ticket,uint32_t xid,
    const uint8_t mac[6],uint32_t now)
{
    if(!f||!ns_matches(&f->uplink,ticket))return 0;
    ns_tick(&f->uplink,now);
    return f->uplink.phase==NS_ADDRESSING&&dc_begin(&f->dhcp,ticket,xid,mac,now);
}
/* Commit a received ACK only after the trusted backend's conflict probe.
 * ACK acquisition is not the same as address ownership. */
static inline int nf_dhcp_commit(struct nf_fabric *f,uint64_t ticket,unsigned proof,uint32_t now)
{
    if(!f||f->dhcp.phase!=DC_BOUND||f->dhcp.generation!=ticket||
       f->uplink.phase!=NS_ADDRESSING)return 0;
    struct ns_lease lease=f->dhcp.lease;
    uint32_t age=now-f->dhcp.bound_at;
    if(age>=lease.duration){ns_disconnect(&f->uplink,ticket,now);return 0;}
    lease.duration-=age;
    return ns_address(&f->uplink,ticket,&lease,proof,now);
}
/* An explicit guest handoff requires the old guest stopped and its
 * queues retired. Never carry queued frames or guest IP across roles.
 * Distinct role MACs supplied by the existing stable identity provider. */
static inline int nf_guest(struct nf_fabric *f,enum nf_role role,
    const uint8_t mac[6],int retired)
{
    if(!f||(unsigned)role>NF_WINDOWS||retired!=1)return 0;
    if(f->guest.generation==UINT32_MAX)return 0;
    struct vnc_device next={0};
    uint32_t generation=f->guest.generation+1;
    if(role!=NF_NONE&&!vnc_init(&next,mac,generation))return 0;
    next.generation=generation;
    f->guest=next;f->role=role;f->guest_uplink=0;return 1;
}
/* Forwarding binding is per physical session and guest generation.
 * Caller must prove queues retired before rebinding to a new uplink. */
static inline int nf_bind_guest(struct nf_fabric *f,uint64_t ticket,
    uint32_t guest_generation,int retired,uint32_t now)
{
    if(!f||f->role==NF_NONE||retired!=1||
       guest_generation!=f->guest.generation||!ns_matches(&f->uplink,ticket))return 0;
    ns_tick(&f->uplink,now);
    if(f->uplink.phase!=NS_ONLINE||f->uplink.mode==NS_ISOLATED)return 0;
    if(f->guest_uplink&&f->guest_uplink!=ticket)return 0;
    f->guest_uplink=ticket;return vnc_link(&f->guest,1);
}
static inline void nf_tick(struct nf_fabric *f,uint32_t now)
{
    if(!f)return;
    ns_tick(&f->uplink,now);
    if(f->guest.generation&&(f->role==NF_NONE||!f->guest_uplink||
       f->guest_uplink!=f->uplink.generation||f->uplink.phase!=NS_ONLINE||
       f->uplink.mode==NS_ISOLATED))vnc_link(&f->guest,0);
}
static inline enum vn_result nf_tx(struct nf_fabric *f,uint32_t generation,
    vn_sink sink,void *ctx,uint32_t now)
{
    if(!f||f->role==NF_NONE)return VN_INVALID;
    nf_tick(f,now);return vnc_tx(&f->guest,generation,sink,ctx);
}
static inline enum vn_result nf_rx(struct nf_fabric *f,uint32_t generation,
    const uint8_t *frame,size_t n,uint32_t now)
{
    if(!f||f->role==NF_NONE)return VN_INVALID;
    nf_tick(f,now);return vnc_rx(&f->guest,generation,frame,n);
}
#endif
