/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/meapi_mux.h"
#include <assert.h>
#include <stdio.h>
static struct meapi_mux mux;
static uint8_t frame[MEAPI_MUX_FRAME],data[MEAPI_MUX_PAYLOAD];
static struct meapi_packet p;
static unsigned checks;
#define CHECK(x) do{assert(x);++checks;}while(0)
static enum meapi_mux_result put(unsigned ch,uint32_t seq,uint32_t gen,size_t n){
    memset(data,(int)(ch+seq),sizeof data);
    size_t k=meapi_mux_encode(frame,sizeof frame,gen,ch,seq,data,n);
    CHECK(k==MEAPI_MUX_HEADER+n);
    return meapi_mux_ingest(&mux,frame,k);
}
int main(void){
    CHECK(!meapi_mux_init(&mux,0));
    for(uint32_t gen=1;gen<=1000;gen++){
        CHECK(meapi_mux_init(&mux,gen));
        CHECK(meapi_mux_next(&mux,&p)==MUX_EMPTY);
        for(unsigned ch=1;ch<MEAPI_CHANNELS;ch++){
            for(unsigned s=1;s<=MEAPI_MUX_DEPTH;s++)
                CHECK(put(ch,s,gen,512)==MUX_OK);
            CHECK(put(ch,5,gen,512)==MUX_FULL);
        }
        CHECK(put(0,1,gen,32)==MUX_OK);
        CHECK(put(0,2,gen,32)==MUX_OK);
        CHECK(put(0,3,gen,32)==MUX_OK);
        CHECK(put(0,3,gen,32)==MUX_SEQUENCE);
        CHECK(meapi_mux_next(&mux,&p)==MUX_OK&&p.channel==0&&p.sequence==1);
        CHECK(meapi_mux_next(&mux,&p)==MUX_OK&&p.channel==0&&p.sequence==2);
        CHECK(meapi_mux_next(&mux,&p)==MUX_OK&&p.channel==1&&p.sequence==1);
        CHECK(put(1,5,gen,512)==MUX_OK);
        CHECK(meapi_mux_next(&mux,&p)==MUX_OK&&p.channel==0&&p.sequence==3);
        CHECK(meapi_mux_next(&mux,&p)==MUX_OK&&p.channel==2&&p.sequence==1);
        CHECK(meapi_mux_next(&mux,&p)==MUX_OK&&p.channel==3&&p.sequence==1);
        unsigned expected[]={0,2,2,2};
        for(unsigned i=0;i<10;i++){
            CHECK(meapi_mux_next(&mux,&p)==MUX_OK&&p.channel>0);
            CHECK(p.sequence==expected[p.channel]++);
            CHECK(p.length==512&&p.payload[0]==(uint8_t)(p.channel+p.sequence));
        }
        CHECK(meapi_mux_next(&mux,&p)==MUX_EMPTY);
        CHECK(put(0,4,gen+1,32)==MUX_STALE);
        CHECK(put(0,4,gen,32)==MUX_OK);
        CHECK(meapi_mux_next(&mux,&p)==MUX_OK&&p.sequence==4);
        size_t k=meapi_mux_encode(frame,sizeof frame,gen,0,5,data,32);
        for(size_t i=0;i<k;i++){
            frame[i]^=1;CHECK(meapi_mux_ingest(&mux,frame,k)==MUX_INVALID);frame[i]^=1;
        }
        for(size_t i=0;i<k;i++)CHECK(meapi_mux_ingest(&mux,frame,i)==MUX_INVALID);
        CHECK(meapi_mux_ingest(&mux,frame,k)==MUX_OK);
        CHECK(meapi_mux_next(&mux,&p)==MUX_OK&&p.sequence==5);
    }
    CHECK(!meapi_mux_encode(frame,sizeof frame,1,4,1,data,32));
    CHECK(!meapi_mux_encode(frame,sizeof frame,1,0,UINT32_MAX,data,32));
    CHECK(!meapi_mux_encode(frame,sizeof frame,1,0,1,data,513));
    CHECK(!meapi_mux_encode(frame,23,1,0,1,data,32));
    printf("MEAPI channel broker: %u checks PASS; state=%zu bytes\n",checks,sizeof mux);
}
