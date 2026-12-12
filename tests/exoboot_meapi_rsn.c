/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_fullmac.h"
static uint8_t b[512];
static void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));}
static void suite(uint8_t *p,unsigned type){p[0]=0;p[1]=15;p[2]=172;p[3]=type;}
static size_t fixture(unsigned akm,unsigned caps)
{
    memset(b,0,sizeof b);
    put32(b,109);b[8]=2;b[13]=1;b[16]=16;b[18]=1;b[19]='A';
    b[72]=1;b[73]=16;b[88]=1;b[78]=196;b[79]=255;b[116]=128;
    uint8_t *p=b+128;p[0]=48;p[1]=20;p[2]=1;
    suite(p+4,4);p[8]=1;suite(p+10,4);p[14]=1;suite(p+16,akm);
    p[20]=caps;p[21]=caps>>8;
    put32(b+4,150);put32(b+120,22);return 150;
}
static void resize(size_t len){put32(b+4,len);put32(b+120,len-128);}
static enum nw_security decode(size_t len)
{
    struct nw_ap a;struct fm_record r={b,len,2412};
    assert(fm_decode(&r,&a)&&!a.active);
    return a.security;
}
int main(void)
{
    unsigned cases=0;
    for(unsigned akm=0;akm<256;akm++)
    for(unsigned caps=0;caps<256;caps++){
        size_t n=fixture(akm,caps);
        enum nw_security expect=NW_UNKNOWN;
        if(!(caps&64)||(caps&128)){
            if(akm==1)expect=NW_ENTERPRISE;
            if(akm==2)expect=NW_WPA2;
            if(akm==8&&(caps&192)==192)expect=NW_WPA3;
        }
        assert(decode(n)==expect);cases++;
    }
    for(unsigned len=0;len<20;len++){
        fixture(8,192);b[129]=len;resize(130+len);
        assert(decode(130+len)==NW_UNKNOWN);cases++;
    }
    size_t n=fixture(2,0);
    b[16]=0;assert(decode(n)==NW_UNKNOWN);cases++;
    n=fixture(2,0);b[135]=2;assert(decode(n)==NW_UNKNOWN);cases++;
    n=fixture(2,0);b[143]=255;assert(decode(n)==NW_UNKNOWN);cases++;
    n=fixture(2,0);b[146]=1;assert(decode(n)==NW_UNKNOWN);cases++;
    n=fixture(2,0);memcpy(b+n,b+128,22);resize(n+22);
    assert(decode(n+22)==NW_UNKNOWN);cases++;
    n=fixture(2,0);uint8_t wpa[]={221,4,0,80,242,1};memcpy(b+n,wpa,6);resize(n+6);
    assert(decode(n+6)==NW_UNKNOWN);cases++;
    n=fixture(2,128);b[129]=24;b[142]=2;
    suite(b+148,8);b[152]=128;b[153]=0;resize(154);
    assert(decode(154)==NW_UNKNOWN);cases++;
    n=fixture(8,192);b[129]=26;b[150]=0;b[151]=0;suite(b+152,6);resize(156);
    assert(decode(156)==NW_WPA3);cases++;
    b[155]=4;assert(decode(156)==NW_UNKNOWN);cases++;
    n=fixture(8,192);b[129]=22;b[150]=1;resize(152);
    assert(decode(152)==NW_UNKNOWN);cases++;
    n=fixture(2,0);b[129]=18;resize(148);
    assert(decode(148)==NW_WPA2);cases++;
    n=fixture(8,192);struct nw_cache c;struct fm_record r={b,n,0};
    nw_reset(&c,1);assert(fm_publish_d11ac(&c,1,1,&r,1,0));
    assert(c.ap[0].security==NW_WPA3);cases++;
    uint8_t e[512]={0};put32(e,n+12);put32(e+4,109);e[8]=7;e[10]=1;
    memcpy(e+12,b,n);struct fm_escan s={0};
    assert(fm_escan_begin(&s,&c,1,2,7,109,0));
    assert(fm_escan_accept(&s,&c,1,2,7,FM_ESCAN_PARTIAL,e,n+12,1)==FM_ESCAN_PENDING);
    assert(fm_escan_accept(&s,&c,1,2,7,FM_ESCAN_SUCCESS,NULL,0,2)==FM_ESCAN_PUBLISHED);
    assert(c.ap[0].security==NW_WPA3&&!c.ap[0].active);cases++;
    printf("RSN classification: %u cases PASS\n",cases);
}
