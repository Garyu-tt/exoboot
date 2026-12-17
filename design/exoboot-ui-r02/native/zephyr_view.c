/* SPDX-License-Identifier: GPL-2.0-only */
#include "zephyr_view.h"
#include <string.h>

const char *exo_zp_group_title(unsigned group)
{
    static const char *const titles[EXO_ZP_GROUP_COUNT] = {
        "System", "Modules", "Connections", "Settings"
    };
    return group < EXO_ZP_GROUP_COUNT ? titles[group] : NULL;
}
static unsigned find_module(const struct exo_zs_registry *registry, const char *key)
{
    if (!registry || registry->count > EXO_ZS_MAX_MODULES) return EXO_ZS_NONE;
    for (unsigned i = 0; i < registry->count; ++i)
        if (registry->modules[i] && registry->modules[i]->key &&
            !strcmp(registry->modules[i]->key, key)) return i;
    return EXO_ZS_NONE;
}
static int member(const struct exo_zs_module *module, unsigned group)
{
    if (!module || !module->key) return 0;
    if (group == EXO_ZP_SYSTEM || group == EXO_ZP_SETTINGS)
        return !strcmp(module->key, "system");
    if (group == EXO_ZP_MODULES)
        /* All registered extensions remain discoverable without editing
         * global navigation. Core groups and a recursive Exoboot alias do
         * not become duplicate entries in Modules. */
        return strcmp(module->key, "system") && strcmp(module->key, "connectivity") &&
               strcmp(module->key, "meapi") && strcmp(module->key, "exoboot");
    if (group == EXO_ZP_CONNECTIONS)
        return !strcmp(module->key, "connectivity") || !strcmp(module->key, "meapi");
    return 0;
}
static int folder_member(unsigned group, unsigned folder)
{
    if (folder >= EXO_ZS_SECTIONS) return 0;
    if (group == EXO_ZP_SYSTEM) return folder == 0 || folder == 1 || folder == 3;
    if (group == EXO_ZP_SETTINGS) return folder == 2 || folder == 4;
    return group == EXO_ZP_MODULES || group == EXO_ZP_CONNECTIONS;
}
int exo_zp_select_group(const struct exo_zs_registry *registry,
    struct exo_zs_nav *nav, unsigned *group, unsigned selected)
{
    if (!registry || registry->count > EXO_ZS_MAX_MODULES || !nav || !group ||
        selected >= EXO_ZP_GROUP_COUNT) return -1;
    struct exo_zs_nav next = {EXO_ZS_NONE, EXO_ZS_NONE};
    if (selected == EXO_ZP_SYSTEM || selected == EXO_ZP_SETTINGS)
        next.module = find_module(registry, "system");
    *nav = next; *group = selected;
    return 0;
}
static void append(struct exo_zp_page *out, unsigned page, struct exo_zp_item item)
{
    unsigned index = out->total++;
    if (index / EXO_ZP_ROWS == page && out->count < EXO_ZP_ROWS)
        out->items[out->count++] = item;
}
int exo_zp_page(const struct exo_zs_registry *registry,
    const struct exo_zs_nav *nav, unsigned group, unsigned page,
    struct exo_zp_page *out)
{
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    if (!registry || registry->count > EXO_ZS_MAX_MODULES || !nav ||
        group >= EXO_ZP_GROUP_COUNT || page >= EXO_ZS_MAX_LEAVES) return -1;
    out->title = exo_zp_group_title(group); out->page = page;
    if (nav->module == EXO_ZS_NONE) {
        if (nav->section != EXO_ZS_NONE) return -1;
        for (unsigned i = 0; i < registry->count; ++i) {
            const struct exo_zs_module *module = registry->modules[i];
            if (member(module, group))
                append(out, page, (struct exo_zp_item){EXO_ZP_MODULE, i,
                       EXO_ZS_NONE, EXO_ZS_NONE, module->title});
        }
    } else {
        if (nav->module >= registry->count) return -1;
        const struct exo_zs_module *module = registry->modules[nav->module];
        if (!member(module, group)) return -1;
        out->title = module->title;
        if (nav->section == EXO_ZS_NONE) {
            for (unsigned i = 0; i < EXO_ZS_SECTIONS; ++i)
                if (folder_member(group, i))
                    append(out, page, (struct exo_zp_item){EXO_ZP_FOLDER,
                           nav->module, i, EXO_ZS_NONE, module->sections[i].title});
        } else {
            if (!folder_member(group, nav->section)) return -1;
            const struct exo_zs_section *section = &module->sections[nav->section];
            if (section->count > EXO_ZS_MAX_LEAVES || (section->count && !section->leaves))
                return -1;
            out->title = section->title;
            for (unsigned i = 0; i < section->count; ++i)
                append(out, page, (struct exo_zp_item){EXO_ZP_ACTION,
                       nav->module, nav->section, section->leaves[i].action,
                       section->leaves[i].title});
        }
    }
    /* Reject an obsolete page instead of silently selecting a different
     * row after provider replacement. The caller can explicitly reset it. */
    if (page && page * EXO_ZP_ROWS >= out->total) {
        memset(out, 0, sizeof(*out)); return -1;
    }
    return 0;
}
int exo_zp_select(const struct exo_zs_registry *registry,
    struct exo_zs_nav *nav, unsigned group, unsigned page, unsigned row,
    unsigned *action)
{
    if (action) *action = EXO_ZS_NONE;
    if (!nav || !action) return -1;
    struct exo_zp_page view;
    if (exo_zp_page(registry, nav, group, page, &view) || row >= view.count) return -1;
    const struct exo_zp_item *item = &view.items[row];
    if (item->kind == EXO_ZP_MODULE) return exo_zs_select(registry, nav, item->module);
    if (item->kind == EXO_ZP_FOLDER) return exo_zs_folder(registry, nav, item->folder);
    if (item->kind != EXO_ZP_ACTION) return -1;
    *action = item->action;
    return 1;
}
int exo_zp_back(struct exo_zs_nav *nav, unsigned group)
{
    if (!nav || group >= EXO_ZP_GROUP_COUNT) return -1;
    if (nav->section != EXO_ZS_NONE) { nav->section = EXO_ZS_NONE; return 1; }
    if ((group == EXO_ZP_MODULES || group == EXO_ZP_CONNECTIONS) &&
        nav->module != EXO_ZS_NONE) { exo_zs_reset(nav); return 1; }
    return 0;
}
struct exo_zs_rect exo_zp_drawer_rect(unsigned width, unsigned height)
{
    unsigned top = height < 32 ? height : 32;
    unsigned available = height - top;
    unsigned drawer = available < 476 ? available : 476;
    return (struct exo_zs_rect){0, top, width, drawer};
}
int exo_zp_runtime_page(const struct exo_zr *runtime, unsigned group,
    unsigned page, struct exo_zp_page *out, struct exo_zs_rect *rect)
{
    if (out) memset(out, 0, sizeof(*out));
    if (rect) memset(rect, 0, sizeof(*rect));
    if (!runtime || !out || !rect || !runtime->enabled || !runtime->visible ||
        (runtime->context != EXO_ZCTX_GUEST && runtime->context != EXO_ZCTX_NATIVE_OS) ||
        !runtime->rect.width || !runtime->rect.height) return -1;
    if (exo_zp_page(&runtime->registry, &runtime->nav, group, page, out)) return -1;
    *rect = runtime->rect;
    return 0;
}
