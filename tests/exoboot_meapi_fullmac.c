#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_fullmac.h"
#define SIZE (FM_BSS_FIXED+5)
static void put32(uint8_t *p,uint32_t v)
{
    for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));
}
static void fixture(uint8_t *p,unsigned id)
{
    memset(p,0,SIZE);
    put32(p,FM_BSS_VERSION);put32(p+4,SIZE);
    p[8]=2;p[13]=id;p[18]=4;p[19]='A';p[20]=0xff;p[21]=0;p[22]='B';
    p[52]=1;p[78]=196;p[79]=255; /* -60 dBm */
    p[116]=FM_BSS_FIXED;put32(p+120,5);
    p[128]=0;p[129]=3;p[130]='a';p[131]='b';p[132]='c';
}
int main(void)
{
    uint8_t raw[SIZE],other[SIZE];
    fixture(raw,1);fixture(other,2);
    struct fm_record rows[2]={{raw,SIZE,5180},{other,SIZE,2412}};
    struct nw_ap ap,old;
    assert(fm_decode(rows,&ap));
    assert(ap.signal==80&&ap.ssid[1]==0xff&&ap.ssid[2]==0);
    assert(ap.security==NW_UNKNOWN&&!ap.active&&ap.mhz==5180);
    old=ap;
    for(unsigned cap=0;cap<32;cap++){
        raw[16]=cap;
        assert(fm_decode(rows,&ap));
        assert(ap.security==((cap&19)==1?NW_OPEN:NW_UNKNOWN));
    }
    raw[16]=1;raw[128]=221;
    assert(fm_decode(rows,&ap)&&ap.security==NW_UNKNOWN);
    fixture(raw,1);ap=old;
    for(unsigned i=0;i<SIZE;i++){
        rows[0].size=i;
        assert(!fm_decode(rows,&ap));assert(!memcmp(&ap,&old,sizeof ap));
    }
    rows[0].size=SIZE;
    for(unsigned i=0;i<256;i++){
        raw[18]=i;
        assert(fm_decode(rows,&ap)==(i<=32));
    }
    fixture(raw,1);
    struct nw_cache cache,prior;
    nw_reset(&cache,7);
    assert(fm_publish(&cache,7,1,rows,2,0));
    assert(cache.count==2&&cache.ap[1].mhz==2412);
    prior=cache;
    const unsigned offs[]={0,4,8,52,79,116,120,129};
    const unsigned bad[]={110,0,3,17,0,127,255,4};
    for(unsigned i=0;i<sizeof offs/sizeof offs[0];i++){
        uint8_t prev=other[offs[i]];other[offs[i]]=bad[i];
        assert(!fm_publish(&cache,7,2,rows,2,1));
        assert(!memcmp(&cache,&prior,sizeof cache));
        other[offs[i]]=prev;
    }
    other[13]=1;assert(!fm_publish(&cache,7,2,rows,2,1));
    assert(!memcmp(&cache,&prior,sizeof cache));
    other[13]=2;
    assert(!fm_publish(&cache,8,2,rows,2,1));
    assert(!fm_publish(&cache,7,1,rows,2,1));
    assert(!fm_publish(&cache,7,2,rows,NW_MAX_AP+1,1));
    assert(fm_publish(&cache,7,2,rows,2,1));
    assert(fm_publish(&cache,7,3,NULL,0,2)&&cache.count==0);
    unsigned supported=0;
    for(unsigned spec=0;spec<65536;spec++){
        uint16_t mhz=0xbeef;
        if(fm_d11ac_frequency((uint16_t)spec,&mhz)){
            supported++;
            assert((mhz>=2412&&mhz<=2484)||(mhz>=5180&&mhz<=5825));
        }else assert(mhz==0xbeef);
    }
    assert(supported==105);
    uint16_t mhz;
    assert(fm_d11ac_frequency(0x100e,&mhz)&&mhz==2484);
    assert(fm_d11ac_frequency(0xe02a,&mhz)&&mhz==5180);
    assert(fm_d11ac_frequency(0xe32a,&mhz)&&mhz==5240);
    assert(fm_d11ac_frequency(0x1903,&mhz)&&mhz==2432);
    assert(!fm_d11ac_frequency(0xe42a,&mhz));
    assert(!fm_d11ac_frequency(0x9001,&mhz));
    assert(!fm_d11ac_frequency(0xe02a,NULL));
    raw[72]=42;raw[73]=0xe0;raw[88]=36;
    other[72]=1;other[73]=0x10;other[88]=1;
    rows[0].mhz=0;rows[1].mhz=2412;
    assert(fm_publish_d11ac(&cache,7,4,rows,2,3));
    assert(cache.ap[0].mhz==5180&&cache.ap[1].mhz==2412);
    prior=cache;
    rows[0].mhz=5200;
    assert(!fm_publish_d11ac(&cache,7,5,rows,2,4));
    assert(!memcmp(&cache,&prior,sizeof cache));
    rows[0].mhz=0;other[88]=2;
    assert(!fm_publish_d11ac(&cache,7,5,rows,2,4));
    assert(!memcmp(&cache,&prior,sizeof cache));
    other[88]=1;other[73]=0;
    assert(!fm_publish_d11ac(&cache,7,5,rows,2,4));
    assert(!memcmp(&cache,&prior,sizeof cache));
    other[73]=0x10;
    assert(fm_publish_d11ac(&cache,7,5,rows,2,4));
    puts("D11AC: all 65536 chanspec values, 105 supported, mismatch and atomic cache PASS");
    puts("FullMAC v109: 133 truncations, 256 SSID lengths, malformed IE and atomic WLS1 publish PASS");
    return 0;
}
