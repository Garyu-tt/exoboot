/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_PROFILES_H
#define EXO_WLAN_PROFILES_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define WP_MAX 16u
#define WP_HEADER 8u
#define WP_RECORD 68u
#define WP_LIMIT (WP_HEADER+WP_RECORD*WP_MAX)
enum wp_security { WP_OPEN, WP_WPA2, WP_WPA3, WP_ENTERPRISE };
struct wp_profile { uint8_t id[16],ref[16],ssid[32],len,security,priority,automatic; };
struct wp_list { unsigned count;struct wp_profile item[WP_MAX]; };
static inline int wp_nonzero(const uint8_t *b,unsigned n)
{unsigned x=0;while(n--)x|=*b++;return x!=0;}
/* WPF1 is untrusted public metadata only. Never use it to authorize
 * credential lookup, automatic association or guest access. */
static inline int wp_decode(struct wp_list *out,const uint8_t *b,size_t n)
{
    if(!out||!b||n<WP_HEADER||memcmp(b,"WPF1",4)||b[4]!=1||
       b[5]>WP_MAX||b[6]||b[7]||n!=WP_HEADER+b[5]*WP_RECORD)return 0;
    struct wp_list d={0};d.count=b[5];
    for(unsigned i=0;i<d.count;i++){
        const uint8_t *r=b+WP_HEADER+i*WP_RECORD;
        struct wp_profile *p=&d.item[i];
        if(!wp_nonzero(r,16)||!r[64]||r[64]>32||r[65]>WP_ENTERPRISE||
           r[66]>100||r[67]>1||((r[65]!=WP_OPEN)!=wp_nonzero(r+16,16)))return 0;
        for(unsigned j=r[64];j<32;j++)if(r[32+j])return 0;
        for(unsigned j=0;j<i;j++)if(!memcmp(d.item[j].id,r,16))return 0;
        memcpy(p->id,r,16);memcpy(p->ref,r+16,16);memcpy(p->ssid,r+32,32);
        p->len=r[64];p->security=r[65];p->priority=r[66];p->automatic=r[67];
    }
    *out=d;return 1;
}
/* Serialize only public metadata. Stage and validate the full list
 * before publishing bytes; no automatic connection or credential changes. */
static inline size_t wp_encode(const struct wp_list *d,uint8_t *out,size_t cap)
{
    if(!d||!out||d->count>WP_MAX)return 0;
    size_t n=WP_HEADER+d->count*WP_RECORD;
    if(cap<n)return 0;
    uint8_t b[WP_LIMIT]={0};
    memcpy(b,"WPF1",4);b[4]=1;b[5]=(uint8_t)d->count;
    for(unsigned i=0;i<d->count;i++){
        const struct wp_profile *p=&d->item[i];
        uint8_t *r=b+WP_HEADER+i*WP_RECORD;
        memcpy(r,p->id,16);memcpy(r+16,p->ref,16);memcpy(r+32,p->ssid,32);
        r[64]=p->len;r[65]=p->security;r[66]=p->priority;r[67]=p->automatic;
    }
    struct wp_list checked;
    if(!wp_decode(&checked,b,n))return 0;
    memcpy(out,b,n);return n;
}
static inline int wp_find(const struct wp_list *d,const uint8_t id[16])
{
    if(!d||!id||d->count>WP_MAX||!wp_nonzero(id,16))return -1;
    for(unsigned i=0;i<d->count;i++)if(!memcmp(d->item[i].id,id,16))return (int)i;
    return -1;
}
/* Draft policy edits are by stable ID, not display name or row index.
 * The automatic flag is only a requested policy, never activation. */
static inline int wp_policy(struct wp_list *d,const uint8_t id[16],
    unsigned priority,unsigned automatic)
{
    int i=wp_find(d,id);
    if(i<0||priority>100||automatic>1)return 0;
    d->item[i].priority=(uint8_t)priority;
    d->item[i].automatic=(uint8_t)automatic;return 1;
}
/* Removes public metadata only; does not erase or revoke a secret. */
static inline int wp_remove(struct wp_list *d,const uint8_t id[16])
{
    int i=wp_find(d,id);
    if(i<0)return 0;
    for(unsigned j=(unsigned)i+1;j<d->count;j++)d->item[j-1]=d->item[j];
    memset(&d->item[--d->count],0,sizeof d->item[0]);return 1;
}
#endif
