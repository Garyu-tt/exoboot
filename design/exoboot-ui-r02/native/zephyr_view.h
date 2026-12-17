/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ZEPHYR_PRESENTATION_H
#define EXO_ZEPHYR_PRESENTATION_H

#include "../../../exoboot/core/zephyr_runtime.h"

/* Four presentation groups do not change the provider contract: each
 * registered module still owns exactly EXO_ZS_SECTIONS (five) folders.
 * The existing registry/nav are borrowed; this layer owns no hardware,
 * capabilities, lifecycle, key chords or service state. */
enum exo_zp_group { EXO_ZP_SYSTEM, EXO_ZP_MODULES, EXO_ZP_CONNECTIONS,
                    EXO_ZP_SETTINGS, EXO_ZP_GROUP_COUNT };
enum exo_zp_kind { EXO_ZP_MODULE, EXO_ZP_FOLDER, EXO_ZP_ACTION };
enum { EXO_ZP_ROWS = 5 };
struct exo_zp_item {
    enum exo_zp_kind kind;
    unsigned module, folder, action;
    const char *title;
};
struct exo_zp_page {
    struct exo_zp_item items[EXO_ZP_ROWS];
    unsigned count, total, page;
    const char *title;
};

const char *exo_zp_group_title(unsigned group);
/* Explicit selection changes navigation only. Missing providers produce
 * an empty page, never a substitute provider or a guessed action. */
int exo_zp_select_group(const struct exo_zs_registry *registry,
    struct exo_zs_nav *nav, unsigned *group, unsigned selected);
int exo_zp_page(const struct exo_zs_registry *registry,
    const struct exo_zs_nav *nav, unsigned group, unsigned page,
    struct exo_zp_page *out);
/* Return 1 with an existing opaque action ID, 0 for navigation, -1 for
 * invalid/stale input. The caller alone decides whether it may dispatch. */
int exo_zp_select(const struct exo_zs_registry *registry,
    struct exo_zs_nav *nav, unsigned group, unsigned page, unsigned row,
    unsigned *action);
int exo_zp_back(struct exo_zs_nav *nav, unsigned group);

/* Native boot drawer geometry is separate from the OS-only runtime. */
struct exo_zs_rect exo_zp_drawer_rect(unsigned width, unsigned height);
/* A runtime renderer can use this view only for an already visible,
 * enabled OS runtime. It keeps exo_zr's Capture+HOME and right-third rect.
 * There is still no installed OS input/scanout binding in this branch. */
int exo_zp_runtime_page(const struct exo_zr *runtime, unsigned group,
    unsigned page, struct exo_zp_page *out, struct exo_zs_rect *rect);

#endif
