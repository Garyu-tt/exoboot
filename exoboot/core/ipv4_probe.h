/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IPV4_PROBE_H
#define EXO_IPV4_PROBE_H
#include "dhcp_ethernet.h"
/* Bounded ARP conflict probe for a prospective local address.
 * Requires complete ingress observation by the backend. Silence in
 * an incomplete capture is not evidence of a conflict-free address.
 * No announcements, ARP responder, defense, or address assignment. */
#define AP_FRAME 60u
#define AP_INTERVAL 1000u
#define AP_COUNT 3u
enum ap_phase { AP_IDLE,AP_PROBING,AP_CLEAR,AP_CONFLICT };
struct ap_probe {
    enum ap_phase phase;
    uint64_t ticket;
    uint32_t address,last;
    uint8_t mac[6];
    unsigned sent;
};
static inline int ap_begin(struct ap_probe *p,uint64_t ticket,uint32_t addr,const uint8_t mac[6])
{
    if(!p||p->phase!=AP_IDLE||!ticket||!ns_unicast(addr)||!mac||!de_mac(mac))return 0;
    *p=(struct ap_probe){.phase=AP_PROBING,.ticket=ticket,.address=addr};
    memcpy(p->mac,mac,6);return 1;
}
static inline int ap_packet(struct ap_probe *p,uint32_t now,uint8_t frame[AP_FRAME])
{
    if(!p||!frame||p->phase!=AP_PROBING||p->sent>=AP_COUNT||
       (p->sent&&(uint32_t)(now-p->last)<AP_INTERVAL))return 0;
    memset(frame,0,AP_FRAME);memset(frame,255,6);memcpy(frame+6,p->mac,6);
    de_put16(frame+12,0x0806);de_put16(frame+14,1);de_put16(frame+16,0x0800);
    frame[18]=6;frame[19]=4;de_put16(frame+20,1);
    memcpy(frame+22,p->mac,6);dc_put32(frame+38,p->address);
    p->sent++;p->last=now;return 1;
}
static inline int ap_receive(struct ap_probe *p,uint64_t ticket,const uint8_t *f,size_t n)
{
    if(!p||p->phase!=AP_PROBING||ticket!=p->ticket||!f||n<42||n>VN_MAX_FRAME||
       de_u16(f+12)!=0x0806||de_u16(f+14)!=1||de_u16(f+16)!=0x0800||
       f[18]!=6||f[19]!=4||(de_u16(f+20)!=1&&de_u16(f+20)!=2)||
       !de_mac(f+6)||memcmp(f+6,f+22,6)||!memcmp(f+22,p->mac,6))return 0;
    uint32_t sender=da_be32(f+28),target=da_be32(f+38);
    if(sender==p->address||(!sender&&target==p->address&&de_u16(f+20)==1)){
        p->phase=AP_CONFLICT;return 1;
    }
    return 0;
}
static inline int ap_complete(struct ap_probe *p,uint32_t now,int ingress_complete)
{
    if(!p||p->phase!=AP_PROBING||p->sent!=AP_COUNT||
       (uint32_t)(now-p->last)<AP_INTERVAL||ingress_complete!=1)return 0;
    p->phase=AP_CLEAR;return 1;
}
#endif
