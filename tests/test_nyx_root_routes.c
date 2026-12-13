/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../nyx/nyx_gui/frontend/registry/root_routes.h"
#include "../nyx/nyx_gui/frontend/widgets/menu_icons.h"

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
    /* Directional navigation is a pure proposal, not an activation. */
    unsigned transitions = 0;
    for (unsigned root = EXO_ROOT_HOME; root < EXO_PAGE_COUNT; ++root) {
        assert(exo_root_step(root, root, 0, -1, EXO_PAGE_COUNT) ==
               (root == EXO_ROOT_HOME ? root : root - 1));
        assert(exo_root_step(root, root, 0, 1, EXO_PAGE_COUNT) ==
               (root == EXO_ROOT_SETTINGS ? root : root + 1));
        assert(exo_root_step(root, root, -1, 0, EXO_PAGE_COUNT) == root);
        unsigned first = exo_root_step(root, root, 1, 0, EXO_PAGE_COUNT);
        assert(root == EXO_ROOT_HOME ? first == root : first < EXO_LEGACY_COUNT);
        assert(exo_root_for_page(first) == root);
        transitions += 4;
        for (unsigned child = 0; child < EXO_LEGACY_COUNT; ++child) {
            unsigned selected = exo_root_step(root, root, 1, 0, child);
            assert(selected == (exo_root_for_page(child) == root ? child : first));
            ++transitions;
            if (exo_root_for_page(child) != root) {
                assert(exo_root_step(root, child, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
                ++transitions;
                continue;
            }
            assert(exo_root_step(root, child, -1, 0, EXO_PAGE_COUNT) == root);
            assert(exo_root_step(root, child, 1, 0, EXO_PAGE_COUNT) == child);
            unsigned next = exo_root_step(root, child, 0, 1, EXO_PAGE_COUNT);
            unsigned prev = exo_root_step(root, child, 0, -1, EXO_PAGE_COUNT);
            assert(exo_root_for_page(next) == root && exo_root_for_page(prev) == root);
            if (next != child) assert(exo_root_step(root, next, 0, -1, EXO_PAGE_COUNT) == child);
            if (prev != child) assert(exo_root_step(root, prev, 0, 1, EXO_PAGE_COUNT) == child);
            transitions += 4;
        }
    }
    assert(exo_root_step(EXO_ROOT_BOOT, EXO_ROOT_DEVICE, 1, 0, EXO_PAGE_COUNT) == EXO_ROOT_DEVICE);
    assert(exo_root_step(EXO_ROOT_HOME, EXO_PAGE_COUNT, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_step(EXO_ROOT_HOME, EXO_ROOT_HOME, 1, 1, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_step(EXO_ROOT_HOME, EXO_ROOT_HOME, 0, 0, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_step(EXO_ROOT_HOME, EXO_ROOT_HOME, 2, 0, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_step(EXO_ROOT_DEVICE, EXO_PAGE_HARDWARE, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_TOOLS);
    assert(exo_root_step(EXO_ROOT_DEVICE, EXO_PAGE_TOOLS, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_DIAGNOSTICS);
    assert(exo_root_step(EXO_ROOT_DEVICE, EXO_PAGE_DIAGNOSTICS, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_POWER);
    assert(exo_root_step(EXO_ROOT_DEVICE, EXO_PAGE_POWER, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_POWER);
    printf("PASS: five roots, twelve stable legacy routes, no Home actions; %u directional cases plus boundaries\n", transitions);
    unsigned segments = 0;
    for (unsigned id = 0; id < EXO_PAGE_COUNT; ++id) {
        const struct exo_menu_icon *icon = exo_menu_icon_for(id);
        assert(icon && icon->key && *icon->key);
        assert(icon->count > 0 && icon->count <= sizeof(icon->lines) / sizeof(icon->lines[0]));
        for (unsigned j = 0; j < id; ++j)
            assert(strcmp(icon->key, exo_menu_icon_for(j)->key));
        for (unsigned j = 0; j < icon->count; ++j) {
            const struct exo_icon_segment *s = &icon->lines[j];
            assert(s->x1 >= 2 && s->x1 <= 22 && s->x2 >= 2 && s->x2 <= 22);
            assert(s->y1 >= 2 && s->y1 <= 22 && s->y2 >= 2 && s->y2 <= 22);
            assert(s->x1 != s->x2 || s->y1 != s->y2);
            ++segments;
        }
    }
    assert(!exo_menu_icon_for(EXO_PAGE_COUNT));
    assert(!exo_menu_icon_for(~0u));
    printf("PASS: %u menu icons, %u bounded vector segments, unique keys\n", (unsigned)EXO_PAGE_COUNT, segments);
    return 0;
}
