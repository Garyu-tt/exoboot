/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_DRAFT_DIFF_H
#define EXO_WLAN_DRAFT_DIFF_H
#include "wlan_draft.h"
enum wd_change { WDC_ADDED=1,WDC_REMOVED=2,WDC_PRIORITY=4,WDC_AUTO=8,
    WDC_NETWORK=16,WDC_REFERENCE=32,WDC_ORDER=64 };
struct wd_delta { int before,after;unsigned flags; };
struct wd_diff { unsigned count,added,removed,modified;struct wd_delta item[2*WP_MAX]; };
/* Compare stable IDs. Report relative ordering of retained entries,
 * not index shifts caused solely by insertion or removal. No secrets. */
static inline int wd_review(const struct wd_draft *d,struct wd_diff *out)
{
    if(!out)return 0;
    enum wd_state state=wd_state(d);
    if(state!=WD_CLEAN&&state!=WD_DIRTY&&state!=WD_CONFIRM_REMOVE)return 0;
    struct wd_diff r={0};
    const struct wp_list *a=&d->original,*b=&d->list;
    for(unsigned i=0;i<a->count;i++){
        const struct wp_profile *p=&a->item[i];
        int j=wp_find(b,p->id);
        if(j<0){
            r.item[r.count++]=(struct wd_delta){(int)i,-1,WDC_REMOVED};
            r.removed++;continue;
        }
        const struct wp_profile *q=&b->item[j];
        unsigned f=0;
        if(p->priority!=q->priority)f|=WDC_PRIORITY;
        if(p->automatic!=q->automatic)f|=WDC_AUTO;
        if(p->security!=q->security||p->len!=q->len||memcmp(p->ssid,q->ssid,32))f|=WDC_NETWORK;
        if(memcmp(p->ref,q->ref,16))f|=WDC_REFERENCE;
        for(unsigned k=0;k<a->count;k++){
            int l=wp_find(b,a->item[k].id);
            if(k!=i&&l>=0&&((k<i)!=(l<j)))f|=WDC_ORDER;
        }
        if(f){r.item[r.count++]=(struct wd_delta){(int)i,j,f};r.modified++;}
    }
    for(unsigned j=0;j<b->count;j++)if(wp_find(a,b->item[j].id)<0){
        r.item[r.count++]=(struct wd_delta){-1,(int)j,WDC_ADDED};r.added++;
    }
    *out=r;return 1;
}
#endif
