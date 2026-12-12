/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_fw_bundle.h"
#include <string.h>
static int nonzero(const uint8_t *p,size_t n)
{
    uint8_t any=0;
    for(size_t i=0;i<n;i++)any|=p[i];
    return any!=0;
}
static int same_identity(const struct fb_identity *a,const struct fb_identity *b)
{
    const struct mp_endpoint *x=&a->pci,*y=&b->pci;
    return nonzero(a->board,FB_BOARD)&&!memcmp(a->board,b->board,FB_BOARD)&&
        a->chip&&a->chip==b->chip&&a->chip_rev==b->chip_rev&&
        x->vendor&&x->vendor!=0xffff&&x->device!=0xffff&&
        x->vendor==y->vendor&&x->device==y->device&&
        x->subvendor==y->subvendor&&x->subdevice==y->subdevice&&
        x->revision==y->revision&&x->subclass==y->subclass&&
        x->pcie_cap>=64&&x->pcie_cap<=240&&!(x->pcie_cap&3)&&
        x->pcie_cap==y->pcie_cap&&x->msi_cap==y->msi_cap&&x->msix_cap==y->msix_cap;
}
int fb_check(const struct fb_manifest *m,const struct fb_identity *observed,
             const struct fb_blob blobs[FB_COUNT],fb_hash_fn sha256)
{
    static const size_t limit[FB_COUNT]={FB_FW_MAX,FN_MAX_BYTES,FB_REG_MAX};
    if(!m||!observed||!blobs||!sha256||!same_identity(&m->identity,observed))return 0;
    for(unsigned i=0;i<FB_COUNT;i++){
        if(!blobs[i].data||!blobs[i].size||blobs[i].size>limit[i]||
           blobs[i].size!=m->pins[i].size||!nonzero(m->pins[i].sha256,FB_DIGEST))return 0;
    }
    struct fn_info nv;
    if(!fn_inspect(blobs[FB_NVRAM].data,blobs[FB_NVRAM].size,&nv))return 0;
    for(unsigned i=0;i<FB_COUNT;i++){
        uint8_t digest[FB_DIGEST]={0};
        if(sha256(blobs[i].data,blobs[i].size,digest)!=1||
           memcmp(digest,m->pins[i].sha256,FB_DIGEST))return 0;
    }
    return 1;
}
