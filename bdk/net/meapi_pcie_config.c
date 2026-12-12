/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_pcie_config.h"

/* Tegra non-root configuration layout reference:
 * Linux drivers/pci/controller/pci-tegra.c, tegra_pcie_conf_offset.
 * Return relative page/offset only. No AFI programming. */
int mpc_locate(unsigned bus,unsigned slot,unsigned fn,unsigned reg,
               unsigned width,struct mpc_location *out)
{
    if(!out||!bus||bus>255||slot>31||fn>7||
       (width!=1&&width!=2&&width!=4)||reg>=4096||
       (reg&(width-1))||width>4096-reg)return 0;
    uint32_t pos=((uint32_t)(reg>>8)<<24)|((uint32_t)bus<<16)|
        ((uint32_t)slot<<11)|((uint32_t)fn<<8)|(reg&255u);
    *out=(struct mpc_location){pos>>12,(uint16_t)(pos&4095u)};
    return 1;
}
int mpc_read(const struct mpc_page *p,unsigned bus,unsigned slot,
             unsigned fn,unsigned reg,unsigned width,uint32_t *out)
{
    struct mpc_location l;
    if(!out||!p||!p->data||p->size!=MPC_PAGE_SIZE||
       !mpc_locate(bus,slot,fn,reg,width,&l)||l.page!=p->page)return 0;
    uint32_t v=0;
    for(unsigned i=0;i<width;i++)v|=(uint32_t)p->data[l.offset+i]<<(8*i);
    *out=v;
    return 1;
}
enum mp_result mpc_inspect(const struct mpc_page *p,unsigned bus,
              unsigned slot,unsigned fn,struct mp_endpoint *out)
{
    struct mpc_location l;
    if(!p||!p->data||p->size!=MPC_PAGE_SIZE||
       !mpc_locate(bus,slot,fn,0,4,&l)||l.page!=p->page)return MP_BAD_INPUT;
    return mp_inspect(p->data+l.offset,MP_CFG_SIZE,out);
}
