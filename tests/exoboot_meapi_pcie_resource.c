#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_pcie_resource.h"
struct fixture { uint32_t r[2][PR_REG_COUNT]; unsigned reads, fail; };
static int read_reg(void *ctx,enum pr_reg reg,uint32_t *value)
{
    struct fixture *f=ctx;
    unsigned n=f->reads++;
    assert(n<2*PR_REG_COUNT);
    assert((unsigned)reg==n%PR_REG_COUNT);
    if(n==f->fail)return 0;
    *value=f->r[n/PR_REG_COUNT][reg];
    return 1;
}
static struct fixture make(unsigned chip,unsigned flags)
{
    struct fixture f={.fail=99};
    for(unsigned i=0;i<2;i++){
        f.r[i][PR_CHIP]=chip;
        f.r[i][PR_POWER]=(flags&1u)?1u<<3:0;
        f.r[i][PR_CLOCK_U]=((flags&2u)?1u<<6:0)|((flags&4u)?1u<<8:0);
        f.r[i][PR_RESET_U]=((flags&8u)?1u<<6:0)|((flags&16u)?1u<<8:0)|
            ((flags&32u)?1u<<10:0);
        f.r[i][PR_RESET_W]=(flags&64u)?1u<<14:0;
        f.r[i][PR_RESET_Y]=(flags&128u)?1u<<13:0;
    }
    return f;
}
int main(void)
{
    struct pr_snapshot out;
    unsigned count=0;
    for(unsigned chip=1;chip<=2;chip++)
        for(unsigned flags=0;flags<256;flags++){
            struct fixture f=make(chip,flags);
            assert(pr_capture(read_reg,&f,&out));
            assert(out.chip==chip&&out.flags==flags&&f.reads==12);
            count++;
        }
    for(unsigned chip=0;chip<16;chip++){
        if(chip==1||chip==2)continue;
        struct fixture f=make(chip,0);
        out=(struct pr_snapshot){99,99};
        assert(!pr_capture(read_reg,&f,&out)&&f.reads==1);
        assert(out.chip==99&&out.flags==99);
    }
    for(unsigned i=0;i<12;i++){
        struct fixture f=make(1,255);f.fail=i;
        assert(!pr_capture(read_reg,&f,&out)&&f.reads==i+1);
        assert(out.chip==99&&out.flags==99);
    }
    for(unsigned a=0;a<256;a++)
        for(unsigned b=0;b<256;b++){
            struct fixture f=make(1,a),g=make(1,b);
            for(unsigned i=0;i<PR_REG_COUNT;i++)f.r[1][i]=g.r[0][i];
            out=(struct pr_snapshot){99,99};
            assert(pr_capture(read_reg,&f,&out)==(a==b));
            if(a!=b)assert(out.chip==99&&out.flags==99);
        }
    struct fixture f=make(1,255);
    f.r[1][PR_CLOCK_U]|=1u<<31; /* Unrelated clock change ignored. */
    assert(pr_capture(read_reg,&f,&out)&&out.flags==255);
    f=make(1,0);f.r[1][PR_CHIP]=2;
    assert(!pr_capture(read_reg,&f,&out)&&out.chip==1&&out.flags==255);
    assert(!pr_capture(0,&f,&out)&&!pr_capture(read_reg,&f,0));
    printf("PCIe CAR/PMC: %u status combinations, 65536 transitions, read failures PASS\n",count);
}
