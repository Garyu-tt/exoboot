/* SPDX-License-Identifier: GPL-2.0-only */
/* Adapted from Switchroot xusb-tegra210.c, blob
 * 03b740cfeebf4d5053dcc91f8f6675e4befe6add.
 * Copyright (c) 2014-2019 NVIDIA CORPORATION.
 * Copyright (C) 2015 Google, Inc.
 * Copyright (C) 2022-2023 CTCaer.
 */
#include "meapi_uphy_b01.h"
#define BIT(n) (UINT32_C(1)<<(n))
static enum ub_result read_reg(const struct ub_ops *o,void *c,enum ub_reg r,uint32_t *v)
{
    if(!o->ready(c))return UB_BLOCKED;
    if(!o->read(c,r,v)||*v==UINT32_MAX)return UB_IO;
    return UB_OK;
}
static enum ub_result write_reg(const struct ub_ops *o,void *c,enum ub_reg r,uint32_t v)
{
    if(!o->ready(c))return UB_BLOCKED;
    return o->write(c,r,v)?UB_OK:UB_IO;
}
static enum ub_result modify(const struct ub_ops *o,void *c,enum ub_reg r,uint32_t clear,uint32_t set)
{
    uint32_t v;
    enum ub_result e=read_reg(o,c,r,&v);
    return e==UB_OK?write_reg(o,c,r,(v&~clear)|set):e;
}
static enum ub_result delay(const struct ub_ops *o,void *c)
{
    if(!o->ready(c))return UB_BLOCKED;
    return o->wait_us(c,10)?UB_OK:UB_IO;
}
static enum ub_result poll(const struct ub_ops *o,void *c,enum ub_reg r,uint32_t bit,unsigned expected)
{
    /* Upstream 100 ms polling budget; 10 us minimum per wait. */
    for(unsigned i=0;i<=10000;i++){
        uint32_t v;
        enum ub_result e=read_reg(o,c,r,&v);
        if(e!=UB_OK)return e;
        if(!!(v&bit)==expected)return UB_OK;
        if(i==10000)break;
        e=delay(o,c);if(e!=UB_OK)return e;
    }
    return UB_TIMEOUT;
}
#define STEP(expr) do{enum ub_result e=(expr);if(e!=UB_OK)return e;}while(0)
enum ub_result ub_calibrate(struct ub_session *s,const struct ub_ops *o,void *c)
{
    static const uint32_t init[]={0x09020000u,0x09037051u,0x09250130u,0x091e0017u};
    if(!s||!o||!o->ready||!o->read||!o->write||!o->wait_us||s->attempted||s->complete)return UB_INVALID;
    if(!o->ready(c))return UB_BLOCKED;
    s->attempted=1;s->stage=UB_STAGE_PLL;
    /* Require idle calibration status and an unlocked, disabled PLL.
     * A running USB-owned PLL is not ours to reconfigure. */
    uint32_t v;
    STEP(read_reg(o,c,UB_CTL1,&v));if(v&(BIT(15)|BIT(3)))return UB_BLOCKED;
    STEP(read_reg(o,c,UB_CTL2,&v));if(v&(BIT(1)|BIT(0)))return UB_BLOCKED;
    STEP(read_reg(o,c,UB_CTL8,&v));if(v&(BIT(31)|BIT(12)|BIT(13)))return UB_BLOCKED;
    for(unsigned i=0;i<sizeof(init)/sizeof(init[0]);i++)STEP(write_reg(o,c,UB_CTL10,init[i]));
    STEP(modify(o,c,UB_CTL1,0,BIT(4)));
    STEP(modify(o,c,UB_CTL2,0,BIT(2)));
    STEP(modify(o,c,UB_CTL8,0,BIT(15)));
    STEP(modify(o,c,UB_CTL4,(3u<<12)|(15u<<4),(2u<<12)|BIT(15)));
    STEP(modify(o,c,UB_CTL1,(3u<<16)|(255u<<20),25u<<20));
    STEP(modify(o,c,UB_CTL1,BIT(0),0));
    STEP(modify(o,c,UB_CTL1,3u<<1,0));
    STEP(delay(o,c));
    STEP(modify(o,c,UB_CTL4,0,BIT(8)));
    STEP(modify(o,c,UB_CTL2,0,BIT(0)));
    STEP(poll(o,c,UB_CTL2,BIT(1),1));
    STEP(modify(o,c,UB_CTL2,BIT(0),0));
    STEP(poll(o,c,UB_CTL2,BIT(1),0));
    STEP(modify(o,c,UB_CTL1,0,BIT(3)));
    STEP(poll(o,c,UB_CTL1,BIT(15),1));
    STEP(modify(o,c,UB_CTL8,0,BIT(12)|BIT(13)));
    STEP(poll(o,c,UB_CTL8,BIT(31),1));
    STEP(modify(o,c,UB_CTL8,BIT(12),0));
    STEP(poll(o,c,UB_CTL8,BIT(31),0));
    STEP(modify(o,c,UB_CTL8,BIT(13),0));
    /* Manual overrides intentionally remain set until the separate
     * CAR hardware sequencer handoff is implemented and qualified. */
    s->complete=1;return UB_OK;
}

/* Switchroot B01 common DTS: lane0 x1, lanes2/3 x4, lanes1/4/5 xusb.
 * The reference driver configures every enabled lane, even unused ports.
 * Compare the full lane mux rather than treating USB lanes as spare PCIe. */
#define UB_MUX_MASK (0xfffu<<12)
#define UB_MUX_REFERENCE ((1u<<14)|(3u<<16)|(3u<<18)|(1u<<20)|(1u<<22))
static enum ub_result lane_ready(const struct ub_lane_ops *o,void *c)
{
    uint32_t mux;
    if(!o->ready(c))return UB_BLOCKED;
    if(!o->mux(c,&mux)||mux==UINT32_MAX)return UB_IO;
    return (mux&UB_MUX_MASK)==UB_MUX_REFERENCE?UB_OK:UB_BLOCKED;
}
static enum ub_result lane_write(const struct ub_lane_ops *o,void *c,
    unsigned lane,enum ub_lane_reg reg,uint32_t value)
{
    STEP(lane_ready(o,c));
    return o->write(c,lane,reg,value)?UB_OK:UB_IO;
}
enum ub_result ub_prepare_lanes(struct ub_session *s,const struct ub_lane_ops *o,void *c)
{
    static const uint32_t usb_init[]={
        0x09010002u,0x09040032u,0x09070022u,0x09352587u,
        0x09490fc7u,0x09520001u,0x09533c0fu,0x0956c00fu,
        0x095dff07u,0x095e141au,0x09970080u
    };
    if(!s||!o||!o->ready||!o->mux||!o->read||!o->write||s->attempted||s->complete)
        return UB_INVALID;
    STEP(lane_ready(o,c));
    s->attempted=1;s->stage=UB_STAGE_LANES;
    for(unsigned lane=0;lane<6;lane++){
        if(0x32u&(1u<<lane)){
            for(unsigned i=0;i<sizeof(usb_init)/sizeof(usb_init[0]);i++)
                STEP(lane_write(o,c,lane,UB_LANE_CTL8,usb_init[i]));
        }else{
            uint32_t v;
            STEP(lane_ready(o,c));
            if(!o->read(c,lane,UB_LANE_CTL1,&v)||v==UINT32_MAX)return UB_IO;
            /* Preserve all bits except RX idle detect threshold. */
            STEP(lane_write(o,c,lane,UB_LANE_CTL1,(v&~(3u<<24))|(1u<<24)));
            STEP(lane_write(o,c,lane,UB_LANE_CTL8,0x09970080u));
        }
    }
    STEP(lane_ready(o,c));
    s->complete=1;
    return UB_OK;
}

/* CAR handoff adapted from Switchroot clk-tegra210.c, blob
 * aabd02f387ae9589554a7392ba63a51d30af8cfa.
 * Copyright (c) 2012-2019 NVIDIA CORPORATION.
 * Copyright (c) 2021-2023 CTCaer.
 * GPL-2.0-only. XUSBIO_PLL_CFG0 is the shared PEX sequencer.
 */
#define UB_CAR_SW (BIT(0)|BIT(2))
#define UB_CAR_HW (BIT(6)|BIT(13))
#define UB_CAR_SEQ BIT(24)
static enum ub_result expect_bits(const struct ub_ops *o,void *c,enum ub_reg r,
    uint32_t mask,uint32_t expected)
{
    uint32_t v;
    STEP(read_reg(o,c,r,&v));
    return (v&mask)==expected?UB_OK:UB_BLOCKED;
}
static enum ub_result pll_state(const struct ub_ops *o,void *c,unsigned manual)
{
    STEP(expect_bits(o,c,UB_CTL1,BIT(15)|BIT(4)|BIT(3)|7u,
                     BIT(15)|BIT(3)|(manual?BIT(4):0)));
    STEP(expect_bits(o,c,UB_CTL2,7u,manual?BIT(2):0));
    STEP(expect_bits(o,c,UB_CTL8,BIT(31)|BIT(15)|BIT(13)|BIT(12),
                     manual?BIT(15):0));
    return UB_OK;
}
static enum ub_result fence_wait(const struct ub_ops *o,void *c,enum ub_reg r,unsigned us)
{
    uint32_t v;
    STEP(read_reg(o,c,r,&v));
    if(!o->ready(c))return UB_BLOCKED;
    return o->wait_us(c,us)?UB_OK:UB_IO;
}
enum ub_result ub_handoff(struct ub_session *s,const struct ub_ops *o,void *c)
{
    if(!s||!o||!o->ready||!o->read||!o->write||!o->wait_us||
       !s->attempted||!s->complete||s->stage!=UB_STAGE_PLL||
       s->handoff_attempted||s->handoff_complete)return UB_INVALID;
    if(!o->ready(c))return UB_BLOCKED;
    s->handoff_attempted=1;
    STEP(pll_state(o,c,1));
    STEP(expect_bits(o,c,UB_CAR_CFG0,UB_CAR_SEQ,0));
    STEP(modify(o,c,UB_CAR_CFG0,UB_CAR_SW,UB_CAR_HW));
    STEP(fence_wait(o,c,UB_CAR_CFG0,1));
    STEP(expect_bits(o,c,UB_CAR_CFG0,UB_CAR_SW|UB_CAR_HW|UB_CAR_SEQ,UB_CAR_HW));
    STEP(modify(o,c,UB_CTL1,BIT(4),0));
    STEP(modify(o,c,UB_CTL2,BIT(2),0));
    STEP(modify(o,c,UB_CTL8,BIT(15),0));
    STEP(fence_wait(o,c,UB_CTL8,10));
    STEP(pll_state(o,c,0));
    STEP(expect_bits(o,c,UB_CAR_CFG0,UB_CAR_SW|UB_CAR_HW|UB_CAR_SEQ,UB_CAR_HW));
    STEP(modify(o,c,UB_CAR_CFG0,0,UB_CAR_SEQ));
    STEP(fence_wait(o,c,UB_CAR_CFG0,1));
    STEP(expect_bits(o,c,UB_CAR_CFG0,UB_CAR_SW|UB_CAR_HW|UB_CAR_SEQ,UB_CAR_HW|UB_CAR_SEQ));
    STEP(pll_state(o,c,0));
    s->handoff_complete=1;
    return UB_OK;
}

enum ub_result ub_initialize(struct ub_transaction *t,const struct ub_lane_ops *lanes,
    const struct ub_ops *pll,void *c)
{
    if(!t||t->phase!=UB_PHASE_IDLE||!lanes||!pll||!pll->ready||
       lanes->ready!=pll->ready||!lanes->mux||!lanes->read||!lanes->write||
       !pll->read||!pll->write||!pll->wait_us)return UB_INVALID;
    /* Freeze callback identity for the synchronous operation. */
    struct ub_lane_ops l=*lanes;struct ub_ops p=*pll;
    struct ub_session lane={0},cal={0};
    t->phase=UB_PHASE_PREFLIGHT;
    enum ub_result e=lane_ready(&l,c);
    if(e==UB_OK)e=expect_bits(&p,c,UB_CTL1,BIT(15)|BIT(3),0);
    if(e==UB_OK)e=expect_bits(&p,c,UB_CTL2,3u,0);
    if(e==UB_OK)e=expect_bits(&p,c,UB_CTL8,BIT(31)|BIT(12)|BIT(13),0);
    if(e==UB_OK)e=expect_bits(&p,c,UB_CAR_CFG0,UB_CAR_SEQ,0);
    if(e==UB_OK){t->phase=UB_PHASE_LANES;e=ub_prepare_lanes(&lane,&l,c);}
    if(e==UB_OK){t->phase=UB_PHASE_PLL;e=ub_calibrate(&cal,&p,c);}
    if(e==UB_OK){t->phase=UB_PHASE_CAR;e=ub_handoff(&cal,&p,c);}
    if(e==UB_OK)t->phase=UB_PHASE_DONE;
    t->result=e;
    return e;
}
