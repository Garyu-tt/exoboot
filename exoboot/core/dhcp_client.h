/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_DHCP_CLIENT_H
#define EXO_DHCP_CLIENT_H
#include "dhcp_ack.h"
/* Initial DORA exchange. Caller provides unpredictable xid, UDP transport,
 * conflict detection and radio-session isolation. No socket or I/O here.
 * On expiry, reconnect instead of silently reusing stale configuration. */
enum dc_phase { DC_IDLE,DC_DISCOVER,DC_REQUEST,DC_BOUND,DC_FAILED };
struct dc_client {
    enum dc_phase phase;
    uint64_t generation;
    uint32_t xid,started,last_send,bound_at;
    unsigned sent;
    uint8_t mac[6];
    struct ns_lease offer,lease;
};
#define DC_RETRY_MS 1000u
#define DC_MAX_SEND 4u
#define DC_PACKET 300u
static inline void dc_put32(uint8_t *p,uint32_t v)
{p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static inline int dc_begin(struct dc_client *d,uint64_t ticket,uint32_t xid,
    const uint8_t mac[6],uint32_t now)
{
    if(!d||d->phase!=DC_IDLE||!ticket||!xid||!mac||(mac[0]&1))return 0;
    unsigned bits=0;for(unsigned i=0;i<6;i++)bits|=mac[i];if(!bits)return 0;
    *d=(struct dc_client){.phase=DC_DISCOVER,.generation=ticket,.xid=xid,.started=now};
    memcpy(d->mac,mac,6);return 1;
}
static inline void dc_tick(struct dc_client *d,uint32_t now)
{
    if(d&&(d->phase==DC_DISCOVER||d->phase==DC_REQUEST)&&
       ((uint32_t)(now-d->started)>=NS_ADDR_MS||
        (d->sent>=DC_MAX_SEND&&(uint32_t)(now-d->last_send)>=DC_RETRY_MS)))
        d->phase=DC_FAILED;
}
/* Emit exactly one bounded BOOTP payload; retries reuse xid. The transport
 * must send to broadcast during initial acquisition and verify incoming UDP. */
static inline int dc_packet(struct dc_client *d,uint64_t ticket,uint32_t now,
    uint8_t out[DC_PACKET])
{
    if(!d||!out||ticket!=d->generation)return 0;
    dc_tick(d,now);
    if((d->phase!=DC_DISCOVER&&d->phase!=DC_REQUEST)||
       (d->sent&&(uint32_t)(now-d->last_send)<DC_RETRY_MS))return 0;
    uint8_t b[DC_PACKET]={0};
    b[0]=1;b[1]=1;b[2]=6;b[10]=128;
    dc_put32(b+4,d->xid);memcpy(b+28,d->mac,6);dc_put32(b+236,0x63825363u);
    unsigned i=240;b[i++]=53;b[i++]=1;b[i++]=d->phase==DC_DISCOVER?1:3;
    if(d->phase==DC_REQUEST){
        b[i++]=50;b[i++]=4;dc_put32(b+i,d->offer.address);i+=4;
        b[i++]=54;b[i++]=4;dc_put32(b+i,d->offer.server);i+=4;
    }
    b[i++]=55;b[i++]=4;b[i++]=1;b[i++]=3;b[i++]=6;b[i++]=51;b[i]=255;
    memcpy(out,b,sizeof b);d->sent++;d->last_send=now;return 1;
}
static inline int dc_receive(struct dc_client *d,uint64_t ticket,uint32_t now,
    const uint8_t *data,size_t n)
{
    if(!d||ticket!=d->generation)return 0;
    dc_tick(d,now);
    if(!d->sent)return 0;
    struct ns_lease l;
    if(d->phase==DC_DISCOVER&&da_reply(data,n,d->xid,d->mac,0,2,&l)){
        d->offer=l;d->phase=DC_REQUEST;d->sent=0;return 1;
    }
    if(d->phase==DC_REQUEST&&da_ack(data,n,d->xid,d->mac,d->offer.server,&l)&&
       l.address==d->offer.address){
        d->lease=l;d->bound_at=now;d->phase=DC_BOUND;return 1;
    }
    return 0;
}
#endif
