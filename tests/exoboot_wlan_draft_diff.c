/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_draft_diff.h"
static struct wp_profile profile(unsigned id)
{
    struct wp_profile p={.ssid={'x'},.len=1,.priority=20};
    p.id[0]=id;return p;
}
int main(void)
{
    unsigned cases=0;
    for(unsigned n=0;n<=WP_MAX;n++)
    for(unsigned mask=0;mask<256;mask++){
        struct wp_list l={0};l.count=n;
        for(unsigned i=0;i<n;i++)l.item[i]=profile(i+1);
        struct wd_draft d={0};assert(wd_begin(&d,&l));
        unsigned removed=0,modified=0;
        for(unsigned i=n;i>0;i--){
            if(mask&(1u<<((i-1)%8))){assert(wp_remove(&d.list,l.item[i-1].id));removed++;}
            else {int j=wp_find(&d.list,l.item[i-1].id);assert(j>=0);
                d.list.item[j].priority++;modified++;}
        }
        struct wd_diff r;assert(wd_review(&d,&r));
        assert(r.removed==removed&&r.modified==modified&&!r.added&&r.count==n);
        for(unsigned i=0;i<r.count;i++)
            assert(r.item[i].flags==(r.item[i].after<0?WDC_REMOVED:WDC_PRIORITY));
        cases++;
    }
    struct wp_list l={0};l.count=WP_MAX;
    for(unsigned i=0;i<WP_MAX;i++)l.item[i]=profile(i+1);
    struct wd_draft d={0};assert(wd_begin(&d,&l));
    struct wd_diff r;assert(wd_review(&d,&r)&&!r.count);cases++;
    for(unsigned i=0;i<WP_MAX;i++)d.list.item[i]=profile(i+WP_MAX+1);
    assert(wd_review(&d,&r)&&r.count==2*WP_MAX&&r.added==WP_MAX&&r.removed==WP_MAX);cases++;
    d.list=l;struct wp_profile swap=d.list.item[0];d.list.item[0]=d.list.item[1];d.list.item[1]=swap;
    assert(wd_review(&d,&r)&&r.modified==2&&r.item[0].flags==WDC_ORDER&&r.item[1].flags==WDC_ORDER);cases++;
    d.list=l;d.list.item[0].security=WP_WPA2;d.list.item[0].ref[0]=1;
    d.list.item[0].automatic=1;d.list.item[0].ssid[0]='z';
    assert(wd_review(&d,&r)&&r.count==1&&r.item[0].flags==(WDC_NETWORK|WDC_REFERENCE|WDC_AUTO));cases++;
    struct wd_diff prev=r;d.list.count=WP_MAX+1;
    assert(!wd_review(&d,&r)&&!memcmp(&r,&prev,sizeof r));cases++;
    assert(!wd_review(NULL,&r)&&!wd_review(&d,NULL));cases++;
    printf("WLAN draft review: %u cases PASS\n",cases);
}
