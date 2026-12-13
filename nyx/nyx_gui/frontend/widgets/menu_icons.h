/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MENU_ICONS_H
#define EXO_MENU_ICONS_H
#include "../registry/root_routes.h"

/* Renderer-independent 24x24 line geometry. IDs are route IDs, not
 * localized names. This registry does not replace the Exoboot logo. */
struct exo_icon_segment { unsigned char x1, y1, x2, y2; };
struct exo_menu_icon { const char *key; unsigned count; struct exo_icon_segment lines[12]; };
#define S(a,b,c,d) {a,b,c,d}
static const struct exo_menu_icon exo_menu_icons[EXO_PAGE_COUNT] = {
    [EXO_ROOT_HOME] = {"home",8,{S(3,11,12,3),S(12,3,21,11),S(5,10,5,21),S(19,10,19,21),S(5,21,19,21),S(10,21,10,15),S(10,15,14,15),S(14,15,14,21)}},
    [EXO_ROOT_BOOT] = {"boot",6,{S(5,5,19,12),S(19,12,5,19),S(5,19,5,5),S(3,22,21,22),S(9,12,13,12),S(11,10,11,14)}},
    [EXO_ROOT_DEVICE] = {"device",8,{S(5,5,19,5),S(19,5,19,19),S(19,19,5,19),S(5,19,5,5),S(9,2,9,5),S(15,2,15,5),S(9,19,9,22),S(15,19,15,22)}},
    [EXO_ROOT_CONNECTIONS] = {"connections",7,{S(3,4,21,4),S(21,4,21,9),S(21,9,3,9),S(3,9,3,4),S(12,9,12,20),S(5,20,19,20),S(5,17,5,20)}},
    [EXO_ROOT_SETTINGS] = {"settings",9,{S(3,5,21,5),S(3,12,21,12),S(3,19,21,19),S(8,2,8,8),S(16,9,16,15),S(10,16,10,22),S(7,3,9,3),S(15,10,17,10),S(9,17,11,17)}},
    [EXO_PAGE_ABOUT] = {"about",9,{S(7,3,17,3),S(17,3,21,7),S(21,7,21,17),S(21,17,17,21),S(17,21,7,21),S(7,21,3,17),S(3,17,3,7),S(3,7,7,3),S(12,10,12,17)}},
    [EXO_PAGE_BOOT] = {"boot-manager",6,{S(4,4,20,4),S(20,4,20,20),S(20,20,4,20),S(4,20,4,4),S(9,9,16,12),S(16,12,9,15)}},
    [EXO_PAGE_TOOLS] = {"storage",7,{S(3,5,21,5),S(21,5,21,19),S(21,19,3,19),S(3,19,3,5),S(3,14,21,14),S(7,17,9,17),S(12,17,14,17)}},
    [EXO_PAGE_HARDWARE] = {"hardware",8,{S(5,5,19,5),S(19,5,19,19),S(19,19,5,19),S(5,19,5,5),S(2,9,5,9),S(2,15,5,15),S(19,9,22,9),S(19,15,22,15)}},
    [EXO_PAGE_SETUP] = {"setup",6,{S(3,5,21,5),S(3,12,21,12),S(3,19,21,19),S(7,2,7,8),S(16,9,16,15),S(11,16,11,22)}},
    [EXO_PAGE_VIRTUAL] = {"virtual",9,{S(12,3,21,8),S(21,8,21,17),S(21,17,12,22),S(12,22,3,17),S(3,17,3,8),S(3,8,12,3),S(3,8,12,13),S(12,13,21,8),S(12,13,12,22)}},
    [EXO_PAGE_USB] = {"usb",7,{S(12,3,12,21),S(9,6,12,3),S(12,3,15,6),S(12,15,5,15),S(5,15,5,9),S(12,18,19,18),S(19,18,19,12)}},
    [EXO_PAGE_MANAGEMENT] = {"remote",7,{S(3,4,21,4),S(21,4,21,16),S(21,16,3,16),S(3,16,3,4),S(12,16,12,21),S(7,21,17,21),S(7,9,17,9)}},
    [EXO_PAGE_MAINTENANCE] = {"maintenance",6,{S(4,20,15,9),S(15,9,15,4),S(15,4,21,4),S(21,4,21,10),S(21,10,16,10),S(16,10,5,21)}},
    [EXO_PAGE_DIAGNOSTICS] = {"diagnostics",6,{S(2,12,6,12),S(6,12,9,5),S(9,5,13,19),S(13,19,16,9),S(16,9,18,12),S(18,12,22,12)}},
    [EXO_PAGE_SECURITY] = {"security",6,{S(12,3,21,7),S(21,7,19,16),S(19,16,12,21),S(12,21,5,16),S(5,16,3,7),S(3,7,12,3)}},
    [EXO_PAGE_POWER] = {"power",7,{S(12,2,12,11),S(7,5,3,9),S(3,9,3,16),S(3,16,8,21),S(8,21,16,21),S(16,21,21,16),S(21,16,21,9)}}
};
#undef S
static inline const struct exo_menu_icon *exo_menu_icon_for(unsigned id)
{
    return id < EXO_PAGE_COUNT ? &exo_menu_icons[id] : 0;
}
#endif
