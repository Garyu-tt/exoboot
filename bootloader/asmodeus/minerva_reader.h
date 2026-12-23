/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef ASMODEUS_MINERVA_READER_H
#define ASMODEUS_MINERVA_READER_H
#include "capability.h"
#include <mem/minerva.h>
#include <soc/hw_init.h>
#include <soc/t210.h>

struct as_minerva_view { const emc_table_t *table; };
static inline int as_minerva_read_point(void *ctx, size_t index, struct as_cap_point *out)
{
    const struct as_minerva_view *view = ctx;
    out->rate_khz = view->table[index].rate_khz;
    out->trained = view->table[index].trained;
    return 1;
}

/* Call only from the serialized boot owner after Minerva initialization and
 * before any handoff preparation. No native API is called outside that phase. */
static inline struct as_cap_memory as_minerva_read(enum as_cap_phase phase, int ready)
{
    if (phase != AS_CAP_PREBOOT || !ready)
        return (struct as_cap_memory){0};
    if (hw_get_chip_id() != GP_HIDREV_MAJOR_T210)
        return (struct as_cap_memory){0};
    struct as_minerva_view view = {minerva_get_mtc_table()};
    int count = minerva_get_mtc_table_entries();
    return as_cap_memory_snapshot(AS_CAP_ERISTA, phase, ready, count,
        view.table ? as_minerva_read_point : NULL, &view);
}
#endif
