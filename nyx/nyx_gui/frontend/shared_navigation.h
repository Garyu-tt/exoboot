/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FRONTEND_SHARED_NAVIGATION_H
#define EXO_FRONTEND_SHARED_NAVIGATION_H
#include <libs/lvgl/lvgl.h>
#include "../interface_owner.h"

/* Presentation hooks only. The owner supplies the sole registry/router/access;
 * this adapter neither constructs another runtime nor changes a parameter. */
typedef struct {
    bool (*admit)(void);
    bool (*live)(lv_obj_t *);
    lv_obj_t *(*icon)(lv_obj_t *,unsigned,int,int);
    void (*icon_update)(lv_obj_t *,unsigned);
    void (*show_legacy)(unsigned);
    bool (*reveal_feature)(const char *);
    lv_res_t (*open_theme)(lv_obj_t *);
} exo_shared_nav_hooks;

bool exo_shared_nav_attach(lv_obj_t *screen,lv_obj_t *tabs,
                           lv_obj_t *const *legacy_pages,unsigned page_count,
                           const exo_shared_nav_hooks *);
bool exo_shared_nav_active(void);
void exo_shared_nav_observe_legacy(unsigned page);
void exo_shared_nav_tick(void);
void exo_shared_nav_palette_changed(void);
bool exo_shared_nav_open_legacy(unsigned page);
unsigned exo_shared_nav_legacy(void);
exui_rect exo_shared_nav_detail_bounds(void);
lv_obj_t *exo_shared_nav_back_target(void);
lv_obj_t *exo_shared_nav_root_target(void);
bool exo_shared_nav_owns(lv_obj_t *);
bool exo_shared_nav_move(lv_obj_t *current,int dx,int dy,lv_obj_t **target);
bool exo_shared_nav_focus(lv_obj_t *target);
bool exo_shared_nav_stick_scope(void);
void exo_shared_nav_scroll(int x,int y);

#endif
