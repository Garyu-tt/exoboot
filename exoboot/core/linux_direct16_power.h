/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT16_POWER_H
#define EXOBOOT_LINUX_DIRECT16_POWER_H
#include <stdint.h>

/* Reject known conflicts before preparing the guest. The full checked
 * owner must still perform its own live preflight at START. CPU bits 0..4
 * are the five required resets, bit 5 is only required at checked STOP.
 * Both clock observations must independently show CPUG disabled. */
static inline int exo_ld16_power_conflict(uint32_t clocks,uint32_t rails,uint32_t cpu)
{
    const uint32_t resets=0x1fu, clock_stop=1u<<5;
    return rails!=0 || clocks>127 || (clocks & (1u<<6)) ||
        (cpu & ~clock_stop)!=resets;
}

#endif
