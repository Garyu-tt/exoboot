#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_wlan.h"
static void header(uint8_t *p,unsigned count,unsigned epoch,unsigned seq)
{
    memset(p,0,NW_HEADER+NW_MAX_AP*NW_RECORD);
    memcpy(p,"WLS1",4);p[4]=1;p[5]=count;p[8]=epoch;p[12]=seq;
}
static void record(uint8_t *p,unsigned i)
{
    p[0]=2;p[5]=i+1;p[6]=4;p[7]=NW_WPA2;p[8]=0x3c;p[9]=0x14;
    p[10]=90;p[12]=0;p[13]=0xff;p[14]=':';p[15]='x';
}
int main(void)
{
    struct nw_cache c,old;
    uint8_t data[NW_HEADER+NW_MAX_AP*NW_RECORD];
    nw_reset(&c,7);
    header(data,NW_MAX_AP,7,1);
    for(unsigned i=0;i<NW_MAX_AP;i++)record(data+NW_HEADER+i*NW_RECORD,i);
    data[NW_HEADER+11]=1;
    assert(nw_publish(&c,data,sizeof data,0xffffff00u));
    assert(nw_count(&c,0x100u)==NW_MAX_AP&&c.ap[0].ssid[1]==0xff&&c.ap[0].mhz==5180);
    assert(nw_count(&c,0xffffff00u+NW_TTL_MS)==0);
    assert(!nw_publish(&c,data,sizeof data,0));
    old=c;
    data[12]=2;
    for(unsigned n=0;n<sizeof data;n++){
        assert(!nw_publish(&c,data,n,0));
        assert(!memcmp(&c,&old,sizeof c));
    }
    unsigned offsets[]={0,4,5,6,8,NW_HEADER,NW_HEADER+6,NW_HEADER+7,NW_HEADER+9,NW_HEADER+10,NW_HEADER+11,NW_HEADER+16};
    unsigned values[]={0,2,33,1,8,3,33,255,0,101,2,1};
    for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];i++){
        uint8_t prev=data[offsets[i]];
        data[offsets[i]]=values[i];
        assert(!nw_publish(&c,data,sizeof data,0));
        assert(!memcmp(&c,&old,sizeof c));
        data[offsets[i]]=prev;
    }
    data[NW_HEADER+NW_RECORD+11]=1;
    assert(!nw_publish(&c,data,sizeof data,0));
    data[NW_HEADER+NW_RECORD+11]=0;
    data[NW_HEADER+NW_RECORD+5]=1;
    assert(!nw_publish(&c,data,sizeof data,0));
    data[NW_HEADER+NW_RECORD+5]=2;
    assert(nw_publish(&c,data,sizeof data,0));
    nw_reset(&c,8);assert(!nw_publish(&c,data,sizeof data,1));
    header(data,0,8,1);
    assert(nw_publish(&c,data,NW_HEADER,1)&&nw_count(&c,1)==0);
    assert(strstr(nw_platform_status(),"not available"));
    puts("Native WLAN: bounded scan, atomic validation, replay, epoch and wrap PASS");
    return 0;
}
