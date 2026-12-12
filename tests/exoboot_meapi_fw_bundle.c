#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_fw_bundle.h"
/* Deterministic test double only; NOT cryptography. */
static unsigned calls;
static int digest(const uint8_t *p,size_t n,uint8_t out[32])
{
    calls++;memset(out,0,32);
    for(size_t i=0;i<n;i++)out[i%32]^=p[i];
    return 1;
}
static int broken(const uint8_t *p,size_t n,uint8_t out[32])
{
    digest(p,n,out);return 0;
}
int main(void)
{
    uint8_t fw[]={1,2,3,4},reg[]={5,6,7};
    uint8_t nv[]={'a','=','1',0,0,0,0,0,2,0,253,255};
    struct fb_blob b[FB_COUNT]={{fw,sizeof fw},{nv,sizeof nv},{reg,sizeof reg}};
    struct fb_manifest m={0};
    m.identity.board[0]=1;m.identity.chip=123;m.identity.chip_rev=2;
    m.identity.pci=(struct mp_endpoint){.vendor=0x14e4,.device=0x1234,
        .subvendor=0x14e4,.subdevice=1,.revision=3,.subclass=0x80,.pcie_cap=64};
    struct fb_identity obs=m.identity;
    for(unsigned i=0;i<FB_COUNT;i++){
        m.pins[i].size=b[i].size;digest(b[i].data,b[i].size,m.pins[i].sha256);
    }
    calls=0;assert(fb_check(&m,&obs,b,digest)&&calls==3);
    for(unsigned i=0;i<FB_BOARD;i++){
        obs.board[i]^=1;calls=0;assert(!fb_check(&m,&obs,b,digest)&&!calls);obs.board[i]^=1;
    }
    obs.chip++;assert(!fb_check(&m,&obs,b,digest));obs.chip--;
    obs.chip_rev++;assert(!fb_check(&m,&obs,b,digest));obs.chip_rev--;
    obs.pci.device++;assert(!fb_check(&m,&obs,b,digest));obs.pci.device--;
    obs.pci.subdevice++;assert(!fb_check(&m,&obs,b,digest));obs.pci.subdevice--;
    obs.pci.revision++;assert(!fb_check(&m,&obs,b,digest));obs.pci.revision--;
    for(unsigned i=0;i<FB_COUNT;i++){
        for(unsigned k=0;k<256;k++){
            m.pins[i].sha256[k/8]^=1u<<(k%8);
            assert(!fb_check(&m,&obs,b,digest));
            m.pins[i].sha256[k/8]^=1u<<(k%8);
        }
        b[i].size--;assert(!fb_check(&m,&obs,b,digest));b[i].size++;
        const uint8_t *p=b[i].data;b[i].data=NULL;
        assert(!fb_check(&m,&obs,b,digest));b[i].data=p;
    }
    fw[0]^=1;assert(!fb_check(&m,&obs,b,digest));fw[0]^=1;
    nv[0]=0;digest(nv,sizeof nv,m.pins[FB_NVRAM].sha256);
    assert(!fb_check(&m,&obs,b,digest));
    nv[0]='a';digest(nv,sizeof nv,m.pins[FB_NVRAM].sha256);
    assert(!fb_check(&m,&obs,b,broken));
    assert(fb_check(&m,&obs,b,digest));
    puts("Firmware bundle: 768 digest bit mismatches, identity, length and NVRAM checks PASS");
}
