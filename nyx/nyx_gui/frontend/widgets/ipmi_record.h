/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IPMI_RECORD_H
#define EXO_IPMI_RECORD_H
#include "ipmi_settings.h"
#define IM_RECORD_SIZE 128u
static inline uint32_t im_get32(const uint8_t *b)
{return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static inline void im_put32(uint8_t *b,uint32_t v)
{for(unsigned i=0;i<4;i++)b[i]=(uint8_t)(v>>(8*i));}
static inline uint32_t im_crc(const uint8_t *b,unsigned n)
{
    uint32_t crc=UINT32_MAX;
    for(unsigned i=0;i<n;i++){
        crc^=b[i];
        for(unsigned j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}
static inline int im_name_valid(const char *s,unsigned size,enum im_field f)
{
    unsigned n=0;
    while(n<size&&s[n]){
        if(!im_char(f,s[n])||(f==IM_HOSTNAME&&s[n]>='A'&&s[n]<='Z'))return 0;
        n++;
    }
    if(n==size||(!n&&f==IM_HOSTNAME))return 0;
    if(n&&(!im_alnum(s[0])||(f==IM_HOSTNAME&&!im_alnum(s[n-1]))))return 0;
    for(unsigned i=n;i<size;i++)if(s[i])return 0;
    return 1;
}
static inline int im_record_valid(const struct im_settings *d)
{
    return d&&d->port&&d->mdns<=1&&d->static_ipv4<=1&&
        im_name_valid(d->hostname,sizeof d->hostname,IM_HOSTNAME)&&
        im_name_valid(d->username,sizeof d->username,IM_USERNAME)&&
        (!d->address||im_unicast(d->address))&&(!d->mask||im_mask_valid(d->mask))&&
        (!d->gateway||im_unicast(d->gateway))&&(!d->dns||im_unicast(d->dns))&&im_ipv4_ready(d);
}
static inline int im_encode(const struct im_settings *d,uint8_t out[IM_RECORD_SIZE])
{
    if(!out||!im_record_valid(d))return 0;
    uint8_t b[IM_RECORD_SIZE]={0};
    memcpy(b,"IMP1",4);b[4]=1;b[5]=(uint8_t)(d->mdns|(d->static_ipv4<<1));
    b[6]=(uint8_t)d->port;b[7]=(uint8_t)(d->port>>8);
    im_put32(b+8,d->address);im_put32(b+12,d->mask);
    im_put32(b+16,d->gateway);im_put32(b+20,d->dns);
    memcpy(b+24,d->hostname,64);memcpy(b+88,d->username,33);
    im_put32(b+124,im_crc(b,124));memcpy(out,b,sizeof b);return 1;
}
static inline int im_decode(struct im_settings *out,const uint8_t *b,unsigned n)
{
    if(!out||!b||n!=IM_RECORD_SIZE||memcmp(b,"IMP1",4)||b[4]!=1||
       (b[5]&~3u)||b[121]||b[122]||b[123]||im_crc(b,124)!=im_get32(b+124))return 0;
    struct im_settings d={0};
    d.mdns=b[5]&1;d.static_ipv4=(b[5]>>1)&1;
    d.port=(uint16_t)(b[6]|(uint16_t)b[7]<<8);
    d.address=im_get32(b+8);d.mask=im_get32(b+12);
    d.gateway=im_get32(b+16);d.dns=im_get32(b+20);
    memcpy(d.hostname,b+24,64);memcpy(d.username,b+88,33);
    if(!im_record_valid(&d))return 0;
    *out=d;return 1;
}
#endif
