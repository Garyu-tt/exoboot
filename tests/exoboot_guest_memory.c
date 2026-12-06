/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/guest_memory.h"
int main(void)
{
    unsigned char a[8]={0},b[8]={0},out[12],in[12];
    memset(in,0x5a,sizeof in);
    struct exo_gmem_region regs[]={{0x1000,8,a,3},{0x1008,8,b,3}};
    struct exo_gmem m={regs,2};
    assert(exo_gmem_valid(&m));
    assert(!exo_gmem_write(&m,0x1002,in,sizeof in));
    assert(!exo_gmem_read(&m,0x1002,out,sizeof out)&&!memcmp(in,out,sizeof in));
    assert(a[0]==0&&b[6]==0);
    memset(a,0,8);regs[1].permissions=1;
    assert(exo_gmem_write(&m,0x1002,in,sizeof in)==-1&&a[2]==0);
    regs[1].base=0x1009;memset(out,0xa5,sizeof out);
    assert(exo_gmem_read(&m,0x1002,out,sizeof out)==-1&&out[0]==0xa5);
    regs[1].base=0x1007;assert(!exo_gmem_valid(&m));
    regs[1].base=0x1008;
    assert(exo_gmem_read(&m,UINT64_MAX-1,out,3)==-1);
    assert(exo_gmem_read(&m,0x1000,out,0)==-1);
    assert(exo_gmem_read(&m,0x1000,NULL,1)==-1);
    assert(exo_gmem_span(&m,0x1000,1,3)==-1);
    regs[1].base=UINT64_MAX-3;assert(!exo_gmem_valid(&m));
    puts("Guest RAM range and permission checks PASS");return 0;
}
