/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_fullmac.h"
static uint8_t buf[FM_SCAN_MAX+2];
static void put32(uint8_t *p,uint32_t v)
{
    for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));
}
static size_t fixture(uint8_t *p,unsigned count,unsigned extra)
{
    size_t at=FM_SCAN_HEADER;
    for(unsigned i=0;i<count;i++){
        unsigned len=FM_BSS_FIXED+extra;
        uint8_t *r=p+at;
        memset(r,0,len);
        put32(r,FM_BSS_VERSION);put32(r+4,len);
        r[8]=2;r[13]=i+1;r[18]=1;r[19]=(uint8_t)('A'+i);
        r[72]=1;r[73]=0x10;r[88]=1;
        r[78]=196;r[79]=255;
        r[116]=FM_BSS_FIXED;
        /* Empty IE list, optional opaque padding permitted by BSS adapter. */
        at+=len;
    }
    put32(p,(uint32_t)at);put32(p+4,FM_BSS_VERSION);put32(p+8,count);
    return at;
}
static void reject(struct nw_cache *c,const uint8_t *p,size_t n)
{
    struct nw_cache old=*c;
    assert(!fm_publish_scan_list(c,7,c->sequence+1,p,n,50));
    assert(!memcmp(c,&old,sizeof old));
}
int main(void)
{
    struct nw_cache c;
    nw_reset(&c,7);
    uint8_t *p=buf+1; /* deliberately unaligned */
    unsigned cases=0;
    for(unsigned count=0;count<=NW_MAX_AP;count++){
        size_t n=fixture(p,count,count%3);
        assert(fm_publish_scan_list(&c,7,c.sequence+1,p,n,1));
        assert(c.count==count);
        for(unsigned i=0;i<count;i++){
            assert(c.ap[i].bssid[5]==i+1&&c.ap[i].mhz==2412);
            assert(c.ap[i].security==NW_UNKNOWN&&!c.ap[i].active);
        }
        cases++;
    }
    size_t n=fixture(p,2,3);
    for(size_t cut=0;cut<n;cut++){
        reject(&c,p,cut);cases++;
        if(cut>=FM_SCAN_HEADER){
            put32(p,(uint32_t)cut);reject(&c,p,cut);cases++;
            put32(p,(uint32_t)n);
        }
    }
    unsigned offsets[]={0,4,8,FM_SCAN_HEADER+4,FM_SCAN_HEADER+FM_BSS_FIXED+3+4};
    uint32_t invalid[]={0,110,33,127,0xffffffffu};
    for(unsigned i=0;i<5;i++){
        n=fixture(p,2,3);put32(p+offsets[i],invalid[i]);reject(&c,p,n);cases++;
    }
    n=fixture(p,2,3);
    p[FM_SCAN_HEADER+FM_BSS_FIXED+3+13]=1;reject(&c,p,n);cases++;
    n=fixture(p,2,3);
    p[FM_SCAN_HEADER+FM_BSS_FIXED+3+88]=2;reject(&c,p,n);cases++;
    n=fixture(p,2,3);
    put32(p,(uint32_t)n+1);reject(&c,p,n+1);cases++;
    n=fixture(p,0,0);
    put32(p,(uint32_t)n+1);reject(&c,p,n+1);cases++;
    n=fixture(p,NW_MAX_AP,FM_BSS_MAX-FM_BSS_FIXED);
    assert(n==FM_SCAN_MAX);
    assert(fm_publish_scan_list(&c,7,c.sequence+1,p,n,8));cases++;
    reject(&c,p,n+1);cases++;
    struct nw_cache old=c;
    assert(!fm_publish_scan_list(&c,8,c.sequence+1,p,n,9));
    assert(!fm_publish_scan_list(&c,7,c.sequence,p,n,9));
    assert(!fm_publish_scan_list(&c,7,0,p,n,9));
    assert(!memcmp(&c,&old,sizeof c));cases+=3;
    n=fixture(p,0,0);
    assert(fm_publish_scan_list(&c,7,c.sequence+1,p,n,10)&&c.count==0);cases++;
    printf("FullMAC completed scan list: %u cases PASS\n",cases);
}
