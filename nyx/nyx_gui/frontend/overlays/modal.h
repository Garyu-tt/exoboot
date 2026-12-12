/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MODAL_H
#define EXO_MODAL_H
#include <libs/lvgl/lvgl.h>

/* Create an owned screen-level scrim; callers keep native maps and callbacks.
 * nyx_mbox_action deletes the scrim and all its children. */
lv_obj_t *exo_modal_create(lv_coord_t width);
/* Call only after the native button matrix has been created. */
void exo_modal_present(lv_obj_t *mbox);
#endif
