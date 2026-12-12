/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_UPHY_PREPARE_BDK_H
#define EXO_MEAPI_UPHY_PREPARE_BDK_H
#include "meapi_uphy_prepare.h"
#include <soc/t210.h>
#include <soc/i2c.h>
#include <power/max77620.h>
static inline int up_bdk_snapshot(void *ctx,struct pr_snapshot *out)
{(void)ctx;return pr_bdk_capture(out);}
static inline int up_bdk_supply(void *ctx,enum pr_supply_reg reg,uint8_t *out)
{
    (void)ctx;
    static const uint8_t addresses[PR_SUPPLY_COUNT]={
        MAX77620_REG_SD3,MAX77620_REG_SD3_CFG,MAX77620_REG_STATSD,
        MAX77620_REG_LDO1_CFG,MAX77620_REG_LDO1_CFG2};
    if((unsigned)reg>=PR_SUPPLY_COUNT)return 0;
    return !i2c_recv_buf_small(out,1,I2C_5,MAX77620_I2C_ADDR,addresses[reg]);
}
static inline int up_bdk_fps(void *ctx,enum pr_fps_reg reg,uint8_t *out)
{
    (void)ctx;
    static const uint8_t addresses[PR_FPS_COUNT]={
        MAX77620_REG_FPS_SD3,MAX77620_REG_FPS_LDO1,MAX77620_REG_FPS_CFG0,
        MAX77620_REG_FPS_CFG1,MAX77620_REG_FPS_CFG2};
    if((unsigned)reg>=PR_FPS_COUNT)return 0;
    return !i2c_recv_buf_small(out,1,I2C_5,MAX77620_I2C_ADDR,addresses[reg]);
}
static inline int up_bdk_clock(void *ctx,uint32_t *out)
{(void)ctx;*out=CLOCK(UB_MGMT_CAR_OFFSET);return 1;}
static inline int up_bdk_capture(struct up_prep_sample *out)
{
    const struct up_prep_ops ops={up_bdk_snapshot,up_bdk_supply,up_bdk_fps,up_bdk_clock};
    return up_prep_capture(&ops,0,out);
}
#endif
