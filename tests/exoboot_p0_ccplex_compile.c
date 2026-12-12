/* SPDX-License-Identifier: GPL-2.0-only */
/* Compile-only. Nothing links or calls this object in firmware or CI. */
#include <soc/ccplex_p0_observe.h>
enum exo_p0_wait_result probe_ccplex_p0_ram_repair(uint32_t us, uint32_t reads)
{
    return ccplex_p0_wait_ram_repair(us, reads);
}

enum exo_p0_sample probe_ccplex_p0_power(int request_error)
{
    return ccplex_p0_power_readback(request_error);
}
