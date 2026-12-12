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
enum ub_reg { UB_CTL1, UB_CTL2, UB_CTL4, UB_CTL8, UB_CTL10, UB_CAR_CFG0 };
enum ub_result { UB_OK, UB_INVALID, UB_BLOCKED, UB_IO, UB_TIMEOUT };
struct ub_ops {
    int (*ready)(void *);
    int (*read)(void *,enum ub_reg,uint32_t *);
    int (*write)(void *,enum ub_reg,uint32_t);
    int (*wait_us)(void *,unsigned);
};
enum ub_stage { UB_STAGE_NONE, UB_STAGE_LANES, UB_STAGE_PLL };
struct ub_session { unsigned attempted, complete; enum ub_stage stage;
    unsigned handoff_attempted, handoff_complete; };
enum ub_result ub_calibrate(struct ub_session *,const struct ub_ops *,void *);
/* Same provider and exclusive ownership as calibration. CAR and PADCTL
 * reads must fence preceding writes; wait_us must honor minimum delays.
 * No physical readiness claim; failure requires external recovery. */
enum ub_result ub_handoff(struct ub_session *,const struct ub_ops *,void *);
/* Full B01 reference lane preparation, BEFORE manual PLL calibration.
 * Caller must own all six lanes and quiesce affected consumers, including
 * USB3. A matching mux is not ownership proof. No mux changes here.
 * ready() must remain true throughout; a started session is single-use. */
enum ub_lane_reg { UB_LANE_CTL1, UB_LANE_CTL8 };
struct ub_lane_ops {
    int (*ready)(void *);
    int (*mux)(void *,uint32_t *);
    int (*read)(void *,unsigned,enum ub_lane_reg,uint32_t *);
    int (*write)(void *,unsigned,enum ub_lane_reg,uint32_t);
};
enum ub_result ub_prepare_lanes(struct ub_session *,const struct ub_lane_ops *,void *);

enum ub_phase { UB_PHASE_IDLE, UB_PHASE_PREFLIGHT, UB_PHASE_LANES,
    UB_PHASE_PLL, UB_PHASE_CAR, UB_PHASE_DONE };
struct ub_transaction { enum ub_phase phase; enum ub_result result; };
/* Single caller, same context and readiness guard for both providers.
 * Zero initialize. Any admitted attempt is terminal until external recovery. */
enum ub_result ub_initialize(struct ub_transaction *,const struct ub_lane_ops *,
    const struct ub_ops *,void *);

#endif
