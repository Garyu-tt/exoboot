/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/xhci_rings.h"
int main(void)
{
    unsigned char cmd[32*16]={0},evt[16*16]={0};
    struct exo_gmem_region regions[]={
        {0x1000,sizeof cmd,cmd,EXO_GMEM_READ},
        {0x2000,sizeof evt,evt,EXO_GMEM_READ|EXO_GMEM_WRITE}};
    struct exo_gmem mem={regions,2};struct exo_xr r={0};
    assert(exo_xr_init(&r,&mem,0x1001,32,1,0x2000,16)==EXO_XR_INVALID);
    assert(exo_xr_init(&r,&mem,0x1000,33,1,0x2000,16)==EXO_XR_INVALID);
    assert(exo_xr_init(&r,&mem,0x1000,32,1,0x2000,15)==EXO_XR_INVALID);
    assert(exo_xr_init(&r,&mem,0x2000,16,1,0x2000,16)==EXO_XR_INVALID);
    assert(!exo_xr_init(&r,&mem,0x1000,32,1,0x2000,16));
    assert(exo_xr_step(&r)==EXO_XR_EMPTY&&!r.pending);
    for(unsigned i=0;i<32;++i)exo_xr_put32(cmd+i*16+12,(23u<<10)|1u);
    exo_xr_put32(cmd+12,(9u<<10)|1u); /* unsupported Enable Slot */
    assert(!exo_xr_step(&r));
    assert(exo_xr_le32(evt)==0x1000&&exo_xr_le32(evt+8)==(5u<<24));
    assert(exo_xr_le32(evt+12)==((33u<<10)|1u));
    for(unsigned i=1;i<16;++i){
        assert(!exo_xr_step(&r));
        assert(exo_xr_le32(evt+i*16)==0x1000+i*16);
        assert(exo_xr_le32(evt+i*16+8)==(1u<<24));
    }
    assert(r.pending==16&&r.event_index==0&&!r.event_cycle);
    unsigned char saved[sizeof evt];memcpy(saved,evt,sizeof evt);
    assert(exo_xr_step(&r)==EXO_XR_FULL&&!memcmp(saved,evt,sizeof evt));
    assert(exo_xr_ack(&r,17)==EXO_XR_INVALID);
    assert(!exo_xr_ack(&r,16));
    exo_xr_put32(cmd+16*16+12,(6u<<10)|1u);
    assert(exo_xr_step(&r)==EXO_XR_INVALID&&r.command_index==16);
    exo_xr_put32(cmd+16*16+12,(23u<<10)|1u);
    /* Exercise denied event publication without committing pointers. */
    regions[1].permissions=EXO_GMEM_READ;
    assert(exo_xr_step(&r)==EXO_XR_IO&&r.command_index==16&&!r.pending);
    assert(!memcmp(saved,evt,sizeof evt));
    regions[1].permissions=EXO_GMEM_READ|EXO_GMEM_WRITE;
    for(unsigned i=16;i<32;++i){
        assert(!exo_xr_step(&r));
        assert(exo_xr_le32(evt+(i-16)*16)==0x1000+i*16);
        assert(exo_xr_le32(evt+(i-16)*16+12)==(33u<<10));
    }
    assert(exo_xr_step(&r)==EXO_XR_END);
    assert(r.pending==16&&r.event_cycle==1);
    assert(!exo_xr_ack(&r,16));
    puts("xHCI bounded command/event ring proof: PASS");
    return 0;
}
