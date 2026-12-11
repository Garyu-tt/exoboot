/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WIZARD_H
#define EXO_WIZARD_H
#include "modal.h"
#include <exo_ui_theme.h>

/* Presentation of an existing native workflow step, not a new state machine.
 * Step count is chosen by the caller, including optional native stages. */
static inline lv_obj_t *exo_wizard_create(lv_coord_t width, const char *stage)
{
    lv_obj_t *mbox = exo_modal_create(width);
    lv_mbox_set_text(mbox, stage);
    return mbox;
}
static inline void exo_wizard_present(lv_obj_t *mbox)
{
    exo_modal_present(mbox);
}
#endif
