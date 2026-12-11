/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_draft_add.h"
int main(void)
{
    unsigned cases=0;
    for(unsigned len=0;len<=33;len++)for(unsigned count=0;count<=WP_MAX;count++){
        struct wp_list l={0};l.count=count;
        for(unsigned i=0;i<count;i++){
            l.item[i]=(struct wp_profile){.id={'E','X','O','-','R','A','M'},.ssid={'a'},.len=1};
            l.item[i].id[15]=i+1;
        }
        struct wd_draft d={0};assert(wd_begin(&d,&l));
        struct wd_ssid_entry e={.length=len};memset(e.bytes,'z',32);
        struct wd_draft old=d;
        enum wd_add_result r=wd_add_open(&d,&e);
        assert(r==(!len||len>32?WDA_INVALID:count==WP_MAX?WDA_FULL:WDA_OK));
        if(r==WDA_OK){
            assert(d.list.count==count+1&&d.selected==count&&d.list.item[count].id[15]==count+1);
            assert(d.list.item[count].len==len&&!d.list.item[count].automatic);
            assert(!wp_nonzero(d.list.item[count].ref,16)&&wd_state(&d)==WD_DIRTY);
            assert(wd_add_open(&d,&e)==(d.list.count==WP_MAX?WDA_FULL:WDA_DUPLICATE));
        }else assert(!memcmp(&old,&d,sizeof d));
        cases++;
    }
    struct wp_list l={0};struct wd_draft d={0};assert(wd_begin(&d,&l));
    struct wd_ssid_entry e={0};
    for(unsigned i=0;i<32;i++)assert(wd_ssid_key(&e,0));
    assert(!wd_ssid_key(&e,0));wd_ssid_back(&e);assert(e.length==31&&!e.bytes[31]);cases++;
    e.bytes[0]=0;assert(wd_add_open(&d,&e)==WDA_INVALID);cases++;
    e.bytes[0]='x';assert(wd_add_open(&d,&e)==WDA_OK);
    assert(wd_step(&d,WD_RESET)&&wd_state(&d)==WD_CLEAN);cases++;
    printf("WLAN add open draft: %u cases PASS\n",cases);
}
