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

static int check(uint64_t entry, uint64_t rx_va, uint64_t rx_file, uint64_t rx,
                 uint64_t ro_va, uint64_t ro_file, uint64_t ro, uint64_t g)
{
    const uint64_t ro_offset = ro_va - rx_va;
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
    /* Use actual linked VMAs for the image-only check. The synthetic
     * window below is a declaration, not a hardware region or mapping.
     * This diagnostic's LOADs have no zero-fill; do not invent a tail. */
    const struct exo_p0_span fixed_window = {rx_va, ro_offset + ro_rounded};
    const struct exo_p0_fixed_image_claim fixed = {
        {rx_va, rx_file, rx, {rx_va, p.executable.length}, {0, 0}},
        {ro_va, ro_file, ro, {ro_va, p.readonly.length}, {0, 0}},
        entry
    };
    if (!exo_p0_check_fixed_image_claim(fixed_window, g, fixed))
        return 0;
    printf("P0 CI-only LOAD geometry: page=%" PRIu64 " rx=%" PRIu64
           " ro=%" PRIu64 " gap=%" PRIu64 "\n",
           g,p.executable.length,p.readonly.length,p.image_gap.length);
    return 1;
}

int main(int argc, char **argv)
{
    uint64_t entry, rx_va, rx_file, rx_mem, ro_va, ro_file, ro_mem;
    if (argc != 8 || !hex_value(argv[1],&entry) ||
        !hex_value(argv[2],&rx_va) || !hex_value(argv[3],&rx_file) ||
        !hex_value(argv[4],&rx_mem) || !hex_value(argv[5],&ro_va) ||
        !hex_value(argv[6],&ro_file) || !hex_value(argv[7],&ro_mem) || ro_va <= rx_va ||
        !check(entry,rx_va,rx_file,rx_mem,ro_va,ro_file,ro_mem,4096) ||
        !check(entry,rx_va,rx_file,rx_mem,ro_va,ro_file,ro_mem,65536)) {
        fputs("P0 CI-only LOAD geometry: invalid or unsupported linked extents\n",stderr);
        return 1;
    }
    return 0;
}
