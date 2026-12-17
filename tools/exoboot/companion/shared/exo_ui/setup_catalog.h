/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXUI_SETUP_CATALOG_H
#define EXUI_SETUP_CATALOG_H
#include "core.h"
#ifdef __cplusplus
extern "C" {
#endif
enum {
#define EXUI_SETUP(index,id,en,ru,help,section,row,kind,risk,value,min,max,step,action) EXUI_SETUP_##index,
#include "setup_catalog.inc"
#undef EXUI_SETUP
    EXUI_SETUP_COUNT
};
extern const char *const exui_setup_home_choices[4];
extern const char *const exui_setup_density_choices[2];
extern const char *const exui_setup_verify_choices[4];
extern const exui_module exui_setup_catalog;
exui_result exui_register_setup(exui_registry *);
#ifdef __cplusplus
}
#endif
#endif
