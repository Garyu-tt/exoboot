/* SPDX-License-Identifier: GPL-2.0-only */
/* Adapted from Switchroot xusb-tegra210.c, blob
 * 03b740cfeebf4d5053dcc91f8f6675e4befe6add.
 * Copyright (c) 2014-2019 NVIDIA CORPORATION.
 * Copyright (C) 2015 Google, Inc.
 * Copyright (C) 2022-2023 CTCaer.
 */
#ifndef EXO_MEAPI_UPHY_B01_H
#define EXO_MEAPI_UPHY_B01_H
#include <stdint.h>
/* A caller-owned, already accessible, exclusively serialized PEX PLL.
 * Board lane setup, reset, supplies, isolation and CAR handoff are external.
 * No MMIO provider or implicit authorization. On failure the caller must
 * quarantine the partially configured PLL; do not blindly retry. */
enum ub_reg { UB_CTL1, UB_CTL2, UB_CTL4, UB_CTL8, UB_CTL10 };
enum ub_result { UB_OK, UB_INVALID, UB_BLOCKED, UB_IO, UB_TIMEOUT };
struct ub_ops {
    int (*ready)(void *);
    int (*read)(void *,enum ub_reg,uint32_t *);
    int (*write)(void *,enum ub_reg,uint32_t);
    int (*wait_us)(void *,unsigned);
};
struct ub_session { unsigned attempted, complete; };
enum ub_result ub_calibrate(struct ub_session *,const struct ub_ops *,void *);
#endif
