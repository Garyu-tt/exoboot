#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_pcie.h"

static void fixture(uint8_t *c)
{
    memset(c,0,MP_CFG_SIZE);
    c[0]=0xe4;c[1]=0x14;c[2]=0x43;c[3]=0x43;
    c[6]=0x10;c[8]=1;c[10]=0x80;c[11]=2;
    c[44]=0xe4;c[45]=0x14;c[46]=1;
    c[52]=64;c[64]=MP_CAP_PCIE;c[65]=128;c[66]=2;
    c[128]=MP_CAP_MSI;
}
int main(void)
{
    uint8_t c[MP_CFG_SIZE];
    struct mp_endpoint e,old;
    fixture(c);
    assert(mp_inspect(c,sizeof c,&e)==MP_OK);
    assert(e.vendor==0x14e4&&e.pcie_cap==64&&e.msi_cap==128);
    old=e;
    for(unsigned n=0;n<MP_CFG_SIZE;n++)
        assert(mp_inspect(c,n,&e)==MP_BAD_INPUT);
    for(unsigned n=0;n<256;n++){
        fixture(c);c[52]=n;
        enum mp_result result=mp_inspect(c,sizeof c,&e);
        assert((n==64)==(result==MP_OK));
        assert(!memcmp(&e,&old,sizeof e));
    }
    fixture(c);c[129]=64;
    assert(mp_inspect(c,sizeof c,&e)==MP_MALFORMED);
    fixture(c);c[128]=MP_CAP_PCIE;
    assert(mp_inspect(c,sizeof c,&e)==MP_MALFORMED);
    fixture(c);c[66]=0x42;
    assert(mp_inspect(c,sizeof c,&e)==MP_MALFORMED);
    fixture(c);c[4]=4;
    assert(mp_inspect(c,sizeof c,&e)==MP_DMA_ACTIVE);
    fixture(c);c[11]=3;
    assert(mp_inspect(c,sizeof c,&e)==MP_NOT_NETWORK);
    fixture(c);c[14]=1;
    assert(mp_inspect(c,sizeof c,&e)==MP_MALFORMED);
    fixture(c);c[6]=0;
    assert(mp_inspect(c,sizeof c,&e)==MP_NOT_PCIE);
    fixture(c);c[0]=c[1]=255;
    assert(mp_inspect(c,sizeof c,&e)==MP_ABSENT);
    fixture(c);c[129]=144;c[144]=MP_CAP_MSIX;
    assert(mp_inspect(c,sizeof c,&e)==MP_OK&&e.msix_cap==144);
    puts("PCIe snapshot: 256 offsets, 256 truncations, capability loops and DMA gate PASS");
    return 0;
}
