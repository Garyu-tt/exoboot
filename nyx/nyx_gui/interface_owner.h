/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NYX_INTERFACE_OWNER_H
#define EXO_NYX_INTERFACE_OWNER_H
#include "../../exoboot/interface/catalog.h"
#include "../../exoboot/interface/theme.h"
#include <libs/fatfs/ff.h>

/* All calls belong to Nyx's cooperative frontend thread. There is one owner,
 * registry and router; neither the transport nor a renderer copies authority. */
exui_result exo_interface_init(void);
int exo_interface_ready(void);
exui_registry *exo_interface_registry(void);
exui_router *exo_interface_router(void);
const exui_access *exo_interface_access(void);
const exui_theme_snapshot *exo_interface_theme_snapshot(void);
uint32_t exo_interface_theme_rgb(unsigned field);
void exo_interface_attach_renderer(void (*apply)(const exui_theme_values *));
/* The live frontend supplies its reload/busy admission separately from the
 * power guard. Staged settings must not prevent the next versioned edit. */
void exo_interface_set_write_gate(int (*allowed)(void));
void exo_interface_tick(void);

/* Boot parser staging and durable writer only. The encoded record and legacy
 * fields are written by the existing single nyx.ini commit transaction. */
void exo_interface_config_reset(void);
void exo_interface_config_read(const char *hex);
int exo_interface_config_write(FIL *);

/* Existing console editor is a local owner client, using the same CAS/event
 * operations as the authenticated remote editor. No reload is required. */
exui_result exo_interface_editor_begin(void);
exui_result exo_interface_editor_legacy(uint32_t background,uint32_t hue);
exui_result exo_interface_editor_finish(exui_theme_operation);
exui_result exo_interface_editor_restore(void);

#endif
