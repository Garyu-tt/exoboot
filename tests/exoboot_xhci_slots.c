/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/xhci_rings.h"
static void command(unsigned char *p,unsigned type,unsigned slot,uint64_t param)
{
    memset(p,0,16);exo_xr_put32(p,(uint32_t)param);
    exo_xr_put32(p+4,(uint32_t)(param>>32));
    exo_xr_put32(p+12,(slot<<24)|(type<<10)|1);
}
static void expect(struct exo_xr *r,unsigned char *evt,unsigned code,unsigned slot)
{
    unsigned i=r->event_index;
    assert(!exo_xr_step(r));
    assert(exo_xr_le32(evt+16*i+8)==code<<24);
    assert(exo_xr_le32(evt+16*i+12)>>24==slot);
}
int main(void)
{
    unsigned char cmd[16*16]={0},evt[16*16]={0},ctx[128]={0},ep[64]={0};
    struct exo_gmem_region regions[]={
        {0x1000,sizeof cmd,cmd,EXO_GMEM_READ},
        {0x2000,sizeof evt,evt,EXO_GMEM_READ|EXO_GMEM_WRITE},
        {0x3000,sizeof ctx,ctx,EXO_GMEM_READ},
        {0x4000,sizeof ep,ep,EXO_GMEM_READ}};
    struct exo_gmem mem={regions,4};
    struct exo_xhci_registers regs;struct exo_xr r={0};
    assert(!exo_xhci_init(&regs,0x1234,0x5678,0x10000000));
    assert(!exo_xhci_write(&regs,0x58,2));
    assert(!exo_xhci_port_link(&regs,0,1));
    assert(!exo_xhci_write(&regs,0x420,EXO_XHCI_PP|EXO_XHCI_PR));
    assert(!exo_xr_init(&r,&mem,0x1000,16,1,0x2000,16));
    assert(!exo_xr_bind_slots(&r,&regs));
    command(cmd,9,0,0);command(cmd+16,9,0,0);command(cmd+32,9,0,0);
    regions[1].permissions=EXO_GMEM_READ;
    assert(exo_xr_step(&r)==EXO_XR_IO&&!r.command_index&&!r.slots[0].state);
    regions[1].permissions=EXO_GMEM_READ|EXO_GMEM_WRITE;
    expect(&r,evt,1,1);expect(&r,evt,1,2);expect(&r,evt,9,0);
    exo_xr_put32(ctx+4,3);exo_xr_put32(ctx+32,(1u<<27)|(3u<<20));
    exo_xr_put32(ctx+36,1u<<16);exo_xr_put32(ctx+68,(64u<<16)|(4u<<3)|(3u<<1));
    exo_xr_put32(ctx+72,0x4001);exo_xr_put32(ctx+80,8);
    command(cmd+48,11,1,0x2000);expect(&r,evt,17,1);
    command(cmd+64,11,1,0x3000);expect(&r,evt,1,1);
    assert(r.slots[0].state==EXO_XR_SLOT_ADDRESSED&&r.slots[0].port==1&&
           r.slots[0].ep0_dequeue==0x4000&&r.slots[0].ep0_cycle==1);
    command(cmd+80,11,2,0x3000);expect(&r,evt,19,2);
    command(cmd+96,10,1,0);expect(&r,evt,1,1);
    assert(!r.slots[0].state);
    command(cmd+112,11,2,0x3000);expect(&r,evt,1,2);
    command(cmd+128,10,1,0);expect(&r,evt,11,1);
    command(cmd+144,9,0,0);expect(&r,evt,1,1);
    exo_xr_put32(ctx+72,0x2001);
    command(cmd+160,11,1,0x3000);expect(&r,evt,17,1);
    exo_xr_put32(ctx+72,0x4001);exo_xr_put32(ctx+36,2u<<16);
    command(cmd+176,11,1,0x3000);expect(&r,evt,19,1);
    assert(!exo_xhci_port_link(&regs,1,1));
    assert(!exo_xhci_write(&regs,0x430,EXO_XHCI_PP|EXO_XHCI_PR));
    command(cmd+192,11,1,0x3000);expect(&r,evt,1,1);
    assert(r.slots[0].port==2&&r.slots[1].port==1);
    puts("xHCI isolated slot and input context proof: PASS");return 0;
}
