/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/pci_config.h"
int main(void)
{
    struct exo_pci_ahci s;uint32_t v;
    assert(exo_pci_ahci_init(&s,0,1,0x100000)==-1);
    assert(exo_pci_ahci_init(&s,1,2,0x100001)==-1);
    assert(!exo_pci_ahci_init(&s,1,2,0x100000));
    assert(!exo_pci_read(&s,0,4,&v)&&v==0x00020001);
    assert(!exo_pci_read(&s,9,1,&v)&&v==1);
    assert(!exo_pci_read(&s,10,2,&v)&&v==0x0106);
    assert(exo_pci_mmio_offset(&s,0x100000,4,&v)==-1);
    assert(!exo_pci_write(&s,4,2,0xffff)&&s.command==0x406);
    assert(!exo_pci_mmio_offset(&s,0x100ffc,4,&v)&&v==4092);
    assert(exo_pci_mmio_offset(&s,0x101000,4,&v)==-1);
    assert(!exo_pci_write(&s,0x24,4,UINT32_MAX));
    assert(!exo_pci_read(&s,0x24,4,&v)&&v==0xfffff000);
    assert(exo_pci_mmio_offset(&s,0x100000,4,&v)==-1);
    assert(!exo_pci_write(&s,0x24,4,0x200fff)&&s.bar5==0x200000);
    assert(!exo_pci_mmio_offset(&s,0x200010,4,&v)&&v==16);
    assert(exo_pci_write(&s,0x24,2,0)==-1);
    assert(!exo_pci_write(&s,5,1,0)&&s.command==6);
    assert(!exo_pci_write(&s,4,1,0)&&!s.command);
    assert(exo_pci_read(&s,255,2,&v)==-1);
    assert(!exo_pci_write(&s,0,4,0)&&s.vendor==1);
    puts("PCI type-0 config and BAR sizing PASS");return 0;
}
