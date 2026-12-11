/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_fw_manifest.h"
#include <string.h>
static uint16_t rd16(const uint8_t *p)
{
    return p[0]|((uint16_t)p[1]<<8);
}
static uint32_t rd32(const uint8_t *p)
{
    return rd16(p)|((uint32_t)rd16(p+2)<<16);
}
static int nonzero(const uint8_t *p,size_t n)
{
    unsigned v=0;
    for(size_t i=0;i<n;i++)v|=p[i];
    return v!=0;
}
int fb_manifest_decode(const uint8_t *p,size_t size,const uint8_t pin[32],
                       fb_hash_fn hash,struct fb_manifest *out)
{
    if(!p||size!=FB_MANIFEST_SIZE||!pin||!hash||!out||
       !nonzero(pin,32)||memcmp(p,"FWM1",4)||p[4]!=1||p[5]||p[6]||p[7])return 0;
    /* Layout: 8 header, 16 board, 4 chip, 2 chip rev, 8 PCI IDs,
       5 PCI byte fields, 1 reserved, 3 x 36 pin records.
       Total: 152 bytes. */
    uint8_t digest[32]={0};
    if(hash(p,size,digest)!=1||memcmp(pin,digest,32))return 0;
    struct fb_manifest m={0};
    memcpy(m.identity.board,p+8,16);
    m.identity.chip=rd32(p+24);m.identity.chip_rev=rd16(p+28);
    struct mp_endpoint *e=&m.identity.pci;
    e->vendor=rd16(p+30);e->device=rd16(p+32);
    e->subvendor=rd16(p+34);e->subdevice=rd16(p+36);
    e->revision=p[38];e->subclass=p[39];e->pcie_cap=p[40];e->msi_cap=p[41];e->msix_cap=p[42];
    if(p[43]||!nonzero(m.identity.board,16)||!m.identity.chip||
       !e->vendor||e->vendor==0xffff||e->device==0xffff||
       e->pcie_cap<64||e->pcie_cap>240||(e->pcie_cap&3))return 0;
    static const uint32_t max[FB_COUNT]={FB_FW_MAX,FN_MAX_BYTES,FB_REG_MAX};
    for(unsigned i=0;i<FB_COUNT;i++){
        const uint8_t *q=p+44+i*36;
        m.pins[i].size=rd32(q);memcpy(m.pins[i].sha256,q+4,32);
        if(!m.pins[i].size||m.pins[i].size>max[i]||!nonzero(m.pins[i].sha256,32))return 0;
    }
    *out=m;
    return 1;
}
