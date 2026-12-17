/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_REMOTE_LINUX_DIRECT16_COMPLETION_H
#define EXOBOOT_REMOTE_LINUX_DIRECT16_COMPLETION_H

#include "linux_direct16.h"
#include "linux_direct16_wire.h"

/* Inspect a stable private copy of an ABI2 page. Never cast a mailbox
 * byte pointer to a native word pointer or read the described memory. */
static inline uint64_t exo_ld16_pair(const uint8_t *page, unsigned word)
{
    return exo_cmd_get(page + 4 * word) |
           ((uint64_t)exo_cmd_get(page + 4 * (word + 1)) << 32);
}

/* The original request is regenerated from the owner's private plan. A
 * returned pair of self-consistent CRCs is insufficient to identify it. */
static inline int exo_ld16_same_request(const struct exo_ld16_plan *plan, const uint8_t *page)
{
    uint32_t request[EXO_LD16_INPUT_WORDS];
    if (exo_ld16_build_request(plan, request) != EXO_LD16_MATCH) return 0;
    for (unsigned i = 0; i < EXO_LD16_INPUT_WORDS; ++i)
        if (exo_cmd_get(page + 4 * (EXO_LD16_INPUT_WORD + i)) != request[i]) return 0;
    return 1;
}

/* Each distinct GiB window needs its own L2 page. The entry path has
 * four such pages, including those used for low assets. */
static inline int exo_ld16_add_windows(uint16_t windows[4], unsigned *count,
                                      uint64_t begin, uint64_t end)
{
    if (begin >= end || end > (UINT64_C(1) << 39)) return 0;
    for (unsigned n = (unsigned)(begin >> 30); n <= (unsigned)((end - 1) >> 30); ++n) {
        unsigned i = 0;
        while (i < *count && windows[i] != n) ++i;
        if (i < *count) continue;
        if (*count == 4) return 0;
        windows[(*count)++] = (uint16_t)n;
    }
    return 1;
}

/* The linked A57 root and all five following table pages must fit before
 * the stack guard. Check the full address before launch and on readback. */
static inline int exo_ld16_ttbr0_valid(uint64_t ttbr0)
{
    const uint64_t runtime = PSTORE_ADDR + PSTORE_SZ;
    return !(ttbr0 & (SZ_4K - 1u)) && ttbr0 >= runtime + 0x4000 &&
        ttbr0 <= runtime + SZ_1M - 6 * SZ_4K;
}

/* Match the no-storage A57 profile. A valid terminal halt supplies no
 * evidence of userspace, CPU shutdown, ownership or permission to release
 * the lease. expected_ttbr0 comes from the independently pinned image.
 * The caller must capture all 4096 bytes after STOP and cache handoff. */
static inline int exo_ld16_terminal_halt(const struct exo_ld16_plan *plan,
    uint64_t expected_ttbr0, const uint8_t *page, size_t size)
{
    if (!page || size != EXO_LD16_PAGE_BYTES) return 0;
#define LD16_W(i) exo_cmd_get(page + 4 * (i))
#define LD16_Q(i) exo_ld16_pair(page, (i))
    if (LD16_W(EXO_LD16_STOP_WORD) != UINT32_C(0x504f5453) ||
        LD16_W(0) != UINT32_C(0x36524b53) || LD16_W(1) != 2 ||
        LD16_W(2) != 128 || LD16_W(3) != 16 || LD16_W(5) != 0 ||
        LD16_W(127) != exo_ld16_crc_bytes(page, 127 * 4) ||
        !exo_ld16_same_request(plan, page))
        return 0;
    for (unsigned i = 58; i < 127; ++i)
        if (LD16_W(i)) return 0;

    /* Generation, descriptor count, both CRCs, usable bytes, guest end,
     * lease generation and digest must agree with the immutable request. */
    if (LD16_W(4) != plan->generation || LD16_W(7) != plan->bank_count ||
        LD16_Q(8) != LD16_Q(172) || LD16_Q(10) != LD16_Q(168) ||
        LD16_Q(12) != LD16_Q(170) || LD16_Q(30) || LD16_W(32))
        return 0;
    for (unsigned i = 0; i < 10; ++i)
        if (LD16_W(20 + i) != LD16_W(174 + i)) return 0;

    /* Low RAM, BIOS hole, remaining first bank, then hole/bank pairs. */
    const uint32_t flags = LD16_Q(10) >= UINT64_C(0xc0000000) ? 7 : 3;
    const uint64_t boot = LD16_Q(14), init = LD16_W(16);
    const uint64_t init_end = init + (((uint64_t)LD16_W(17) + 4095) & ~UINT64_C(4095));
    if (LD16_W(6) != flags || LD16_W(18) != 1 + 2 * plan->bank_count ||
        LD16_W(19) != 4 || boot <= SZ_16M || boot > plan->banks[0].bytes ||
        (boot & (SZ_2M - 1)) || init < SZ_1M || (init & 4095) ||
        LD16_W(17) != plan->initramfs.bytes || (init < boot && init_end > SZ_16M))
        return 0;
    static const uint32_t roots[] = {0x70000,0x71000,0x72000,0x74000,0x75000,0x76000};
    for (unsigned i = 0; i < sizeof roots / sizeof *roots; ++i)
        if (LD16_W(50 + i) != roots[i]) return 0;

    const uint64_t runtime = PSTORE_ADDR + PSTORE_SZ;
    const uint64_t kernel_end = plan->kernel.address + plan->kernel.reservation;
    const uint64_t ramfs_end = plan->initramfs.address + plan->initramfs.reservation;
    if (kernel_end > (UINT64_C(1) << 32) || ramfs_end > (UINT64_C(1) << 32)) return 0;
    uint64_t maximum = runtime + SZ_2M + SZ_8M;
    uint16_t windows[4];
    unsigned count = 0;
    if (!exo_ld16_add_windows(windows, &count, runtime, maximum) ||
        !exo_ld16_add_windows(windows, &count, plan->kernel.address, kernel_end) ||
        !exo_ld16_add_windows(windows, &count, plan->initramfs.address, ramfs_end))
        return 0;
    if (kernel_end > maximum) maximum = kernel_end;
    if (ramfs_end > maximum) maximum = ramfs_end;
    int contained = 0;
    for (size_t i = 0; i < plan->bank_count; ++i) {
        const struct exo_ld16_bank *bank = plan->banks + i;
        const uint64_t end = bank->backing_physical + bank->bytes;
        if (!exo_ld16_add_windows(windows, &count, bank->backing_physical, end)) return 0;
        if (end > maximum) maximum = end;
        if (init >= bank->guest_base && init_end <= bank->guest_base + bank->bytes)
            contained = 1;
    }
    if (!contained || maximum != LD16_Q(56) || maximum > (UINT64_C(1) << 39)) return 0;

    /* Lowest sufficient PS for this identity window, with 4 KiB pages. */
    const uint32_t ps = maximum <= (UINT64_C(1) << 32) ? 0 :
                        maximum <= (UINT64_C(1) << 36) ? 1 : 2;
    const uint32_t pa = LD16_W(33) & 15;
    if (pa > 6 || pa < ps || LD16_W(35) != pa || (LD16_W(33) >> 28) ||
        LD16_Q(36) != (UINT64_C(0x80803519) | ((uint64_t)ps << 16)) ||
        !exo_ld16_ttbr0_valid(expected_ttbr0) || LD16_Q(38) != expected_ttbr0 ||
        LD16_Q(40) != 0x44ff || LD16_Q(42) != 0x30c51835 ||
        (LD16_Q(363) & UINT64_C(0xff00fff0)) != 0x4100d070 || !(LD16_Q(365) & 64))
        return 0;

    /* Match both publications of the guard, high water and terminal state.
     * Word 367 indicates overflow of the 32-bit counter. Ring wraps are OK. */
    if (LD16_W(44) != 0xf0000 || LD16_W(45) != 0xef000 ||
        !LD16_W(46) || LD16_W(46) > LD16_W(45) || LD16_W(46) != LD16_W(358) ||
        LD16_W(47) != 1 || LD16_W(359) != 1 || LD16_W(48) ||
        LD16_W(49) != 4 || LD16_W(336) != 4 || LD16_W(337) != 12 ||
        LD16_W(347) != 12 || !LD16_Q(348) || !LD16_Q(350) || LD16_W(362) ||
        LD16_W(367) || LD16_W(357) != exo_ld16_crc_bytes(page + 0x600, size - 0x600))
        return 0;
    for (unsigned i = 338; i <= 346; ++i)
        if (LD16_W(i)) return 0;
    for (uint32_t i = LD16_W(356); i < size - 0x600; ++i)
        if (page[0x600 + i]) return 0;
#undef LD16_Q
#undef LD16_W
    return 1;
}

#endif
