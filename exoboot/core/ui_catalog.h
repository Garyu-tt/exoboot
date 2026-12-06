/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_UI_CATALOG_H
#define EXO_UI_CATALOG_H
#include <stddef.h>
/* UI service inventory, not actual Nyx action bindings. Classic Nyx is
 * always present; experimental entries must be explicitly enabled by
 * the eventual service registry, never shown as working by default. */
enum exo_ui_tab { EXO_SYSTEMS, EXO_IMAGES, EXO_HARDWARE, EXO_SKRILLEX, EXO_TOOLS };
enum exo_ui_kind { EXO_CLASSIC, EXO_EXPERIMENTAL };
struct exo_ui_action { const char *id, *label; enum exo_ui_tab tab; enum exo_ui_kind kind; };
static const struct exo_ui_action exo_ui_actions[] = {
    {"classic","Classic Nyx",EXO_TOOLS,EXO_CLASSIC},
    {"launch","Launch / More configs",EXO_SYSTEMS,EXO_CLASSIC},
    {"payloads","Payloads",EXO_SYSTEMS,EXO_CLASSIC},
    {"emummc","emuMMC manager",EXO_IMAGES,EXO_CLASSIC},
    {"backup","eMMC / emuMMC backup",EXO_TOOLS,EXO_CLASSIC},
    {"restore","eMMC / emuMMC restore",EXO_TOOLS,EXO_CLASSIC},
    {"partition","SD partition manager",EXO_IMAGES,EXO_CLASSIC},
    {"flash","Android / Linux flasher",EXO_IMAGES,EXO_CLASSIC},
    {"ums","USB mass storage",EXO_TOOLS,EXO_CLASSIC},
    {"hid","USB gamepad",EXO_TOOLS,EXO_CLASSIC},
    {"info","Hardware information",EXO_HARDWARE,EXO_CLASSIC},
    {"benchmark","SD / eMMC benchmarks",EXO_HARDWARE,EXO_CLASSIC},
    {"archive","Archive bit fixer",EXO_TOOLS,EXO_CLASSIC},
    {"touch","Touch calibration",EXO_HARDWARE,EXO_CLASSIC},
    {"autorcm","AutoRCM tool",EXO_TOOLS,EXO_CLASSIC},
    {"settings","Nyx / boot options",EXO_TOOLS,EXO_CLASSIC},
    {"install","Install OS",EXO_IMAGES,EXO_EXPERIMENTAL},
    {"disks","Virtual disks",EXO_IMAGES,EXO_EXPERIMENTAL},
    {"machine","Virtual machine settings",EXO_SKRILLEX,EXO_EXPERIMENTAL},
    {"remote","Remote KVM",EXO_TOOLS,EXO_EXPERIMENTAL},
    {"bmc","Optional BMC",EXO_HARDWARE,EXO_EXPERIMENTAL}
};
#define EXO_UI_ACTION_COUNT (sizeof exo_ui_actions/sizeof exo_ui_actions[0])
#endif
