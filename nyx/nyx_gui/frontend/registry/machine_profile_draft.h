/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MACHINE_PROFILE_DRAFT_H
#define EXO_MACHINE_PROFILE_DRAFT_H
#include <stddef.h>
#include <string.h>

/* Editor proposal, not a runtime capability or allocation contract.
 * Legacy and unrecognized descriptors remain opaque to the editor. */
struct exo_machine_profile_draft {
    unsigned vcpus, ram_mib;
};
enum exo_machine_profile_status {
    EXO_MACHINE_OPAQUE, EXO_MACHINE_INVALID, EXO_MACHINE_DRAFT
};

static inline int exo_machine_decimal(const char *p, size_t n,
                                      unsigned max, unsigned *out)
{
    unsigned value = 0;
    if (!n || n > 5 || (n > 1 && *p == '0')) return 0;
    for (size_t i = 0; i < n; ++i) {
        if (p[i] < '0' || p[i] > '9') return 0;
        unsigned d = (unsigned)(p[i] - '0');
        if (value > max / 10 || (value == max / 10 && d > max % 10))
            return 0;
        value = value * 10 + d;
    }
    if (!value) return 0;
    *out = value;
    return 1;
}

/* Explicit opt-in marker prevents interpreting legacy runtime files as
 * editor drafts. Exact ASCII key/value syntax; CRLF or LF. Unknown keys,
 * duplicate fields, missing fields and incomplete files are rejected.
 * The output is unchanged on any failure. */
static inline enum exo_machine_profile_status exo_machine_profile_parse(
    const char *p, size_t n, struct exo_machine_profile_draft *out)
{
    static const char marker[] = "[exoboot-machine-draft-v1]";
    const size_t m = sizeof marker - 1;
    if (!p || !out || n < m || memcmp(p, marker, m))
        return EXO_MACHINE_OPAQUE;
    if (n > 1024 || n == m || (p[m] != '\r' && p[m] != '\n'))
        return EXO_MACHINE_INVALID;
    if (p[m] == '\r') {
        if (m + 1 >= n || p[m + 1] != '\n') return EXO_MACHINE_INVALID;
    }
    size_t pos = m + (p[m] == '\r' ? 2u : 1u);
    struct exo_machine_profile_draft draft = {0, 0};
    unsigned seen = 0;
    while (pos < n) {
        size_t start = pos;
        while (pos < n && p[pos] != '\n') ++pos;
        size_t end = pos;
        if (pos < n && end > start && p[end - 1] == '\r') --end;
        if (pos < n) ++pos;
        size_t len = end - start;
        const char *line = p + start;
        if (!len) continue;
        if (len == 11 && !memcmp(line, "arch=x86_64", 11)) {
            if (seen & 1) return EXO_MACHINE_INVALID;
            seen |= 1;
        } else if (len > 6 && !memcmp(line, "vcpus=", 6)) {
            if ((seen & 2) || !exo_machine_decimal(line + 6, len - 6, 64, &draft.vcpus))
                return EXO_MACHINE_INVALID;
            seen |= 2;
        } else if (len > 8 && !memcmp(line, "ram_mib=", 8)) {
            if ((seen & 4) || !exo_machine_decimal(line + 8, len - 8, 65536, &draft.ram_mib))
                return EXO_MACHINE_INVALID;
            seen |= 4;
        } else return EXO_MACHINE_INVALID;
    }
    if (seen != 7) return EXO_MACHINE_INVALID;
    *out = draft;
    return EXO_MACHINE_DRAFT;
}
/* Representation limits only. This does not approve or allocate resources. */
enum exo_machine_edit_action {
    EXO_MACHINE_CPU_DOWN, EXO_MACHINE_CPU_UP,
    EXO_MACHINE_RAM_DOWN, EXO_MACHINE_RAM_UP
};
static inline int exo_machine_draft_adjust(struct exo_machine_profile_draft *d,
                                          enum exo_machine_edit_action action)
{
    if (!d || !d->vcpus || d->vcpus > 64 || !d->ram_mib || d->ram_mib > 65536)
        return 0;
    unsigned cpu = d->vcpus, ram = d->ram_mib;
    switch (action) {
    case EXO_MACHINE_CPU_DOWN: if (cpu > 1) --cpu; break;
    case EXO_MACHINE_CPU_UP: if (cpu < 64) ++cpu; break;
    case EXO_MACHINE_RAM_DOWN: ram = ram > 128 ? ram - 128 : 1; break;
    case EXO_MACHINE_RAM_UP: ram = ram <= 65536 - 128 ? ram + 128 : 65536; break;
    default: return 0;
    }
    if (cpu == d->vcpus && ram == d->ram_mib) return 0;
    d->vcpus = cpu;
    d->ram_mib = ram;
    return 1;
}
#endif
