/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_DRAFT_H
#define EXO_WLAN_DRAFT_H
#include "wlan_profiles.h"
enum wd_action { WD_PREV,WD_NEXT,WD_MINUS,WD_PLUS,WD_AUTO,WD_REMOVE,WD_RESET,WD_ACTIONS };
struct wd_draft { struct wp_list original,list;unsigned selected,armed,active; };
static inline int wd_begin(struct wd_draft *d,const struct wp_list *list)
{
    if(!d||!list||d->active||list->count>WP_MAX)return 0;
    uint8_t check[WP_LIMIT];
    if(!wp_encode(list,check,sizeof check))return 0;
    *d=(struct wd_draft){.original=*list,.list=*list,.active=1};return 1;
}
/* Compare canonical public records, not padding or unused entries. */
enum wd_state { WD_INACTIVE,WD_INVALID,WD_CONFIRM_REMOVE,WD_CLEAN,WD_DIRTY };
static inline enum wd_state wd_state(const struct wd_draft *d)
{
    if(!d||!d->active)return WD_INACTIVE;
    if((d->list.count && d->selected>=d->list.count) ||
       (!d->list.count && (d->selected||d->armed)))return WD_INVALID;
    uint8_t a[WP_LIMIT],b[WP_LIMIT];
    size_t na=wp_encode(&d->original,a,sizeof a),nb=wp_encode(&d->list,b,sizeof b);
    if(!na||!nb)return WD_INVALID;
    if(d->armed)return WD_CONFIRM_REMOVE;
    return na==nb&&!memcmp(a,b,na)?WD_CLEAN:WD_DIRTY;
}
static inline void wd_close(struct wd_draft *d)
{if(d)*d=(struct wd_draft){0};}
static inline int wd_step(struct wd_draft *d,enum wd_action action)
{
    if(!d||!d->active||(unsigned)action>=WD_ACTIONS)return 0;
    if(action==WD_RESET){
        uint8_t check[WP_LIMIT];
        if(!wp_encode(&d->original,check,sizeof check))return 0;
        d->list=d->original;d->selected=d->armed=0;return 1;
    }
    if(d->list.count>WP_MAX)return 0;
    if(!d->list.count||d->selected>=d->list.count)return 0;
    struct wp_profile *p=&d->list.item[d->selected];
    if(action!=WD_REMOVE)d->armed=0;
    switch(action){
    case WD_PREV:if(d->selected)d->selected--;return 1;
    case WD_NEXT:if(d->selected+1<d->list.count)d->selected++;return 1;
    case WD_MINUS:return wp_policy(&d->list,p->id,p->priority?p->priority-1:0,p->automatic);
    case WD_PLUS:return wp_policy(&d->list,p->id,p->priority<100?p->priority+1:100,p->automatic);
    case WD_AUTO:return wp_policy(&d->list,p->id,p->priority,!p->automatic);
    case WD_REMOVE:
        if(!d->armed){d->armed=1;return 1;}
        d->armed=0;
        if(!wp_remove(&d->list,p->id))return 0;
        if(d->selected&&d->selected>=d->list.count)d->selected--;
        return 1;
    default:return 0;
    }
}
#endif
