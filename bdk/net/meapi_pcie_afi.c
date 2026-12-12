/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_pcie_afi.h"

/* AFI translation layout adapted from U-Boot pci_tegra.c and Linux
 * pci-tegra.c. Dynamic configuration page selection follows Linux.
 * No register writes; output is descriptive data, not an executable script. */
#define MA_CFG_FPCI 0xfe100000u
#define MA_IO_FPCI  0xfdfc0000u
#define MA_PAGE 4096u
static int valid(struct ma_range r)
{
    return r.size&&!(r.start&(MA_PAGE-1))&&!(r.size&(MA_PAGE-1))&&
        (uint64_t)r.start+r.size<=UINT64_C(0x100000000);
}
static int overlap(struct ma_range a,struct ma_range b)
{
    return (uint64_t)a.start<(uint64_t)b.start+b.size&&
        (uint64_t)b.start<(uint64_t)a.start+a.size;
}
int ma_plan_build(const struct ma_range r[MA_WINDOW_COUNT],struct ma_plan *out)
{
    if(!r||!out||r[MA_CONFIG].size!=MA_PAGE||r[MA_IO].size>0x10000u)return 0;
    struct ma_plan p={0};
    for(unsigned i=0;i<MA_WINDOW_COUNT;i++){
        if(!valid(r[i]))return 0;
        for(unsigned j=0;j<i;j++)if(overlap(r[i],r[j]))return 0;
        p.bar[i].axi_start=r[i].start;
        p.bar[i].pages=r[i].size/MA_PAGE;
        p.bar[i].fpci=i==MA_CONFIG?MA_CFG_FPCI:i==MA_IO?MA_IO_FPCI:
            ((r[i].start>>12)<<4)|1u;
    }
    *out=p;
    return 1;
}
int ma_config_access(const struct ma_plan *p,unsigned bus,unsigned slot,
    unsigned fn,unsigned reg,unsigned width,struct ma_cfg_access *out)
{
    struct mpc_location loc;
    if(!p||!out||p->bar[MA_CONFIG].pages!=1||
       p->bar[MA_CONFIG].fpci!=MA_CFG_FPCI||
       (p->bar[MA_CONFIG].axi_start&(MA_PAGE-1))||
       !mpc_locate(bus,slot,fn,reg,width,&loc))return 0;
    *out=(struct ma_cfg_access){p->bar[MA_CONFIG].axi_start+loc.offset,
        MA_CFG_FPCI+(loc.page<<4),loc.page,loc.offset};
    return 1;
}
