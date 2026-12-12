/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_AFI_H
#define EXO_MEAPI_PCIE_AFI_H
#include "meapi_pcie_config.h"

/* Pure outbound AFI window description, no MMIO operations.
 * Caller supplies independently qualified board resource ranges.
 * Only 32-bit identity mapped downstream memory is supported. */
enum ma_window { MA_CONFIG, MA_IO, MA_PREFETCH, MA_MEMORY, MA_WINDOW_COUNT };
struct ma_range { uint32_t start,size; };
struct ma_bar { uint32_t axi_start, pages, fpci; };
struct ma_plan { struct ma_bar bar[6]; };
struct ma_cfg_access { uint32_t axi,fpci,page; uint16_t offset; };
int ma_plan_build(const struct ma_range ranges[MA_WINDOW_COUNT],struct ma_plan *out);
int ma_config_access(const struct ma_plan *plan,unsigned bus,unsigned slot,
    unsigned function,unsigned reg,unsigned width,struct ma_cfg_access *out);
#endif
