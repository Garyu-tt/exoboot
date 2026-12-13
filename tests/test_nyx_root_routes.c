/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/registry/root_routes.h"

_Static_assert(EXO_PAGE_ABOUT == 0 && EXO_PAGE_BOOT == 1 &&
    EXO_PAGE_TOOLS == 2 && EXO_PAGE_HARDWARE == 3 &&
    EXO_PAGE_SETUP == 4 && EXO_PAGE_VIRTUAL == 5 &&
    EXO_PAGE_USB == 6 && EXO_PAGE_MANAGEMENT == 7 &&
    EXO_PAGE_MAINTENANCE == 8 && EXO_PAGE_DIAGNOSTICS == 9 &&
    EXO_PAGE_SECURITY == 10 && EXO_PAGE_POWER == 11, "legacy ABI");
_Static_assert(EXO_ROOT_HOME == 12 && EXO_PAGE_COUNT == 17, "root ABI");

int main(void)
{
    unsigned roots[EXO_PAGE_COUNT] = {0};
    unsigned children[EXO_LEGACY_COUNT] = {0};
    unsigned per_root[EXO_PAGE_COUNT] = {0};
    unsigned root_count = 0, child_count = 0;
#define CHECK_ROOT(id, name, description) do { \
    assert((id) >= EXO_ROOT_HOME && (id) < EXO_PAGE_COUNT); \
    assert(++roots[id] == 1); \
    assert(exo_root_for_page(id) == (id)); \
    assert(sizeof(name) > 1 && sizeof(description) > 1); \
    ++root_count; \
} while (0);
    EXO_ROOT_ROUTES(CHECK_ROOT)
#undef CHECK_ROOT
#define CHECK_CHILD(root, id, name, description) do { \
    assert((unsigned)(id) < (unsigned)EXO_LEGACY_COUNT && roots[root]); \
    assert(++children[id] == 1); \
    assert(exo_root_for_page(id) == (root)); \
    assert((root) != EXO_ROOT_HOME); \
    assert(sizeof(name) > 1 && sizeof(description) > 1); \
    ++per_root[root]; ++child_count; \
} while (0);
    EXO_CHILD_ROUTES(CHECK_CHILD)
#undef CHECK_CHILD
    assert(root_count == 5 && child_count == 12);
    for (unsigned i = 0; i < EXO_LEGACY_COUNT; ++i) assert(children[i] == 1);
    assert(per_root[EXO_ROOT_HOME] == 0);
    assert(per_root[EXO_ROOT_BOOT] == 2);
    assert(per_root[EXO_ROOT_DEVICE] == 4);
    assert(per_root[EXO_ROOT_CONNECTIONS] == 2);
    assert(per_root[EXO_ROOT_SETTINGS] == 4);
    assert(exo_root_for_page(EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_for_page(~0u) == EXO_PAGE_COUNT);
    puts("PASS: five roots, twelve stable legacy routes, no Home actions");
    return 0;
}
