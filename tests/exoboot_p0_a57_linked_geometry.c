/* SPDX-License-Identifier: GPL-2.0-only */
/* Host test: feed the two validated LOAD extents from the synthetic ELF to
 * the geometry model. No mapping, invocation, board addresses, or stack sizing. */
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include "../exoboot/core/p0_reservation_layout.h"

static int hex_value(const char *s, uint64_t *out)
{
    if (s[0] != '0' || s[1] != 'x' || !s[2])
        return 0;
    for (const char *p = s + 2; *p; ++p)
        if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') ||
              (*p >= 'A' && *p <= 'F')))
            return 0;
    char *end;
    errno = 0;
    uintmax_t n = strtoumax(s + 2, &end, 16);
    if (errno || *end || n > UINT64_MAX)
        return 0;
    *out = (uint64_t)n;
    return 1;
}

static int check(uint64_t rx, uint64_t ro_offset, uint64_t ro, uint64_t g)
{
    /* The two RW pages and the stack page are test-only placeholders. */
    const struct exo_p0_linked_requirements need = {rx, ro_offset, ro, 2*g, g};
    const uint64_t mask = g - 1;
    if (!rx || !ro || ro > UINT64_MAX - mask)
        return 0;
    const uint64_t ro_rounded = (ro + mask) & ~mask;
    if (ro_offset > UINT64_MAX - ro_rounded || ro_offset + ro_rounded > UINT64_MAX - 4*g)
        return 0;
    const struct exo_p0_span window = {0, ro_offset + ro_rounded + 4*g};
    struct exo_p0_linked_layout p;
    if (!exo_p0_plan_linked_reservation(window,g,need,&p) ||
        p.executable.base != 0 || p.executable.length < rx ||
        p.executable.length > ro_offset ||
        p.image_gap.base != p.executable.length ||
        p.image_gap.length != ro_offset - p.executable.length ||
        p.readonly.base != ro_offset || p.readonly.length != ro_rounded ||
        p.workspace.base != ro_offset + ro_rounded || p.workspace.length != 2*g ||
        p.guard.base != p.workspace.base + 2*g || p.guard.length != g ||
        p.stack.base != p.guard.base + g || p.stack.length != g ||
        p.stack.base + g != window.length)
        return 0;
    printf("P0 CI-only LOAD geometry: page=%" PRIu64 " rx=%" PRIu64
           " ro=%" PRIu64 " gap=%" PRIu64 "\n",
           g,p.executable.length,p.readonly.length,p.image_gap.length);
    return 1;
}

int main(int argc, char **argv)
{
    uint64_t rx_va, rx_size, ro_va, ro_size;
    if (argc != 5 || !hex_value(argv[1],&rx_va) || !hex_value(argv[2],&rx_size) ||
        !hex_value(argv[3],&ro_va) || !hex_value(argv[4],&ro_size) || ro_va <= rx_va ||
        !check(rx_size,ro_va-rx_va,ro_size,4096) ||
        !check(rx_size,ro_va-rx_va,ro_size,65536)) {
        fputs("P0 CI-only LOAD geometry: invalid or unsupported linked extents\n",stderr);
        return 1;
    }
    return 0;
}
