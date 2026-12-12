/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_RX_REPLAY_H
#define EXO_WLAN_RX_REPLAY_H
#include "../../bdk/net/meapi_msgbuf_replay.h"
#include "wlan_eapol.h"
#include "network_backend.h"
/* Offline immutable replay only. The caller independently binds each
 * capture to the selected uplink and runtime, and owns all callbacks.
 * Never use as evidence of a real hardware receive or installed keys. */
typedef int (*wrx_eapol)(void *,const uint8_t *,size_t);
struct wrx_route {
    struct nb_backend *backend;
    uint32_t epoch,now;
    uint64_t ticket;
    uint8_t local[6];
    wrx_eapol eapol;
    void *ctx;
    int delivered;
};
static inline void wrx_receive(void *ctx,const struct mr_completion *c,
    const uint8_t *data,size_t n)
{
    struct wrx_route *r=ctx;
    r->delivered=0;
    if(c->kind!=MR_RECEIVED||!data||n<14||
       !nb_live(r->backend,r->epoch,r->now))return;
    struct ns_session *s=&r->backend->net.fabric.uplink;
    if(!ns_matches(s,r->ticket))return;
    if(data[12]==0x88&&data[13]==0x8e){
        struct we_view v;
        if(s->phase!=NS_ASSOCIATING||!r->eapol||
           !we_decode(data,n,r->local,s->target.bssid,&v))return;
        r->delivered=r->eapol(r->ctx,v.data,v.size)==1;
        return;
    }
    /* No pre-authentication management delivery; no fallback from
     * malformed EAPOL to the ordinary Ethernet path. */
    if(s->phase!=NS_ADDRESSING)return;
    r->delivered=nb_ingress(r->backend,r->epoch,r->ticket,data,n,r->now);
}
static inline enum mr_result wrx_replay(struct mr_replay *replay,
    uint64_t generation,const uint8_t *item,size_t n,unsigned offset,
    struct wrx_route *route)
{
    if(!route||!route->backend)return MR_BAD;
    route->delivered=0;
    return mr_consume(replay,generation,MR_RX,item,n,offset,wrx_receive,route);
}
#endif
