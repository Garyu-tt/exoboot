/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_DHCP_ETHERNET_H
#define EXO_DHCP_ETHERNET_H
#include "dhcp_client.h"
/* C port of the direct-LAN envelope subset in meapi_dhcp_bootstrap.py.
 * Ethernet II, IPv4 without options/fragments, UDP, no relay or VLAN. */
#define DE_HEAD 42u
#define DE_PACKET (DE_HEAD+DC_PACKET)
static inline unsigned de_u16(const uint8_t *p){return (unsigned)p[0]<<8|p[1];}
static inline void de_put16(uint8_t *p,unsigned v){p[0]=v>>8;p[1]=v;}
static inline uint32_t de_sum(uint32_t s,const uint8_t *p,size_t n)
{
    while(n>=2){s+=de_u16(p);p+=2;n-=2;}
    if(n)s+=(unsigned)*p<<8;
    return s;
}
static inline unsigned de_finish(uint32_t s)
{
    while(s>>16)s=(s&65535)+(s>>16);
    return (~s)&65535;
}
static inline unsigned de_udp_sum(const uint8_t *ip,const uint8_t *udp,size_t n)
{return de_finish(de_sum(de_sum(17u+(uint32_t)n,ip+12,8),udp,n));}
static inline int de_mac(const uint8_t *m)
{
    unsigned b=0;for(unsigned i=0;i<6;i++)b|=m[i];
    return b&&!(m[0]&1);
}
static inline int de_broadcast(const uint8_t *m)
{
    for(unsigned i=0;i<6;i++)if(m[i]!=255)return 0;
    return 1;
}
static inline void de_wrap(uint8_t *out,const uint8_t *src,const uint8_t *dst,
    uint32_t sip,uint32_t dip,unsigned sport,unsigned dport,const uint8_t payload[DC_PACKET])
{
    memset(out,0,DE_PACKET);
    memcpy(out,dst,6);memcpy(out+6,src,6);de_put16(out+12,0x0800);
    uint8_t *ip=out+14,*udp=ip+20;
    ip[0]=0x45;ip[8]=64;ip[9]=17;de_put16(ip+2,DE_PACKET-14);
    dc_put32(ip+12,sip);dc_put32(ip+16,dip);
    de_put16(ip+10,de_finish(de_sum(0,ip,20)));
    de_put16(udp,sport);de_put16(udp+2,dport);de_put16(udp+4,DC_PACKET+8);
    memcpy(udp+8,payload,DC_PACKET);
    unsigned check=de_udp_sum(ip,udp,DC_PACKET+8);
    de_put16(udp+6,check?check:65535);
}
static inline int de_request(struct dc_client *d,uint64_t ticket,uint32_t now,uint8_t out[DE_PACKET])
{
    uint8_t payload[DC_PACKET],broadcast[6]={255,255,255,255,255,255};
    if(!out||!dc_packet(d,ticket,now,payload))return 0;
    de_wrap(out,d->mac,broadcast,0,UINT32_MAX,68,67,payload);return 1;
}
static inline int de_receive(struct dc_client *d,uint64_t ticket,uint32_t now,
    const uint8_t *frame,size_t n)
{
    if(!d||!frame||n<DE_HEAD+241||n>VN_MAX_FRAME||ticket!=d->generation||
       (!de_broadcast(frame)&&memcmp(frame,d->mac,6))||
       !de_mac(frame+6)||!memcmp(frame+6,d->mac,6)||de_u16(frame+12)!=0x0800)return 0;
    const uint8_t *ip=frame+14,*udp=ip+20,*b=udp+8;
    size_t total=de_u16(ip+2);
    if(ip[0]!=0x45||!ip[8]||ip[9]!=17||(de_u16(ip+6)&0xbfff)||
       de_finish(de_sum(0,ip,20))||total<269||total>n-14)return 0;
    size_t len=de_u16(udp+4);
    if(len!=total-20||de_u16(udp)!=67||de_u16(udp+2)!=68||
       (de_u16(udp+6)&&de_udp_sum(ip,udp,len)))return 0;
    uint32_t source=da_be32(ip+12),destination=da_be32(ip+16);
    if(!ns_unicast(source)||(destination!=UINT32_MAX&&destination!=da_be32(b+16))||
       b[3]||da_be32(b+12)||da_be32(b+24))return 0;
    unsigned type=d->phase==DC_DISCOVER?2:d->phase==DC_REQUEST?5:0;
    struct ns_lease l;
    if(!type||!da_reply(b,len-8,d->xid,d->mac,source,type,&l))return 0;
    return dc_receive(d,ticket,now,b,len-8);
}
#endif
