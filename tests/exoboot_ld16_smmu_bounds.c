/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

#define EXO_LD16_WINDOW 1
#define EXO_LD16_RAM_GUARD 1
#define EXO_LD16_HOLD 1
#include <soc/t210.h>

static unsigned touches, clears;
static volatile uint32_t reg;
static volatile int pinned;
static volatile uint32_t *mmio(uint32_t offset)
{
	(void)offset;
	++touches;
	return &reg;
}
static void *clear_pages(void *p, int value, size_t size)
{
	++clears;
	return memset(p, value, size);
}

#undef MC
#define MC(offset) (*mmio(offset))
#define memset clear_pages
#include "../bdk/mem/smmu.c"
#undef memset

int ld16_drivers_blocked(void) { return pinned; }
void ccplex_boot_cpu0(u32 entry, bool lock) { (void)entry; (void)lock; ++touches; }
void ccplex_powergate_cpu0(void) { ++touches; }
void bpmp_mmu_maintenance(u32 op, bool force) { (void)op; (void)force; ++touches; }
void msleep(u32 ms) { (void)ms; ++touches; }

static pde_t directory[SMMU_PDIR_COUNT], before[SMMU_PDIR_COUNT];

static void reset(void)
{
	smmu_heap = (void *)SMMU_HEAP_ADDR;
	memset(directory, 0, sizeof(directory));
	memset((void *)SMMU_HEAP_ADDR, 0xA5, 2 * SZ_PAGE);
	touches = clears = 0;
	pinned = 0;
}

static void reject_map(u32 iova, u64 iopa, u32 count, u32 attr, bool huge)
{
	reset();
	/* Any premature edit is visible, including wraparound to directory[0]. */
	memset(directory, 0x5A, sizeof(directory));
	memcpy(before, directory, sizeof(directory));
	assert(!(huge ? smmu_map_huge(directory, iova, iopa, count, attr) :
		smmu_map(directory, iova, iopa, count, attr)));
	assert(!memcmp(before, directory, sizeof(directory)));
	assert(!touches && !clears && smmu_heap == (void *)SMMU_HEAP_ADDR);
}

static void reject_allocation(uintptr_t cursor, u32 count)
{
	smmu_heap = (void *)cursor;
	touches = clears = 0;
	assert(!smmu_page_zalloc(count));
	assert((uintptr_t)smmu_heap == cursor && !touches && !clears);
}

int main(void)
{
	/* Anonymous host RAM at the allocator's numeric VA, never device memory.
 * NOREPLACE cannot overwrite an existing process mapping. The actual map
 * reservation is shared with firmware, including its exclusive upper end. */
	const size_t span = RAM_DISK_ADDR - SMMU_HEAP_ADDR;
	void *arena = mmap((void *)SMMU_HEAP_ADDR, span, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	assert(arena == (void *)SMMU_HEAP_ADDR);

	reject_allocation(SMMU_HEAP_ADDR, 0);
	reject_allocation(SMMU_HEAP_ADDR, UINT32_MAX);
	reject_allocation(SMMU_HEAP_ADDR, (u32)(span / SZ_PAGE) + 1);
	reject_allocation(SMMU_HEAP_ADDR - SZ_PAGE, 1);
	reject_allocation(SMMU_HEAP_ADDR + 1, 1);
	reject_allocation(RAM_DISK_ADDR, 1);
	reject_allocation(RAM_DISK_ADDR + SZ_PAGE, 1);
	reject_allocation(RAM_DISK_ADDR - SZ_PAGE, 2);
#if UINTPTR_MAX > UINT32_MAX
	reject_allocation((UINT64_C(1) << 32) + SMMU_HEAP_ADDR, 1);
#endif
	/* Exact final page is valid; the exclusive end can still be observed. */
	smmu_heap = (void *)(RAM_DISK_ADDR - SZ_PAGE);
	memset(smmu_heap, 0x5A, SZ_PAGE);
	assert(smmu_page_zalloc(1) == (void *)(RAM_DISK_ADDR - SZ_PAGE));
	assert(smmu_heap == (void *)RAM_DISK_ADDR && clears == 1);
	for (unsigned i = 0; i < SZ_PAGE; ++i)
		assert(!((u8 *)(RAM_DISK_ADDR - SZ_PAGE))[i]);
	u32 pages, enabled;
	assert(smmu_ld16_observe(&pages, &enabled) && pages == span / SZ_PAGE);
	reject_allocation(RAM_DISK_ADDR, 1);
	assert(!smmu_domain_init(0, 0) && !touches && !clears);

	for (unsigned huge = 0; huge <= 1; ++huge)
	{
		const u32 unit = huge ? SZ_4M : SZ_PAGE;
		reject_map(0u - unit, 0, 2, SMMU_ATTR_ALL, huge);
		reject_map(0, SMMU_PA_LIMIT, 1, SMMU_ATTR_ALL, huge);
		reject_map(0, SMMU_PA_LIMIT - unit, 2, SMMU_ATTR_ALL, huge);
		reject_map(0, UINT64_MAX - unit + 1, 1, SMMU_ATTR_ALL, huge);
		reject_map(1, 0, 1, SMMU_ATTR_ALL, huge);
		reject_map(0, 1, 1, SMMU_ATTR_ALL, huge);
		reject_map(0, 0, 0, SMMU_ATTR_ALL, huge);
		reject_map(0, 0, UINT32_MAX, SMMU_ATTR_ALL, huge);
		reject_map(0, 0, 1, SMMU_ATTR_ALL + 1, huge);
	}
	reset();
	assert(!smmu_map(NULL, 0, 0, 1, 0));
	assert(!smmu_map_huge(NULL, 0, 0, 1, 0));
	assert(!smmu_map((u8 *)directory + 1, 0, 0, 1, 0));
	assert(!smmu_map_huge((u8 *)directory + 1, 0, 0, 1, 0));
	assert(!touches && !clears);
	smmu_heap = (void *)RAM_DISK_ADDR;
	assert(!smmu_map(directory, 0, 0, 1, SMMU_ATTR_ALL));
	assert(!directory[0].pde && !touches && !clears);

	/* Exhaustion reports failure even after an earlier PDE was prepared.
 * Its caller must retire the domain; the next PDE is never published. */
	reset();
	smmu_heap = (void *)(RAM_DISK_ADDR - SZ_PAGE);
	assert(!smmu_map(directory, SZ_4M - SZ_PAGE, SZ_PAGE, 2, SMMU_ATTR_ALL));
	pte_t *last_table = (pte_t *)(RAM_DISK_ADDR - SZ_PAGE);
	assert(directory[0].tbl.attr == SMMU_ATTR_ALL && !directory[1].pde);
	assert(last_table[1023].page == 1 && last_table[1023].attr == SMMU_ATTR_ALL);
	assert(clears == 1 && smmu_heap == (void *)RAM_DISK_ADDR);

	/* Both exclusive address limits are legal when reached exactly. */
	reset();
	assert(smmu_map(directory, 0u - SZ_PAGE, SMMU_PA_LIMIT - SZ_PAGE, 1, SMMU_ATTR_ALL));
	pte_t *first_table = (pte_t *)SMMU_HEAP_ADDR;
	assert(directory[1023].tbl.attr == SMMU_ATTR_ALL && !directory[0].pde);
	assert(first_table[1023].page == 0x3FFFFF && first_table[1023].attr == SMMU_ATTR_ALL);
	assert(clears == 1 && smmu_heap == (void *)(SMMU_HEAP_ADDR + SZ_PAGE));
	reset();
	assert(smmu_map_huge(directory, 0u - SZ_4M, SMMU_PA_LIMIT - SZ_4M, 1, SMMU_ATTR_ALL));
	assert(directory[1023].huge.page == 0xFFF && !directory[1023].huge.next);
	assert(directory[1023].huge.attr == SMMU_ATTR_ALL && !directory[0].pde && !clears);

	/* Ordinary mappings still cross a PDE boundary correctly. */
	reset();
	assert(smmu_map(directory, SZ_4M - SZ_PAGE, SZ_PAGE, 2, SMMU_READ | SMMU_NS));
	pte_t *second_table = (pte_t *)(SMMU_HEAP_ADDR + SZ_PAGE);
	assert(first_table[1023].page == 1 && second_table[0].page == 2);
	assert(clears == 2);
	reset();
	assert(smmu_map(directory, 0, 0, 1, 0));
	assert(first_table[0].page == 0 && first_table[0].attr == 0);
	assert(smmu_map_huge(directory, SZ_4M, 2 * (u64)SZ_4M, 1, 0));
	assert(directory[1].huge.page == 2 && directory[1].huge.attr == 0);
	assert(!munmap(arena, span));
	return 0;
}
