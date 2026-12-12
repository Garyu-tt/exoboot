/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_pcie.h"
static unsigned rd16(const uint8_t *p)
{
    return p[0]|((unsigned)p[1]<<8);
}
enum mp_result mp_inspect(const uint8_t *cfg,size_t size,struct mp_endpoint *out)
{
    if(!cfg||!out||size!=MP_CFG_SIZE)return MP_BAD_INPUT;
    struct mp_endpoint e={0};
    e.vendor=rd16(cfg);e.device=rd16(cfg+2);
    if(e.vendor==0xffff||!e.vendor||e.device==0xffff)return MP_ABSENT;
    /* A network endpoint must use a type-zero header. */
    if(cfg[11]!=2)return MP_NOT_NETWORK;
    if((cfg[14]&0x7f)!=0)return MP_MALFORMED;
    if(rd16(cfg+4)&4)return MP_DMA_ACTIVE;
    e.revision=cfg[8];e.subclass=cfg[10];
    e.subvendor=rd16(cfg+44);e.subdevice=rd16(cfg+46);
    if(!(rd16(cfg+6)&0x10))return MP_NOT_PCIE;
    unsigned p=cfg[52];
    uint64_t seen=0;
    while(p){
        if(p<64||p>252||(p&3))return MP_MALFORMED;
        uint64_t bit=UINT64_C(1)<<(p/4);
        if(seen&bit)return MP_MALFORMED;
        seen|=bit;
        unsigned id=cfg[p],next=cfg[p+1];
        if(id==MP_CAP_PCIE){
            if(e.pcie_cap||p>240)return MP_MALFORMED;
            /* Accept only PCIe endpoint or legacy endpoint type. */
            unsigned flags=rd16(cfg+p+2);
            if(!(flags&15)||((flags>>4)&15)>1)return MP_MALFORMED;
            e.pcie_cap=p;
        }else if(id==MP_CAP_MSI){
            if(e.msi_cap||p>246)return MP_MALFORMED;
            e.msi_cap=p;
        }else if(id==MP_CAP_MSIX){
            if(e.msix_cap||p>244)return MP_MALFORMED;
            e.msix_cap=p;
        }
        p=next;
    }
    if(!e.pcie_cap)return MP_NOT_PCIE;
    *out=e;
    return MP_OK;
}
