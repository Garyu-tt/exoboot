#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_pcie_afi.h"
int main(void)
{
    /* Artificial disjoint resource ranges, NOT Switch addresses. */
    struct ma_range r[MA_WINDOW_COUNT]={{0x10000000,4096},{0x20000000,65536},
        {0x30000000,0x100000},{0x40000000,0x200000}};
    struct ma_plan p,prior;
    assert(ma_plan_build(r,&p));
    assert(p.bar[0].fpci==0xfe100000&&p.bar[0].pages==1);
    assert(p.bar[1].fpci==0xfdfc0000&&p.bar[1].pages==16);
    assert(p.bar[2].fpci==0x00300001&&p.bar[2].pages==256);
    assert(p.bar[3].fpci==0x00400001&&p.bar[3].pages==512);
    for(unsigned i=4;i<6;i++)assert(!p.bar[i].axi_start&&!p.bar[i].pages&&!p.bar[i].fpci);
    prior=p;
    unsigned long count=0;
    for(unsigned b=1;b<256;b++)
      for(unsigned s=0;s<32;s++)
        for(unsigned f=0;f<8;f++)
          for(unsigned h=0;h<16;h++){
            struct ma_cfg_access a;
            assert(ma_config_access(&p,b,s,f,h*256+252,4,&a));
            unsigned linear=(h<<24)|(b<<16)|(s<<11)|(f<<8)|252u;
            assert(a.fpci==0xfe100000+((linear&~4095u)>>8));
            assert(a.axi==r[0].start+(linear&4095u));
            assert(a.page==linear/4096&&a.offset==linear%4096);
            count++;
          }
    assert(count==1044480);
    for(unsigned i=0;i<MA_WINDOW_COUNT;i++){
        struct ma_range saved=r[i];
        r[i].start|=1;assert(!ma_plan_build(r,&p));r[i]=saved;
        r[i].size=0;assert(!ma_plan_build(r,&p));r[i]=saved;
        r[i].size|=1;assert(!ma_plan_build(r,&p));r[i]=saved;
        assert(!memcmp(&p,&prior,sizeof p));
    }
    r[3].start=r[2].start;assert(!ma_plan_build(r,&p));
    r[3].start=0xfffff000;assert(!ma_plan_build(r,&p));
    r[3].size=4096;assert(ma_plan_build(r,&p));
    r[0].size=8192;assert(!ma_plan_build(r,&p));r[0].size=4096;
    r[1].size=0x11000;assert(!ma_plan_build(r,&p));r[1].size=65536;
    assert(!ma_plan_build(NULL,&p)&&!ma_plan_build(r,NULL));
    struct ma_cfg_access a={0},before=a;
    assert(!ma_config_access(&p,0,0,0,0,4,&a));
    assert(!ma_config_access(&p,1,0,0,1,2,&a));
    assert(!ma_config_access(&p,1,0,0,4096,1,&a));
    assert(!memcmp(&a,&before,sizeof a));
    p.bar[0].pages=2;assert(!ma_config_access(&p,1,0,0,0,4,&a));
    p.bar[0].pages=1;p.bar[0].fpci++;
    assert(!ma_config_access(&p,1,0,0,0,4,&a));
    puts("AFI: 1044480 mappings, window alignment/overlap/range and atomic failure PASS");
}
