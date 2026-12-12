/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NETWORK_TRANSPORT_H
#define EXO_NETWORK_TRANSPORT_H
#include "network_fabric.h"
#include "dhcp_ethernet.h"
#include "ipv4_probe.h"
/* Offline transport seam: a serialized, trusted Ethernet backend owns
 * frame routing, authentication, conflict checks and hardware retirement.
 * Never call back into this manager. Accepted frames must be copied.
 * Guest endpoint is separately classified by the backend; no packet
 * forwarding implementation or hardware authority is implied. */
enum nt_endpoint { NT_MANAGEMENT,NT_GUEST };
typedef int (*nt_send)(void *,enum nt_endpoint,uint64_t,uint32_t,const uint8_t *,size_t);
struct nt_transport {
    struct nf_fabric fabric;
    struct ap_probe probe;
    nt_send send;
    void *ctx;
    unsigned busy;
};
static inline int nt_init(struct nt_transport *t,nt_send send,void *ctx)
{
    if(!t||!send||t->send)return 0;
    *t=(struct nt_transport){.send=send,.ctx=ctx};return 1;
}
static inline int nt_poll(struct nt_transport *t,uint32_t now)
{
    if(!t||!t->send||t->busy)return 0;
    struct nf_fabric *f=&t->fabric;
    nf_tick(f,now);
    if(f->uplink.phase!=NS_ADDRESSING)return 0;
    dc_tick(&f->dhcp,now);
    if(f->dhcp.phase==DC_FAILED){
        ns_disconnect(&f->uplink,f->uplink.generation,now);nf_tick(f,now);return 0;
    }
    /* Busy sends do not consume a DHCP retry or publish a new state. */
    struct dc_client next=f->dhcp;
    uint8_t frame[DE_PACKET];
    if(!de_request(&next,f->uplink.generation,now,frame))return 0;
    t->busy=1;
    int accepted=t->send(t->ctx,NT_MANAGEMENT,f->uplink.generation,0,frame,sizeof frame);
    t->busy=0;
    if(accepted!=1)return 0;
    f->dhcp=next;return 1;
}
static inline int nt_dhcp_rx(struct nt_transport *t,uint64_t ticket,uint32_t now,
    const uint8_t *frame,size_t n)
{
    if(!t||!t->send||t->busy||!ns_matches(&t->fabric.uplink,ticket))return 0;
    nf_tick(&t->fabric,now);
    if(t->fabric.uplink.phase!=NS_ADDRESSING)return 0;
    return de_receive(&t->fabric.dhcp,ticket,now,frame,n);
}
/* Probe must start after ACK and before assignment. A new generation
 * invalidates any old probe; the trusted backend certifies ingress
 * coverage and the actual forwarding capability independently. */
static inline int nt_probe_poll(struct nt_transport *t,uint64_t ticket,uint32_t now)
{
    if(!t||!t->send||t->busy||!ns_matches(&t->fabric.uplink,ticket))return 0;
    nf_tick(&t->fabric,now);
    struct dc_client *d=&t->fabric.dhcp;
    if(t->fabric.uplink.phase!=NS_ADDRESSING||d->phase!=DC_BOUND||d->generation!=ticket)return 0;
    if(t->probe.ticket!=ticket)t->probe=(struct ap_probe){0};
    if(t->probe.phase==AP_IDLE&&!ap_begin(&t->probe,ticket,d->lease.address,d->mac))return 0;
    struct ap_probe next=t->probe;uint8_t frame[AP_FRAME];
    if(!ap_packet(&next,now,frame))return 0;
    t->busy=1;int accepted=t->send(t->ctx,NT_MANAGEMENT,ticket,0,frame,sizeof frame);t->busy=0;
    if(accepted!=1)return 0;
    t->probe=next;return 1;
}
static inline int nt_probe_rx(struct nt_transport *t,uint64_t ticket,uint32_t now,
    const uint8_t *frame,size_t n)
{
    if(!t||t->busy||!ns_matches(&t->fabric.uplink,ticket))return 0;
    nf_tick(&t->fabric,now);
    if(t->fabric.uplink.phase!=NS_ADDRESSING||
       !ap_receive(&t->probe,ticket,frame,n))return 0;
    ns_disconnect(&t->fabric.uplink,ticket,now);nf_tick(&t->fabric,now);return 1;
}
static inline int nt_commit(struct nt_transport *t,uint64_t ticket,unsigned proof,
    int ingress_complete,uint32_t now)
{
    if(!t||t->busy||!ns_matches(&t->fabric.uplink,ticket)||
       t->probe.ticket!=ticket||t->probe.address!=t->fabric.dhcp.lease.address||
       t->fabric.uplink.phase!=NS_ADDRESSING)return 0;
    nf_tick(&t->fabric,now);
    if(t->fabric.uplink.phase!=NS_ADDRESSING||
       !ap_complete(&t->probe,now,ingress_complete))return 0;
    return nf_dhcp_commit(&t->fabric,ticket,proof|NS_ADDR_CHECKED,now);
}
static inline int nt_link_lost(struct nt_transport *t,uint64_t ticket,uint32_t now)
{
    if(!t||t->busy||!ns_disconnect(&t->fabric.uplink,ticket,now))return 0;
    t->fabric.dhcp=(struct dc_client){0};
    nf_tick(&t->fabric,now);return 1;
}
static inline int nt_guest_sink(void *ctx,const uint8_t *frame,size_t n)
{
    struct nt_transport *t=ctx;
    /* No guest MAC impersonation. Invalid frame stays unconsumed for
     * supervisor handling; do not silently acknowledge it as sent. */
    if(n<VN_MIN_FRAME||memcmp(frame+6,t->fabric.guest.mac,6))return 0;
    return t->send(t->ctx,NT_GUEST,t->fabric.uplink.generation,
        t->fabric.guest.generation,frame,n)==1;
}
static inline enum vn_result nt_tx(struct nt_transport *t,uint32_t generation,uint32_t now)
{
    if(!t||!t->send||t->busy)return VN_INVALID;
    t->busy=1;
    enum vn_result r=nf_tx(&t->fabric,generation,nt_guest_sink,t,now);
    t->busy=0;return r;
}
static inline enum vn_result nt_rx(struct nt_transport *t,uint64_t ticket,
    uint32_t generation,const uint8_t *frame,size_t n,uint32_t now)
{
    if(!t||!t->send||t->busy||!ns_matches(&t->fabric.uplink,ticket)||
       !frame||n<VN_MIN_FRAME||n>VN_MAX_FRAME||
       (!de_broadcast(frame)&&memcmp(frame,t->fabric.guest.mac,6)))return VN_INVALID;
    return nf_rx(&t->fabric,generation,frame,n,now);
}
#endif
