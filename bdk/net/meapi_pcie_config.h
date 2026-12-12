/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_CONFIG_H
#define EXO_MEAPI_PCIE_CONFIG_H
#include "meapi_pcie.h"
#define MPC_PAGE_SIZE 4096u
/* Relative configuration aperture coordinates only; no physical addresses.
 * Root bus excluded (its ports require board-specific mapping). */
struct mpc_location { uint32_t page; uint16_t offset; };
int mpc_locate(unsigned bus,unsigned slot,unsigned function,unsigned reg,
               unsigned width,struct mpc_location *out);
/* Read-only captured page, not a mapped device register window. */
struct mpc_page { uint32_t page; const uint8_t *data; size_t size; };
int mpc_read(const struct mpc_page *capture,unsigned bus,unsigned slot,
             unsigned function,unsigned reg,unsigned width,uint32_t *out);
enum mp_result mpc_inspect(const struct mpc_page *capture,unsigned bus,
              unsigned slot,unsigned function,struct mp_endpoint *out);
#endif
