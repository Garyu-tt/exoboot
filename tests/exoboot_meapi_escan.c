/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_fullmac.h"
#define N (FM_ESCAN_HEADER+FM_BSS_FIXED)
static void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
static void fixture(uint8_t *p,unsigned id)
{
    memset(p,0,N);put32(p,N);put32(p+4,109);p[8]=5;p[10]=1;
    p+=FM_ESCAN_HEADER;put32(p,109);put32(p+4,FM_BSS_FIXED);
    p[8]=2;p[13]=id;p[18]=1;p[19]='A';p[72]=1;p[73]=0x10;p[88]=1;
    p[78]=196;p[79]=255;p[116]=FM_BSS_FIXED;
}
static enum fm_escan_result accept(struct fm_escan *s,struct nw_cache *c,
    enum fm_escan_event e,const uint8_t *p,size_t n,uint32_t now)
{return fm_escan_accept(s,c,7,s->sequence,5,e,p,n,now);}
int main(void)
{
    uint8_t raw[N];struct nw_cache c,old;struct fm_escan s={0};
    unsigned cases=0; nw_reset(&c,7);old=c;
    assert(fm_escan_begin(&s,&c,7,1,5,109,0));
    assert(!fm_escan_begin(&s,&c,7,2,5,109,0));
    for(unsigned i=1;i<=NW_MAX_AP;i++){
        fixture(raw,i);assert(accept(&s,&c,FM_ESCAN_PARTIAL,raw,N,i)==FM_ESCAN_PENDING);
        assert(!memcmp(&c,&old,sizeof c));cases++;
    }
    fixture(raw,1);raw[FM_ESCAN_HEADER+18]=0;raw[FM_ESCAN_HEADER+78]=186;
    assert(accept(&s,&c,FM_ESCAN_PARTIAL,raw,N,40)==FM_ESCAN_PENDING);
    assert(s.count==NW_MAX_AP&&s.ap[0].ssid_len==1&&s.ap[0].signal==60);
    assert(accept(&s,&c,FM_ESCAN_SUCCESS,NULL,0,41)==FM_ESCAN_PUBLISHED);
    assert(c.count==NW_MAX_AP&&c.ap[0].signal==60&&c.sequence==1);
    assert(accept(&s,&c,FM_ESCAN_SUCCESS,NULL,0,42)==FM_ESCAN_IGNORED);cases+=3;
    old=c;
    for(size_t cut=0;cut<N;cut++){
        assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,0));
        fixture(raw,1);
        assert(accept(&s,&c,FM_ESCAN_PARTIAL,raw,cut,1)==FM_ESCAN_FAILED);
        assert(!memcmp(&c,&old,sizeof c)&&!s.active);
        assert(!fm_escan_begin(&s,&c,7,s.sequence,5,109,0));cases++;
    }
    unsigned offsets[]={0,4,8,10,FM_ESCAN_HEADER+4,FM_ESCAN_HEADER+73,FM_ESCAN_HEADER+88};
    for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];i++){
        assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,0));fixture(raw,1);
        raw[offsets[i]]^=offsets[i]==FM_ESCAN_HEADER+88?3:1;
        assert(accept(&s,&c,FM_ESCAN_PARTIAL,raw,N,1)==FM_ESCAN_FAILED);
        assert(!memcmp(&c,&old,sizeof c));cases++;
    }
    assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,0));fixture(raw,1);
    assert(fm_escan_accept(&s,&c,7,s.sequence,6,FM_ESCAN_PARTIAL,raw,N,1)==FM_ESCAN_IGNORED);
    assert(fm_escan_accept(&s,&c,8,s.sequence,5,FM_ESCAN_SUCCESS,NULL,0,1)==FM_ESCAN_IGNORED);
    assert(fm_escan_accept(&s,&c,7,s.sequence-1,5,FM_ESCAN_SUCCESS,NULL,0,1)==FM_ESCAN_IGNORED);
    assert(s.active&&s.count==0&&!memcmp(&c,&old,sizeof c));cases+=3;
    assert(accept(&s,&c,FM_ESCAN_ABORT,NULL,0,2)==FM_ESCAN_FAILED);
    assert(!memcmp(&c,&old,sizeof c));cases++;
    assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,UINT32_MAX-10));
    assert(accept(&s,&c,FM_ESCAN_SUCCESS,NULL,0,20)==FM_ESCAN_PUBLISHED);
    assert(!c.count);cases++;
    old=c;
    for(unsigned i=0;i<3;i++){
        assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,0));
        assert(accept(&s,&c,FM_ESCAN_PARTIAL,raw,N,FM_ESCAN_TIMEOUT_MS+i)==FM_ESCAN_FAILED);
        assert(!memcmp(&c,&old,sizeof c));cases++;
    }
    assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,0));
    for(unsigned i=1;i<=NW_MAX_AP;i++){
        fixture(raw,i);assert(accept(&s,&c,FM_ESCAN_PARTIAL,raw,N,1)==FM_ESCAN_PENDING);
    }
    fixture(raw,33);assert(accept(&s,&c,FM_ESCAN_PARTIAL,raw,N,2)==FM_ESCAN_FAILED);
    assert(!memcmp(&c,&old,sizeof c));cases++;
    assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,0));
    assert(accept(&s,&c,FM_ESCAN_SUCCESS,raw,N,1)==FM_ESCAN_FAILED);cases++;
    /* Native upstream event can carry several BSS records. */
    uint8_t batch[FM_ESCAN_HEADER+NW_MAX_AP*FM_BSS_FIXED];
    for(unsigned count=1;count<=NW_MAX_AP;count++){
        size_t bytes=FM_ESCAN_HEADER+count*FM_BSS_FIXED;
        fixture(raw,1);memcpy(batch,raw,FM_ESCAN_HEADER);
        put32(batch,bytes);batch[10]=count;
        for(unsigned i=0;i<count;i++){
            fixture(raw,i+1);
            memcpy(batch+FM_ESCAN_HEADER+i*FM_BSS_FIXED,raw+FM_ESCAN_HEADER,FM_BSS_FIXED);
        }
        assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,0));
        assert(accept(&s,&c,FM_ESCAN_PARTIAL,batch,bytes,1)==FM_ESCAN_PENDING);
        assert(s.count==count&&!memcmp(&c,&old,sizeof c));
        assert(accept(&s,&c,FM_ESCAN_SUCCESS,NULL,0,2)==FM_ESCAN_PUBLISHED&&c.count==count);
        old=c;cases++;
    }
    /* Every possible truncation of a full batch leaves cache unchanged. */
    for(size_t cut=0;cut<sizeof batch;cut++){
        assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,0));
        assert(accept(&s,&c,FM_ESCAN_PARTIAL,batch,cut,1)==FM_ESCAN_FAILED);
        assert(!memcmp(&c,&old,sizeof c)&&!s.active);cases++;
    }
    for(unsigned k=0;k<NW_MAX_AP;k++){
        assert(fm_escan_begin(&s,&c,7,s.sequence+1,5,109,0));
        size_t at=FM_ESCAN_HEADER+k*FM_BSS_FIXED+4;
        batch[at]=0;
        assert(accept(&s,&c,FM_ESCAN_PARTIAL,batch,sizeof batch,1)==FM_ESCAN_FAILED);
        assert(!memcmp(&c,&old,sizeof c)&&!s.active);
        batch[at]=FM_BSS_FIXED;cases++;
    }
    printf("ESCAN accumulator: %u cases PASS\n",cases);
}
