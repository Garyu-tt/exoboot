/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IPMI_SETTINGS_H
#define EXO_IPMI_SETTINGS_H
#include <stdint.h>
#include <string.h>
/* Non-secret, volatile configuration draft. No account creation,
 * authentication, service activation, storage or network operations. */
enum im_field { IM_NONE, IM_HOSTNAME, IM_USERNAME, IM_PORT, IM_ADDRESS, IM_MASK, IM_GATEWAY, IM_DNS };
struct im_settings {
    char hostname[64],username[33];
    uint16_t port;
    unsigned mdns,static_ipv4;
    uint32_t address,mask,gateway,dns;
};
struct im_edit { enum im_field field; unsigned length; char text[64]; };
static inline int im_alnum(char c)
{return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');}
static inline int im_char(enum im_field f,char c)
{
    if(f==IM_HOSTNAME)return im_alnum(c)||c=='-';
    if(f==IM_USERNAME)return im_alnum(c)||c=='_'||c=='-'||c=='.';
    if(f>=IM_ADDRESS&&f<=IM_DNS)return (c>='0'&&c<='9')||c=='.';
    return f==IM_PORT&&c>='0'&&c<='9';
}
static inline unsigned im_limit(enum im_field f)
{return f==IM_HOSTNAME?63:f==IM_USERNAME?32:f==IM_PORT?5:f>=IM_ADDRESS&&f<=IM_DNS?15:0;}
static inline int im_append(struct im_edit *e,char c)
{
    if(!e||e->length>=im_limit(e->field)||!im_char(e->field,c))return 0;
    e->text[e->length++]=c;e->text[e->length]=0;return 1;
}
static inline void im_backspace(struct im_edit *e)
{if(e&&e->length&&e->length<=63)e->text[--e->length]=0;}
/* Numeric IPv4 in network-order significance, independent of host endian.
 * Strict dotted decimal; no octal, leading zeros, signs or whitespace. */
static inline int im_ipv4(const char *text,unsigned len,uint32_t *out)
{
    if(!text||!out||!len||len>15)return 0;
    unsigned pos=0;uint32_t value=0;
    for(unsigned part=0;part<4;part++){
        unsigned n=0,start=pos;
        while(pos<len&&text[pos]>='0'&&text[pos]<='9'){
            if(pos-start>=3)return 0;
            n=n*10+(unsigned)(text[pos++]-'0');
        }
        if(pos==start||n>255||(pos-start>1&&text[start]=='0'))return 0;
        value=(value<<8)|n;
        if(part<3){if(pos>=len||text[pos++]!='.')return 0;}
        else if(pos!=len)return 0;
    }
    *out=value;return 1;
}
static inline int im_unicast(uint32_t a)
{
    unsigned first=a>>24;
    return first>0&&first<224&&first!=127;
}
static inline int im_mask_valid(uint32_t mask)
{
    uint32_t inv=~mask;
    /* Ordinary LANs /1.. /30. No /31 point-to-point or /32 host routes. */
    return mask&&inv>=3&&!(inv&(inv+1));
}
static inline int im_ipv4_ready(const struct im_settings *d)
{
    if(!d||d->static_ipv4>1)return 0;
    if(!d->static_ipv4)return 1;
    if(!im_mask_valid(d->mask)||!im_unicast(d->address))return 0;
    uint32_t host=d->address&~d->mask;
    if(!host||host==~d->mask)return 0;
    if(d->gateway){
        uint32_t g=d->gateway&~d->mask;
        if(!im_unicast(d->gateway)||d->gateway==d->address||
           (d->gateway&d->mask)!=(d->address&d->mask)||!g||g==~d->mask)return 0;
    }
    return !d->dns||im_unicast(d->dns);
}
static inline int im_commit(struct im_settings *d,const struct im_edit *e)
{
    if(!d||!e||!e->length||e->length>im_limit(e->field)||e->text[e->length])return 0;
    for(unsigned i=0;i<e->length;i++)if(!im_char(e->field,e->text[i]))return 0;
    if(e->field==IM_HOSTNAME){
        if(!im_alnum(e->text[0])||!im_alnum(e->text[e->length-1]))return 0;
        memset(d->hostname,0,sizeof d->hostname);
        for(unsigned i=0;i<e->length;i++){
            char c=e->text[i];d->hostname[i]=(c>='A'&&c<='Z')?c+32:c;
        }
    }else if(e->field==IM_USERNAME){
        if(!im_alnum(e->text[0]))return 0;
        memset(d->username,0,sizeof d->username);
        memcpy(d->username,e->text,e->length);
    }else if(e->field==IM_PORT){
        unsigned n=0;
        for(unsigned i=0;i<e->length;i++)n=n*10+(unsigned)(e->text[i]-'0');
        if(!n||n>65535)return 0;
        d->port=(uint16_t)n;
    }else if(e->field>=IM_ADDRESS&&e->field<=IM_DNS){
        uint32_t value;
        if(!im_ipv4(e->text,e->length,&value))return 0;
        if(e->field==IM_MASK){if(!im_mask_valid(value))return 0;d->mask=value;}
        else if(e->field==IM_ADDRESS){if(!im_unicast(value))return 0;d->address=value;}
        else if(e->field==IM_GATEWAY){if(value&&!im_unicast(value))return 0;d->gateway=value;}
        else {if(value&&!im_unicast(value))return 0;d->dns=value;}
    }else return 0;
    return 1;
}
#endif
