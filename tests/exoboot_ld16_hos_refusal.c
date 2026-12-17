/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>

#define EXO_LD16_WINDOW 1
#define EXO_LD16_RAM_GUARD 1
#define EXO_LD16_HOLD 1
#ifdef TEST_BOOTLOADER_HOS
#define GFX_INC "../bootloader/gfx/gfx.h"
#include "../bootloader/hos/hos.c"
#define KEYGEN(context) _hos_keygen(NULL, HOS_MKEY_VER_620, context, false, false)
#else
#define GFX_INC "../nyx/nyx_gui/gfx/gfx.h"
#include "../nyx/nyx_gui/hos/hos.c"
#define KEYGEN(context) hos_keygen(NULL, HOS_MKEY_VER_620, context)
#endif

hekate_config h_cfg;
gfx_con_t gfx_con;
sdmmc_storage_t sd_storage;
static volatile int pinned;
static unsigned checks, allocations;

int ld16_drivers_blocked(void) { ++checks; return pinned; }
void *smmu_page_zalloc(u32 pages)
{
	assert(!pinned && pages == 3);
	++allocations;
	return NULL;
}

int main(void)
{
	/* No hardware/crypto/storage edge may be reached with either model. */
	pinned = 1;
	h_cfg.t210b01 = false;
	assert(KEYGEN(NULL) == 1);
	h_cfg.t210b01 = true;
	assert(KEYGEN(NULL) == 1);
	assert(checks == 2 && !allocations);

	/* A denied firmware page must not be copied or published to the caller. */
	static hos_eks_mbr_t cached_eks;
	tsec_ctxt_t context = { .fw = (void *)1 };
	h_cfg.t210b01 = false;
	h_cfg.eks = &cached_eks;
	pinned = 0;
	assert(KEYGEN(&context) == 1);
	assert(allocations == 1 && context.fw == (void *)1);
	return 0;
}
