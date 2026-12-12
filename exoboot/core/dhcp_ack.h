/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_DHCP_ACK_H
#define EXO_DHCP_ACK_H
#include "network_session.h"
/* BOOTP/DHCP payload parser. Existing UDP stack must verify framing,
 * checksum, ingress session and selected server. No network transmission. */
static inline uint32_t da_be32(const uint8_t *p)
{return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static inline int da_reply(const uint8_t *b,size_t n,uint32_t xid,const uint8_t mac[6],
    uint32_t server,unsigned type,struct ns_lease *out)
{
    if(!b||!mac||!out||n<241||n>1500||!xid||(type!=2&&type!=5)||(type==5&&!ns_unicast(server))||
       b[0]!=2||b[1]!=1||b[2]!=6||da_be32(b+4)!=xid||
       memcmp(b+28,mac,6)||da_be32(b+236)!=0x63825363u)return 0;
    struct ns_lease l={.address=da_be32(b+16)};
    unsigned seen=0,ended=0;
    for(size_t i=240;i<n;){
        unsigned code=b[i++];
        if(!code)continue;
        if(code==255){
            for(;i<n;i++)if(b[i])return 0;
            ended=1;break;
        }
        if(i==n)return 0;
        unsigned len=b[i++];if(len>n-i)return 0;
        const uint8_t *p=b+i;i+=len;
        unsigned bit=0;
        switch(code){
        case 53:bit=1;if(len!=1||p[0]!=type)return 0;break;
        case 54:bit=2;if(len!=4)return 0;l.server=da_be32(p);break;
        case 1:bit=4;if(len!=4)return 0;l.mask=da_be32(p);break;
        case 3:bit=8;if(len<4||len%4)return 0;l.gateway=da_be32(p);break;
        case 6:bit=16;if(len<4||len%4)return 0;l.dns=da_be32(p);break;
        case 51:{bit=32;if(len!=4)return 0;uint32_t seconds=da_be32(p);
            if(!seconds)return 0;
            l.duration=seconds>NS_MAX_LEASE_MS/1000?NS_MAX_LEASE_MS:seconds*1000;break;}
        case 52:case 121:case 249:return 0; /* No overload or classless routes. */
        default:continue;
        }
        if(seen&bit)return 0;
        seen|=bit;
    }
    if(!ended||(seen&47)!=47||(server&&l.server!=server)||!ns_lease_valid(&l))return 0;
    *out=l;return 1;
}
static inline int da_ack(const uint8_t *b,size_t n,uint32_t xid,const uint8_t mac[6],
    uint32_t server,struct ns_lease *out)
{return da_reply(b,n,xid,mac,server,5,out);}
#endif
