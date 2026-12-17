/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>
#include <string.h>

#define EXO_LD16_WINDOW 1
#define EXO_LD16_RAM_GUARD 1
#define EXO_LD16_HOLD 1
#include <soc/t210.h>
#include <sec/tsec_t210.h>

/* Run the real TSEC caller, replacing only its hardware/allocation edges. */
static volatile int pinned;
static unsigned touches, checks, page_calls, map_calls, deinit_calls;
static unsigned fail_page, fail_map, clock_disables, cpu_start_accesses;
static int fail_domain, fail_firmware;
static uint32_t tsec_regs[0x2000 / 4], other_reg;
static uint32_t backing[60 * 4096 / 4], domain[1024];
static size_t backing_used;

static volatile uint32_t *tsec_reg(uint32_t offset)
{
	++touches;
	assert(offset / 4 < sizeof(tsec_regs) / sizeof(tsec_regs[0]));
	if (offset == TSEC_CPUCTL)
		++cpu_start_accesses;
	if (offset == TSEC_DMATRFCMD)
		tsec_regs[offset / 4] |= TSEC_DMATRFCMD_IDLE;
	return &tsec_regs[offset / 4];
}

static volatile uint32_t *other_mmio(uint32_t offset)
{
	(void)offset;
	++touches;
	return &other_reg;
}

static void *copy_edge(void *dst, const void *src, size_t size)
{
	/* Synthetic copies of Tegra register pages; never dereference MMIO. */
	const uintptr_t address = (uintptr_t)src;
	assert(dst);
	if (address >= CLOCK_BASE && address <= MC_BASE)
	{
		++touches;
		return memset(dst, 0, size);
	}
	return memcpy(dst, src, size);
}

static void *alloc_edge(uint32_t size)
{
	assert(size == 16 * 1024);
	assert(fail_firmware);
	return NULL;
}

#undef TSEC
#undef HOST1X
#undef SOR1
#define TSEC(offset) (*tsec_reg(offset))
#define HOST1X(offset) (*other_mmio(offset))
#define SOR1(offset) (*other_mmio(offset))
#define memcpy copy_edge
#define malloc alloc_edge
#include "../bdk/sec/tsec.c"
#undef memcpy
#undef malloc

int ld16_drivers_blocked(void) { ++checks; return pinned; }
void bpmp_mmu_disable(void) { ++touches; }
void bpmp_mmu_enable(void) { ++touches; }
void bpmp_clk_rate_relaxed(bool relaxed) { (void)relaxed; ++touches; }
#define CLOCK_STUB(name) void name(void) { ++touches; }
CLOCK_STUB(clock_enable_tsec)
CLOCK_STUB(clock_enable_sor_safe)
CLOCK_STUB(clock_enable_sor0)
CLOCK_STUB(clock_enable_sor1)
CLOCK_STUB(clock_enable_kfuse)
CLOCK_STUB(clock_disable_sor_safe)
CLOCK_STUB(clock_disable_sor0)
CLOCK_STUB(clock_disable_sor1)
CLOCK_STUB(clock_disable_kfuse)
void clock_disable_tsec(void) { ++touches; ++clock_disables; }
int kfuse_wait_ready(void) { ++touches; return 0; }
void mc_disable_ahb_redirect(void) { ++touches; }
void mc_enable_ahb_redirect(u32 offset) { (void)offset; ++touches; }
int pmc_domain_pwrgate_set(pmc_power_rail_t part, u32 enable)
{ (void)part; (void)enable; ++touches; return 0; }
u32 get_tmr_ms(void) { ++touches; return 1; }
u32 get_tmr_us(void) { ++touches; return 1; }
void msleep(u32 ms) { (void)ms; ++touches; }
void smmu_init(void) { ++touches; }
void smmu_enable(void) { ++touches; }
void smmu_flush_all(void) { ++touches; }
void *smmu_domain_init(u32 dev, u32 asid)
{
	assert(dev == MC_SMMU_TSEC_ASID && asid == 1);
	return fail_domain ? NULL : domain;
}
void smmu_domain_deinit(u32 dev, u32 asid)
{
	assert(dev == MC_SMMU_TSEC_ASID && asid == 1);
	assert(!cpu_start_accesses && !fail_domain);
	++deinit_calls;
}
void *smmu_page_zalloc(u32 pages)
{
	if (++page_calls == fail_page)
		return NULL;
	assert(backing_used + pages * 4096 <= sizeof(backing));
	void *p = (unsigned char *)backing + backing_used;
	backing_used += pages * 4096;
	memset(p, 0, pages * 4096);
	return p;
}
bool smmu_map(void *ptb, u32 iova, u64 iopa, u32 pages, u32 attr)
{
	(void)iova; (void)iopa; (void)pages; (void)attr;
	assert(ptb == domain);
	return ++map_calls != fail_map;
}

static void reset(void)
{
	touches = checks = page_calls = map_calls = deinit_calls = 0;
	clock_disables = cpu_start_accesses = fail_page = fail_map = 0;
	fail_domain = fail_firmware = pinned = 0;
	backing_used = 0;
	memset(tsec_regs, 0, sizeof(tsec_regs));
}

int main(void)
{
	static uint8_t fw[0x2900], pkg1[0x30000], keys[32];
	tsec_ctxt_t ctxt = { .fw = fw, .size = sizeof(fw),
		.type = TSEC_FW_TYPE_EMU, .pkg1 = pkg1, .pkg11_off = 0 };

	/* NULL context makes any access before admission observable too. */
	reset();
	pinned = 1;
	assert(tsec_query(NULL, NULL) == -7);
	assert(checks && !touches && !page_calls && !map_calls && !deinit_calls);

	reset();
	fail_domain = 1;
	assert(tsec_query(keys, &ctxt) == -7);
	assert(!page_calls && !map_calls && !deinit_calls && clock_disables == 1);
	assert(!cpu_start_accesses);

	for (unsigned i = 1; i <= 8; ++i)
	{
		reset();
		fail_page = i;
		assert(tsec_query(keys, &ctxt) == -7);
		assert(page_calls == i && map_calls == i - 1);
		assert(deinit_calls == 1 && clock_disables == 1 && !cpu_start_accesses);

		reset();
		fail_map = i;
		assert(tsec_query(keys, &ctxt) == -7);
		assert(page_calls == i && map_calls == i);
		assert(deinit_calls == 1 && clock_disables == 1 && !cpu_start_accesses);
	}

	reset();
	fail_firmware = 1;
	ctxt.type = TSEC_FW_TYPE_OLD;
	assert(tsec_query(keys, &ctxt) == -7);
	assert(!page_calls && !map_calls && !deinit_calls && clock_disables == 1);
	assert(!cpu_start_accesses);
	return 0;
}
