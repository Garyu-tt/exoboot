/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>
#include <string.h>

#define EXO_LD16_WINDOW 1
#define EXO_LD16_RAM_GUARD 1
#define EXO_LD16_HOLD 1
#include <soc/t210.h>

/* Intercept every hardware-facing operation, including register reads. */
static volatile unsigned touches, checks;
static volatile uint32_t reg;
static volatile int pinned = 1;

static volatile uint32_t *unexpected_mmio(uint32_t offset)
{
	(void)offset;
	++touches;
	return &reg;
}

static void *unexpected_clear(void *p, int value, size_t size)
{
	(void)value;
	(void)size;
	++touches;
	return p;
}

#undef MC
#define MC(offset) (*unexpected_mmio(offset))
#define memset unexpected_clear
#include "../bdk/mem/smmu.c"
#undef memset

int ld16_drivers_blocked(void) { ++checks; return pinned; }
void ccplex_boot_cpu0(u32 entry, bool lock) { (void)entry; (void)lock; ++touches; }
void ccplex_powergate_cpu0(void) { ++touches; }
void bpmp_mmu_maintenance(u32 op, bool force) { (void)op; (void)force; ++touches; }
void msleep(u32 ms) { (void)ms; ++touches; }

#define REFUSED(call) do { \
	unsigned before = checks; \
	call; \
	assert(checks > before && touches == 0 && smmu_heap == arena); \
} while (0)

int main(void)
{
	static pde_t directory[SMMU_PDIR_COUNT];
	static pte_t arena[SMMU_PTBL_COUNT];
	static const pde_t empty[SMMU_PDIR_COUNT];
	u8 payload[sizeof(smmu_enable_payload)];
	memcpy(payload, smmu_enable_payload, sizeof(payload));
	smmu_heap = arena;

	REFUSED(assert(smmu_page_zalloc(1) == NULL));
	REFUSED(smmu_reset_heap());
	REFUSED(smmu_flush_all());
	REFUSED(smmu_init());
	REFUSED(smmu_enable());
	assert(!smmu_enabled);
	smmu_enabled = true;
	REFUSED(smmu_disable());
	assert(smmu_enabled && !memcmp(payload, smmu_enable_payload, sizeof(payload)));
	REFUSED(assert(smmu_domain_init(0, 0) == NULL));
	REFUSED(smmu_domain_deinit(0, 0));
	REFUSED(smmu_domain_bypass(0, true));
	REFUSED(smmu_domain_bypass(0, false));
	REFUSED(assert(!smmu_map(directory, 0, SZ_PAGE, 1, 0)));
	REFUSED(assert(!smmu_map_huge(directory, 0, SZ_4M, 1, 0)));
	assert(!memcmp(directory, empty, sizeof(directory)));
	assert(!memcmp(arena, empty, sizeof(arena)));
	pinned = 0;
	REFUSED(assert(!smmu_map(NULL, 0, SZ_PAGE, 1, 0)));
	REFUSED(assert(!smmu_map_huge(NULL, 0, SZ_4M, 1, 0)));

	/* The read-only cursor observation must still work while pinned. */
	pinned = 1;
	u32 pages = 0, enabled = 0;
	smmu_heap = (void *)(SMMU_HEAP_ADDR + SZ_PAGE);
	assert(smmu_ld16_observe(&pages, &enabled));
	assert(pages == 1 && enabled == 1 && !touches);

	/* Unpinned valid mappings still report success and install permissions. */
	pinned = 0;
	smmu_heap = arena;
	assert(smmu_map_huge(directory, SZ_4M, 2 * SZ_4M, 1, SMMU_ATTR_ALL));
	assert(touches);
	assert(directory[1].huge.page == 2 && !directory[1].huge.next);
	assert(directory[1].huge.attr == SMMU_ATTR_ALL);
	return 0;
}
