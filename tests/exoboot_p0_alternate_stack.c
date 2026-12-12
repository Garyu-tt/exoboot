/* SPDX-License-Identifier: GPL-2.0-only */
#define _DEFAULT_SOURCE
/* Native Linux witness only. Exercise a guarded process-owned stack, not
 * firmware, reset entry, or a board-owned stack lease. */
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../exoboot/core/p0_native_return.h"
#include "../exoboot/core/p0_stack_geometry.h"

extern uint64_t exo_test_a57_call_on_stack(void *top, uint64_t a, uint64_t b,
                                          uintptr_t *observed_sp);

static int check_calls(void *writable, size_t page)
{
    for (unsigned i = 0; i < 32; ++i) {
        const uint64_t a = UINT64_C(0x12345678a0b0c0d0) + i;
        const uint64_t b = UINT64_C(0xff00ff0012345678) - i;
        uintptr_t saved, restored, top, active = 0;
        __asm__ volatile("mov %0, sp" : "=r"(saved) : : "memory");
        if (!exo_p0_stack_top((uintptr_t)writable, page, saved, &top))
            return 0;
        uint64_t value = exo_test_a57_call_on_stack((void *)top, a, b, &active);
        __asm__ volatile("mov %0, sp" : "=r"(restored) : : "memory");
        if (saved != restored || active != top - 16 ||
            active < (uintptr_t)writable ||
            (saved >= (uintptr_t)writable && saved <= top) ||
            value != exo_p0_native_expected(a,b))
            return 0;
    }
    return 1;
}

int main(void)
{
    long raw_page = sysconf(_SC_PAGESIZE);
    if (raw_page < 64 || (uint64_t)raw_page > SIZE_MAX / 3)
        return 1;
    size_t page = (size_t)raw_page, len = 3 * page;
    void *arena = mmap(NULL, len, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (arena == MAP_FAILED)
        return 1;
    void *writable = (unsigned char *)arena + page;
    int ok = mprotect(writable, page, PROT_READ | PROT_WRITE) == 0 &&
             check_calls(writable, page);
    if (munmap(arena, len) != 0 || !ok)
        return 1;
    puts("A57 alternate-stack call: 32 native results and caller stack restores (Linux only).");
}
