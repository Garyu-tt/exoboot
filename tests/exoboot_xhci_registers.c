/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/xhci_registers.h"
int main(void)
{
    struct exo_xhci_registers x={0};
    uint32_t v=0;
    assert(exo_xhci_init(&x,0x1234,0x5678,0x1001)==-1);
    assert(!exo_xhci_init(&x,0x1234,0x5678,0x10000000));
    assert(!exo_xhci_pci_read(&x,8,4,&v)&&v==0x0c033000);
    assert(!exo_xhci_pci_read(&x,0,2,&v)&&v==0x1234);
    assert(!exo_xhci_pci_write(&x,0x10,4,UINT32_MAX));
    assert(!exo_xhci_pci_read(&x,0x10,4,&v)&&v==0xffffc000u);
    assert(exo_xhci_mmio(&x,0x10000000,4,0,&v)==-1);
    assert(!exo_xhci_pci_write(&x,0x10,4,0x10000000));
    assert(!exo_xhci_pci_write(&x,4,2,2));
    assert(!exo_xhci_mmio(&x,0x10000000,4,0,&v)&&v==0x01000020);
    assert(exo_xhci_mmio(&x,0x10004000,4,0,&v)==-1);
    assert(exo_xhci_mmio(&x,0x10000001,4,0,&v)==-1);
    assert(exo_xhci_mmio(&x,0x10000000,2,0,&v)==-1);
    assert(exo_xhci_write(&x,0x20,1)==-1);
    assert(!exo_xhci_read(&x,0x24,&v)&&v==1);
    assert(exo_xhci_write(&x,0x1000,0)==-1);
    assert(exo_xhci_port_link(&x,2,1)==-1);
    assert(!exo_xhci_port_link(&x,0,1));
    assert(!exo_xhci_read(&x,0x420,&v)&&
        v==(EXO_XHCI_PP|EXO_XHCI_CCS|EXO_XHCI_SPEED_HIGH|EXO_XHCI_CSC));
    assert(!exo_xhci_read(&x,0x430,&v)&&v==EXO_XHCI_PP);
    assert(!exo_xhci_write(&x,0x420,EXO_XHCI_PP|EXO_XHCI_CSC));
    assert(!exo_xhci_port_link(&x,0,1));
    assert(!exo_xhci_read(&x,0x420,&v)&&!(v&EXO_XHCI_CSC));
    assert(!exo_xhci_write(&x,0x420,EXO_XHCI_PP|EXO_XHCI_PR));
    assert(!exo_xhci_read(&x,0x420,&v)&&(v&EXO_XHCI_PED)&&(v&EXO_XHCI_PRC));
    assert(!exo_xhci_write(&x,0x420,EXO_XHCI_PP|EXO_XHCI_PRC));
    assert(!exo_xhci_read(&x,0x420,&v)&&!(v&EXO_XHCI_PRC));
    assert(!exo_xhci_port_link(&x,1,1));
    assert(!exo_xhci_write(&x,0x58,2));
    assert(exo_xhci_write(&x,0x58,3)==-1);
    assert(!exo_xhci_write(&x,0x20,2));
    assert(!exo_xhci_read(&x,0x58,&v)&&!v);
    for(unsigned i=0;i<2;++i){
        unsigned off=0x420+i*16;
        assert(!exo_xhci_read(&x,off,&v)&&(v&EXO_XHCI_CCS)&&!(v&EXO_XHCI_PED));
        assert(!exo_xhci_port_link(&x,i,0));
        assert(!exo_xhci_read(&x,off,&v)&&!(v&EXO_XHCI_CCS)&&(v&EXO_XHCI_CSC));
        assert(exo_xhci_write(&x,off,EXO_XHCI_PP|EXO_XHCI_PR)==-1);
        assert(!exo_xhci_write(&x,off,0));
        assert(exo_xhci_port_link(&x,i,1)==-1);
        assert(!exo_xhci_write(&x,off,EXO_XHCI_PP));
        assert(!exo_xhci_port_link(&x,i,1));
    }
    puts("xHCI isolated PCI/MMIO register model: PASS");
    return 0;
}
