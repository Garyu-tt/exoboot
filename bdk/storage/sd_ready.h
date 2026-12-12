/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_SD_READY_H
#define EXO_SD_READY_H
#include <stdint.h>
/* SD R1: conservatively reject all high status/error bits, switch
 * error and AKE sequence error. READY_FOR_DATA and TRAN are both
 * required. This does NOT prove nonvolatile durability or DMA
 * retirement. Caller already owns the serialized host controller. */
static inline int sd_r1_ready(uint32_t r)
{
    return (r&UINT32_C(0xffffe088))==0 &&
           (r&UINT32_C(0x00001f00))==UINT32_C(0x00000900);
}
#endif
