/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_draft.h"
int main(void)
{
    unsigned cases=0;
    for(unsigned count=0;count<=WP_MAX;count++){
        struct wp_list l={0};l.count=count;
        for(unsigned i=0;i<count;i++){
            l.item[i]=(struct wp_profile){.ssid={'x'},.len=1,.priority=50};
            l.item[i].id[0]=i+1;
        }
        for(unsigned selected=0;selected<(count?count:1);selected++){
            struct wd_draft d={0};assert(wd_begin(&d,&l));assert(wd_state(&d)==WD_CLEAN);
            for(unsigned i=0;i<selected;i++)assert(wd_step(&d,WD_NEXT));
            assert(wd_state(&d)==WD_CLEAN);
            if(count){
                assert(wd_step(&d,WD_REMOVE)&&d.armed&&d.list.count==count);
                assert(wd_state(&d)==WD_CONFIRM_REMOVE);
                assert(wd_step(&d,WD_PLUS)&&!d.armed&&d.list.item[selected].priority==51);
                assert(wd_step(&d,WD_AUTO)&&d.list.item[selected].automatic);
                assert(wd_state(&d)==WD_DIRTY);
                assert(wd_step(&d,WD_REMOVE)&&wd_step(&d,WD_REMOVE)&&d.list.count==count-1);
                for(unsigned j=0;j<d.list.count;j++)assert(d.list.item[j].id[0]==j+1+(j>=selected));
            }else assert(!wd_step(&d,WD_REMOVE));
            assert(wd_step(&d,WD_RESET)&&!memcmp(&d.list,&l,sizeof l));
            assert(wd_state(&d)==WD_CLEAN);
            d.selected=WP_MAX;assert(wd_state(&d)==WD_INVALID);
            wd_close(&d);assert(!d.active&&!wd_step(&d,WD_NEXT)&&wd_state(&d)==WD_INACTIVE);cases++;
        }
    }
    struct wp_list l={0};struct wd_draft d={0};
    assert(wd_begin(&d,&l));
    d.list.item[WP_MAX-1].priority=255;
    assert(wd_state(&d)==WD_CLEAN);cases++;
    d.list.count=WP_MAX+1;assert(wd_state(&d)==WD_INVALID);cases++;
    assert(wd_step(&d,WD_RESET)&&wd_state(&d)==WD_CLEAN);cases++;
    d.original.count=WP_MAX+1;
    assert(!wd_step(&d,WD_RESET)&&wd_state(&d)==WD_INVALID);cases++;
    assert(!wd_step(&d,(enum wd_action)-1));cases++;
    assert(wd_state(NULL)==WD_INACTIVE);cases++;
    printf("WLAN draft: %u cases PASS\n",cases);
}
