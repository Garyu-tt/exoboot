/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>

/* Test the real observer with synthetic cursor values. No SMMU operations
 * run and neither the software cursor nor page tables are dereferenced. */
#include "../bdk/mem/smmu.c"

static void reject_cursor(uintptr_t cursor)
{
	u32 pages = 7, enabled = 8;
	smmu_heap = (void *)cursor;
	assert(!smmu_ld16_observe(&pages, &enabled));
	assert(pages == 7 && enabled == 8 && (uintptr_t)smmu_heap == cursor);
}

int main(void)
{
	u32 pages = 7, enabled = 8;
	assert(!smmu_ld16_observe(NULL, &enabled));
	assert(!smmu_ld16_observe(&pages, NULL));
	assert(!smmu_ld16_observe(&pages, &pages));
	assert(pages == 7 && enabled == 8);
	assert(smmu_ld16_observe(&pages, &enabled) && !pages && !enabled);
	smmu_heap = (void *)(SMMU_HEAP_ADDR + SZ_PAGE);
	smmu_enabled = true;
	assert(smmu_ld16_observe(&pages, &enabled) && pages == 1 && enabled == 1);
	assert(smmu_heap == (void *)(SMMU_HEAP_ADDR + SZ_PAGE) && smmu_enabled);
	smmu_heap = (void *)RAM_DISK_ADDR;
	assert(smmu_ld16_observe(&pages, &enabled) && enabled == 1);
	assert(pages == (RAM_DISK_ADDR - SMMU_HEAP_ADDR) / SZ_PAGE);
	reject_cursor(SMMU_HEAP_ADDR - SZ_PAGE);
	reject_cursor(SMMU_HEAP_ADDR + 1);
	reject_cursor(RAM_DISK_ADDR + SZ_PAGE);
#if UINTPTR_MAX > UINT32_MAX
	reject_cursor((UINT64_C(1) << 32) + SMMU_HEAP_ADDR);
#endif
	return 0;
}
