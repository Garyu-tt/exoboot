/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_DRAFT_ADD_H
#define EXO_WLAN_DRAFT_ADD_H
#include "wlan_draft.h"
#include "wlan_keyboard.h"
/* Public SSID only. Provisional IDs are local to this RAM draft;
 * durable ID allocation and credential binding are not qualified. */
struct wd_ssid_entry { uint8_t bytes[32]; unsigned length,page; };
static inline int wd_ssid_key(struct wd_ssid_entry *e,unsigned key)
{
    if(!e||e->length>=32)return 0;
    char c=wk_key(e->page,key);
    if(!c)return 0;
    e->bytes[e->length++]=(uint8_t)c;return 1;
}
static inline void wd_ssid_back(struct wd_ssid_entry *e)
{if(e&&e->length&&e->length<=32)e->bytes[--e->length]=0;}
enum wd_add_result { WDA_OK,WDA_INVALID,WDA_FULL,WDA_DUPLICATE };
static inline enum wd_add_result wd_add_open_bytes(struct wd_draft *d,const uint8_t *ssid,unsigned length)
{
    enum wd_state st=wd_state(d);
    if((st!=WD_CLEAN&&st!=WD_DIRTY)||!ssid||!length||length>32)
        return WDA_INVALID;
    if(d->list.count>=WP_MAX)return WDA_FULL;
    for(unsigned i=0;i<d->list.count;i++){
        const struct wp_profile *p=&d->list.item[i];
        if(p->security==WP_OPEN&&p->len==length&&!memcmp(p->ssid,ssid,length))
            return WDA_DUPLICATE;
    }
    struct wp_profile p={.id={'E','X','O','-','R','A','M'},.security=WP_OPEN,.priority=50};
    /* At most 32 occupied IDs across both snapshots. Never revive
     * a removed committed profile's identity. */
    for(unsigned i=1;i<=2*WP_MAX+1;i++){
        p.id[15]=i;
        if(wp_find(&d->list,p.id)<0&&wp_find(&d->original,p.id)<0){
            p.len=length;memcpy(p.ssid,ssid,length);
            d->selected=d->list.count;d->list.item[d->list.count++]=p;
            return WDA_OK;
        }
    }
    return WDA_INVALID;
}
static inline enum wd_add_result wd_add_open(struct wd_draft *d,const struct wd_ssid_entry *e)
{
    if(!e||!e->length||e->length>32)return WDA_INVALID;
    for(unsigned i=0;i<e->length;i++)if(e->bytes[i]<32||e->bytes[i]>126)return WDA_INVALID;
    return wd_add_open_bytes(d,e->bytes,e->length);
}
#endif
