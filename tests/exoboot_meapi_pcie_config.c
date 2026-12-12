#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_pcie_config.h"
int main(void)
{
    struct mpc_location l;
    unsigned long count=0;
    for(unsigned b=1;b<256;b++)
        for(unsigned s=0;s<32;s++)
            for(unsigned f=0;f<8;f++)
                for(unsigned h=0;h<16;h++){
                    assert(mpc_locate(b,s,f,h*256+252,4,&l));
                    assert(l.page==h*4096+b*16+s/2);
                    assert(l.offset==(s%2)*2048+f*256+252);
                    count++;
                }
    assert(count==1044480);
    assert(mpc_locate(1,0,0,0,4,&l)&&l.page==16&&l.offset==0);
    assert(mpc_locate(255,31,7,4092,4,&l)&&l.page==65535&&l.offset==4092);
    uint8_t page[MPC_PAGE_SIZE]={0};
    struct mpc_page p={16,page,sizeof page};
    /* Device 1/function 3 at byte 2816 of captured page. */
    uint8_t *cfg=page+2816;
    cfg[0]=0xe4;cfg[1]=0x14;cfg[2]=0x34;cfg[3]=0x12;
    cfg[6]=16;cfg[11]=2;cfg[52]=64;cfg[64]=16;cfg[66]=2;
    uint32_t v=0;
    assert(mpc_read(&p,1,1,3,0,4,&v)&&v==0x123414e4);
    assert(mpc_read(&p,1,1,3,2,2,&v)&&v==0x1234);
    assert(mpc_read(&p,1,1,3,1,1,&v)&&v==0x14);
    struct mp_endpoint e;
    assert(mpc_inspect(&p,1,1,3,&e)==MP_OK&&e.vendor==0x14e4);
    assert(mpc_inspect(&p,1,1,4,&e)==MP_ABSENT);
    assert(mpc_inspect(&p,1,2,0,&e)==MP_BAD_INPUT);
    cfg[4]=4;assert(mpc_inspect(&p,1,1,3,&e)==MP_DMA_ACTIVE);
    v=0xdeadbeef;
    assert(!mpc_read(&p,1,2,0,0,4,&v)&&v==0xdeadbeef);
    assert(!mpc_read(&p,1,1,3,256,4,&v));
    assert(!mpc_read(&p,0,1,3,0,4,&v));
    assert(!mpc_read(&p,256,1,3,0,4,&v));
    assert(!mpc_read(&p,1,32,3,0,4,&v));
    assert(!mpc_read(&p,1,1,8,0,4,&v));
    assert(!mpc_read(&p,1,1,3,1,2,&v));
    assert(!mpc_read(&p,1,1,3,4096,1,&v));
    assert(!mpc_read(&p,1,1,3,0,3,&v));
    p.size--;assert(!mpc_read(&p,1,1,3,0,4,&v));
    printf("Tegra relative config mapping: %lu combinations, captured reads and PCI validator PASS\n",count);
}
