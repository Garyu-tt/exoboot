/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/wlan_eapol.h"
int main(void)
{
    static const uint8_t a[6]={2,1,2,3,4,5},b[6]={2,1,2,3,4,6};
    uint8_t data[1500]={2,3},frame[WE_LIMIT],copy[WE_LIMIT];
    unsigned cases=0;
    for(size_t n=4;n<=sizeof data;n++){
        data[2]=(n-4)>>8;data[3]=n-4;
        for(size_t j=4;j<n;j++)data[j]=(uint8_t)j;
        size_t out=0;struct we_view v={0};
        assert(we_encode(frame,sizeof frame,a,b,data,n,&out)&&out==n+14);
        assert(we_decode(frame,out,a,b,&v)&&v.size==n&&!memcmp(v.data,data,n));
        assert(!we_decode(frame,out,b,a,&v));
        assert(!we_decode(frame,out-1,a,b,&v));
        memcpy(copy,frame,sizeof frame);
        assert(!we_encode(frame,out-1,a,b,data,n,&out)&&out==n+14&&!memcmp(frame,copy,sizeof frame));
        memcpy(frame,data,n);
        assert(we_encode(frame,sizeof frame,a,b,frame,n,&out));
        assert(!memcmp(frame,copy,out));cases++;
    }
    size_t n;assert(we_encode(frame,sizeof frame,a,b,data,sizeof data,&n));
    struct we_view v={0};
    for(size_t cut=0;cut<n;cut++){
        assert(!we_decode(frame,cut,a,b,&v)&&!v.data&&!v.size);cases++;
    }
    for(unsigned offset=0;offset<18;offset++)for(unsigned k=0;k<256;k++){
        memcpy(copy,frame,sizeof copy);copy[offset]=k;
        int expected=k==frame[offset]||(offset==14&&k==1);
        assert(we_decode(copy,n,a,b,&v)==expected);cases++;
    }
    assert(!we_encode(frame,sizeof frame,a,a,data,sizeof data,&n));cases++;
    printf("EAPOL Ethernet envelope: %u cases PASS\n",cases);
}
