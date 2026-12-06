/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/pci_cf8.h"
static uint32_t rd(struct exo_pci_cf8 *b,unsigned port,unsigned width)
{uint32_t v=0;assert(!exo_pci_cf8_io(b,port,width,0,&v));return v;}
static void wr(struct exo_pci_cf8 *b,unsigned port,unsigned width,uint32_t v)
{assert(!exo_pci_cf8_io(b,port,width,1,&v));}
int main(void)
{
    struct exo_pci_ahci d;struct exo_pci_cf8 b;
    assert(!exo_pci_ahci_init(&d,0x1234,0x5678,0x100000));
    assert(exo_pci_cf8_init(&b,&d,0,32,0)==-1);
    assert(!exo_pci_cf8_init(&b,&d,0,5,0));
    assert(rd(&b,0xcfc,4)==UINT32_MAX);
    wr(&b,0xcf8,4,0x80002800);
    assert(rd(&b,0xcfc,4)==0x56781234);
    assert(rd(&b,0xcfe,2)==0x5678);
    wr(&b,0xcf8,4,0x80003000);
    assert(rd(&b,0xcfc,4)==UINT32_MAX&&rd(&b,0xcfd,1)==255);
    wr(&b,0xcfc,4,0);assert(d.vendor==0x1234);
    wr(&b,0xcf8,4,0x80002808);assert(rd(&b,0xcfe,2)==0x0106);
    wr(&b,0xcf8,4,0x80002804);wr(&b,0xcfc,2,6);
    assert(d.command==6&&rd(&b,0xcfc,2)==6);
    wr(&b,0xcf8,4,0x80002824);wr(&b,0xcfc,4,UINT32_MAX);
    assert(rd(&b,0xcfc,4)==0xfffff000);
    wr(&b,0xcfc,4,0x200000);assert(d.bar5==0x200000);
    wr(&b,0xcf8,4,0x7f002800);assert(rd(&b,0xcf8,4)==0x2800);
    assert(rd(&b,0xcfc,4)==UINT32_MAX);
    uint32_t v=0;assert(exo_pci_cf8_io(&b,0xcff,2,0,&v)==-1);
    assert(exo_pci_cf8_io(&b,0xcf8,2,0,&v)==-1);
    puts("PCI CF8/CFC configuration path PASS");return 0;
}
