/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_profiles.h"
int main(void)
{
    uint8_t b[WP_LIMIT]={0};memcpy(b,"WPF1",4);b[4]=1;
    struct wp_list d={0},old={0};unsigned cases=0;
    for(unsigned count=0;count<=WP_MAX;count++){
        b[5]=count;
        for(unsigned i=0;i<count;i++){
            uint8_t *r=b+WP_HEADER+i*WP_RECORD;
            r[0]=i+1;r[16]=2;r[32]='x';r[64]=1;r[65]=WP_WPA2;r[66]=100;r[67]=1;
        }
        assert(wp_decode(&d,b,WP_HEADER+count*WP_RECORD)&&d.count==count);
        for(unsigned i=0;i<count;i++)assert(d.item[i].id[0]==i+1&&d.item[i].len==1);
        cases++;
    }
    old=d;
    for(unsigned n=0;n<WP_LIMIT;n++){
        assert(!wp_decode(&d,b,n)&&!memcmp(&d,&old,sizeof d));cases++;
    }
    b[5]=1;
    for(unsigned len=0;len<256;len++){
        b[8+64]=len;assert(wp_decode(&d,b,76)==(len>=1&&len<=32));cases++;
    }
    b[8+64]=1;
    for(unsigned sec=0;sec<256;sec++){
        b[8+65]=sec;b[8+16]=sec?2:0;
        assert(wp_decode(&d,b,76)==(sec<=3));cases++;
    }
    b[8+65]=1;b[8+16]=2;b[5]=2;b[8+68]=1;
    assert(!wp_decode(&d,b,144));cases++;
    printf("WLAN public profiles: %u cases PASS\n",cases);
}
