/* SPDX-License-Identifier: GPL-2.0-only
 * Native host checks for the common registry, route lifecycle and theme owner.
 * No USB, display, device, filesystem or operating-system provider is opened.
 */
#include "core.h"
#include "catalog.h"
#include "theme.h"
#include "wire.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static unsigned checks;
#define CHECK(condition) do { ++checks; if (!(condition)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); return 0; \
} } while (0)

struct owner_fixture {
    int64_t number;
    exui_version version;
    unsigned reads, writes;
    exui_result read_failure, write_failure;
    int bad_read, bad_write;
};

static exui_result owner_read(void *context, const exui_feature *feature,
    exui_value *value, exui_version *version)
{
    struct owner_fixture *owner = context;
    ++owner->reads;
    if (strcmp(feature->owner, "test.owner")) return EXUI_PERMISSION;
    memset(value, 0, sizeof(*value));
    value->type = EXUI_INT;
    value->number = owner->bad_read ? INT64_MAX : owner->number;
    *version = owner->version;
    return owner->read_failure;
}

static exui_result owner_change(void *context, const exui_feature *feature,
    const exui_change *change, exui_version *version)
{
    struct owner_fixture *owner = context;
    ++owner->writes;
    if (strcmp(feature->owner, "test.owner")) return EXUI_PERMISSION;
    if (change->expected.epoch != owner->version.epoch) return EXUI_STALE_SESSION;
    if (change->expected.revision != owner->version.revision) return EXUI_CONFLICT;
    if (owner->write_failure != EXUI_OK) {
        *version = owner->version; /* The public wrapper must clear error output. */
        return owner->write_failure;
    }
    owner->number = change->value.number;
    ++owner->version.revision;
    *version = owner->version;
    if (owner->bad_write == 1) version->epoch = 0;
    if (owner->bad_write == 2) version->revision = 0;
    return EXUI_OK;
}

static const exui_feature feature_template = {
    "test.setting", "test.owner", EXUI_INT, EXUI_CONFIG,
    {-10, 10, 2, NULL, 0, 0}, EXUI_ENV_ALL, 0x100,
    EXUI_PERM_READ, EXUI_PERM_CONFIGURE, 1, 0,
    {"Setting", "Параметр", "Fixture owner", "Тестовый владелец", EXUI_SLIDER, 0, ""}
};

static int registry_tests(void)
{
    exui_registry registry;
    exui_registry_init(&registry);
    CHECK(exui_register_platform(&registry) == EXUI_OK);
    const exui_route *roots[EXUI_VISIBLE_ITEMS];
    size_t total = 0;
    CHECK(exui_children(&registry, "exoboot", 0, roots, 5, &total) == 5 && total == 5);
    CHECK(!strcmp(roots[0]->id, "exoboot/home") && !strcmp(roots[4]->id, "exoboot/settings"));
    CHECK(exui_children(&registry, "zephyr", 0, roots, 5, &total) == 5 && total == 5);
    CHECK(!strcmp(roots[3]->id, "zephyr/exoboot") && (roots[3]->flags & EXUI_ROUTE_ALIAS));
    CHECK(exui_children(&registry, "zephyr", SIZE_MAX, roots, 5, &total) == 0 && total == 0);
    exui_registry before = registry;
    CHECK(exui_register_platform(&registry) == EXUI_DUPLICATE);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    static const exui_route sixth_root = {
        "zephyr/extra-root", "zephyr", "zephyr", NULL, NULL,
        "Extra root", "Лишний раздел", 0, EXUI_ROUTE_FOLDER | EXUI_ROUTE_SECTION,
        -1, EXUI_VIEW_FOLDER
    };
    static const exui_module extra_root_module = {
        "test.extra-root", NULL, 0, &sixth_root, 1, NULL, 0
    };
    CHECK(exui_register(&registry, &extra_root_module) != EXUI_OK);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));

    exui_feature feature = feature_template;
    exui_module module = {"test.module", &feature, 1, NULL, 0, NULL, 0};
    feature.type = (exui_type)-1;
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    feature = feature_template;
    feature.view.control = (exui_control)-1;
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    feature = feature_template;
    feature.id = "test//broken";
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    feature = feature_template;
    const char *dependencies[] = {"unregistered.module"};
    module.dependencies = dependencies; module.dependency_count = 1;
    CHECK(exui_register(&registry, &module) == EXUI_UNAVAILABLE);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    module.dependencies = NULL; module.dependency_count = 0;
    CHECK(exui_register(&registry, &module) == EXUI_OK);

    struct owner_fixture owner = {0, {123, 1}, 0, 0, EXUI_OK, EXUI_OK, 0, 0};
    exui_provider binding = {"test.owner", &owner, owner_read, owner_change};
    CHECK(exui_bind(&registry, &binding) == EXUI_OK);
    CHECK(exui_bind(&registry, &binding) == EXUI_DUPLICATE);
    exui_access access = {EXUI_ENV_OS, 0x100, EXUI_PERM_READ | EXUI_PERM_CONFIGURE, 71, 1};
    exui_value value;
    exui_version version;
    CHECK(exui_read(&registry, "test.setting", &access, &value, &version) == EXUI_OK);
    CHECK(value.number == 0 && version.epoch == 123 && version.revision == 1 && owner.reads == 1);
    exui_change change = {{EXUI_INT, 4, {0}}, owner.version, 20, 1};
    access.os_running = 0;
    CHECK(exui_change_value(&registry, "test.setting", &access, &change, &version) == EXUI_OS_REQUIRED);
    access.os_running = 1; access.capabilities = 0;
    CHECK(exui_change_value(&registry, "test.setting", &access, &change, &version) == EXUI_UNAVAILABLE);
    access.capabilities = 0x100; access.permissions = EXUI_PERM_READ;
    CHECK(exui_change_value(&registry, "test.setting", &access, &change, &version) == EXUI_PERMISSION);
    access.permissions |= EXUI_PERM_CONFIGURE;
    change.value.number = 3;
    CHECK(exui_change_value(&registry, "test.setting", &access, &change, &version) == EXUI_INVALID);
    CHECK(owner.writes == 0 && owner.number == 0);
    change.value.number = 4;
    CHECK(exui_change_value(&registry, "test.setting", &access, &change, &version) == EXUI_OK);
    CHECK(owner.writes == 1 && owner.number == 4 && version.revision == 2);
    ++change.request_id;
    CHECK(exui_change_value(&registry, "test.setting", &access, &change, &version) == EXUI_CONFLICT);
    CHECK(owner.writes == 2 && owner.number == 4);
    change.expected = owner.version; change.value.number = 6;
    owner.write_failure = EXUI_IO;
    CHECK(exui_change_value(&registry, "test.setting", &access, &change, &version) == EXUI_IO);
    CHECK(owner.writes == 3 && owner.number == 4 && owner.version.revision == 2);
    CHECK(!version.epoch && !version.revision);
    owner.write_failure = EXUI_OK; owner.bad_write = 1;
    CHECK(exui_change_value(&registry, "test.setting", &access, &change, &version) == EXUI_INVALID);
    CHECK(!version.epoch && !version.revision);
    /* Invalid success metadata must not cause a second write or an attempted undo. */
    CHECK(owner.writes == 4 && owner.number == 6 && owner.version.revision == 3);
    owner.bad_write = 2; change.expected = owner.version; change.value.number = 8;
    CHECK(exui_change_value(&registry, "test.setting", &access, &change, &version) == EXUI_INVALID);
    CHECK(!version.epoch && !version.revision);
    CHECK(owner.writes == 5 && owner.number == 8 && owner.version.revision == 4);
    owner.read_failure = EXUI_IO;
    CHECK(exui_read(&registry, "test.setting", &access, &value, &version) == EXUI_IO);
    CHECK(value.number == 0 && !version.epoch && !version.revision);
    owner.read_failure = EXUI_OK; owner.bad_read = 1;
    CHECK(exui_read(&registry, "test.setting", &access, &value, &version) == EXUI_INVALID);
    CHECK(value.number == 0 && !version.epoch && !version.revision);

    feature.validation.minimum = INT64_MIN; feature.validation.maximum = INT64_MAX;
    feature.validation.step = 2;
    value.type = EXUI_INT; value.number = INT64_MIN;
    CHECK(exui_validate(&feature, &value) == EXUI_OK);
    value.number = INT64_MAX;
    CHECK(exui_validate(&feature, &value) == EXUI_INVALID);
    value.number = INT64_MAX - 1;
    CHECK(exui_validate(&feature, &value) == EXUI_OK);
    return 1;
}

static int registry_admission_tests(void)
{
    exui_registry registry;
    exui_registry_init(&registry);
    CHECK(exui_register_platform(&registry) == EXUI_OK);
    exui_registry before = registry;
    exui_route aliases[2] = {
        {"fixture/alias-a", "zephyr/modules", "zephyr", "fixture/alias-b", NULL,
            "A", "A", 0, EXUI_ROUTE_ALIAS, -1, EXUI_VIEW_FOLDER},
        {"fixture/alias-b", "zephyr/modules", "zephyr", "fixture/alias-a", NULL,
            "B", "B", 0, EXUI_ROUTE_ALIAS, -1, EXUI_VIEW_FOLDER}
    };
    exui_module module = {"fixture.routes", NULL, 0, aliases, 2, NULL, 0};
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    aliases[1].target = "fixture/not-registered";
    CHECK(exui_register(&registry, &module) == EXUI_NOT_FOUND);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    /* Forward alias chains are valid, including a leaf in another context. */
    aliases[1].target = "exoboot/device/hardware";
    exui_registry accepted = registry;
    CHECK(exui_register(&accepted, &module) == EXUI_OK);
    exui_router router;
    exui_router_init(&router);
    CHECK(exui_open(&router, &accepted, "fixture/alias-a") == EXUI_OK);
    CHECK(!strcmp(exui_current(&router, &accepted)->id, "exoboot/device/hardware"));

    /* A sixth section cannot hide under a different context's parent. */
    exui_route spoofed[2] = {
        {"fixture-context", NULL, "fixture-context", NULL, NULL,
            "Fixture", "Тест", 0, EXUI_ROUTE_CONTEXT, -1, EXUI_VIEW_FOLDER},
        {"fixture-context/hidden", "fixture-context", "zephyr", NULL, NULL,
            "Hidden section", "Скрытый раздел", 0, EXUI_ROUTE_SECTION, -1, EXUI_VIEW_FOLDER}
    };
    module.routes = spoofed;
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));

    exui_route child = {"fixture/leaf", "zephyr/modules", "fixture/missing", NULL, NULL,
        "Leaf", "Элемент", 0, 0, -1, EXUI_VIEW_FOLDER};
    module.routes = &child; module.route_count = 1;
    CHECK(exui_register(&registry, &module) == EXUI_NOT_FOUND);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    child.context = "zephyr"; child.flags = EXUI_ROUTE_CONTEXT;
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    child.context = child.id; /* A context must also be parentless. */
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    child.context = "zephyr"; child.flags = EXUI_ROUTE_SECTION;
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    child.parent = "zephyr"; child.flags = 0;
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    child.parent = "zephyr/exoboot";
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));

    aliases[0].flags = aliases[1].flags = EXUI_ROUTE_FOLDER;
    aliases[0].target = aliases[1].target = NULL;
    aliases[0].parent = aliases[1].id; aliases[1].parent = aliases[0].id;
    module.routes = aliases; module.route_count = 2;
    CHECK(exui_register(&registry, &module) == EXUI_INVALID);
    CHECK(!memcmp(&registry, &before, sizeof(registry)));
    return 1;
}

static int router_tests(void)
{
    exui_registry registry;
    exui_registry_init(&registry);
    CHECK(exui_register_platform(&registry) == EXUI_OK);
    exui_router router;
    exui_router_init(&router);
    CHECK(exui_open(&router, &registry, "exoboot/boot/slots") == EXUI_OK);
    exui_current_view(&router)->scroll_y = 73;
    exui_current_view(&router)->focus_region = 2;
    CHECK(exui_open(&router, &registry, "exoboot/system/zephyr") == EXUI_OK);
    CHECK(!strcmp(exui_current(&router, &registry)->id, "zephyr/system"));
    CHECK(exui_open(&router, &registry, "zephyr/system/audio") == EXUI_OK);
    exui_current_view(&router)->scroll_y = 21;
    for (unsigned i = 0; i < 100; ++i) {
        CHECK(exui_open(&router, &registry, "zephyr/exoboot") == EXUI_OK);
        CHECK(!strcmp(exui_current(&router, &registry)->id, "exoboot/boot/slots"));
        CHECK(exui_current_view(&router)->scroll_y == 73);
        CHECK(exui_open(&router, &registry, "exoboot/system/zephyr") == EXUI_OK);
        CHECK(!strcmp(exui_current(&router, &registry)->id, "zephyr/system/audio"));
        CHECK(exui_current_view(&router)->scroll_y == 21);
        CHECK(router.history_count <= 3 && router.view_count == 3);
    }
    CHECK(exui_navigate(&router, &registry, (exui_input_intent)-1) == EXUI_INVALID);
    CHECK(exui_open(&router, &registry, "exoboot/system") == EXUI_OK);
    CHECK(exui_open(&router, &registry, "exoboot/system/theme") == EXUI_OK);
    CHECK(exui_back(&router, &registry) == EXUI_OK);
    CHECK(!strcmp(exui_current(&router, &registry)->id, "exoboot/system"));
    CHECK(exui_open(&router, &registry, "exoboot/system/zephyr") == EXUI_OK);
    CHECK(exui_open(&router, &registry, "zephyr/exoboot") == EXUI_OK);
    CHECK(!strcmp(exui_current(&router, &registry)->id, "exoboot/system"));

    uint8_t serialized[16384];
    size_t size = 0;
    CHECK(exui_navigation_encode(&router, &registry, serialized, sizeof(serialized), &size) == EXUI_OK);
    CHECK(size > 12);
    exui_router restored;
    exui_router_init(&restored);
    CHECK(exui_navigation_decode(&restored, &registry, serialized, size) == EXUI_OK);
    CHECK(!strcmp(exui_current(&restored, &registry)->id, exui_current(&router, &registry)->id));
    CHECK(restored.view_count == router.view_count);
    CHECK(restored.history_count == router.history_count && restored.history_position == router.history_position);
    for (size_t prefix = 0; prefix < size; ++prefix) {
        exui_router saved = restored;
        CHECK(exui_navigation_decode(&restored, &registry, serialized, prefix) != EXUI_OK);
        CHECK(!memcmp(&restored, &saved, sizeof(restored)));
    }
    serialized[0] ^= 1;
    CHECK(exui_navigation_decode(&restored, &registry, serialized, size) == EXUI_INVALID);
    serialized[0] ^= 1;

    static const exui_route early_route = {
        "fixture", NULL, "fixture", NULL, NULL, "Fixture", "Тест", 0, EXUI_ROUTE_CONTEXT, -1, EXUI_VIEW_FOLDER
    };
    static const exui_module early = {"fixture.early", NULL, 0, &early_route, 1, NULL, 0};
    exui_registry reordered;
    exui_registry_init(&reordered);
    CHECK(exui_register(&reordered, &early) == EXUI_OK);
    CHECK(exui_register_platform(&reordered) == EXUI_OK);
    CHECK(exui_navigation_decode(&restored, &reordered, serialized, size) == EXUI_OK);
    CHECK(!strcmp(exui_current(&restored, &reordered)->id, exui_current(&router, &registry)->id));
    CHECK(exui_open(&restored, &reordered, "exoboot/boot/slots") == EXUI_OK);
    CHECK(exui_current_view(&restored)->scroll_y == 73);

    CHECK(exui_open(&router, &registry, "exoboot") == EXUI_OK);
    CHECK(exui_navigate(&router, &registry, EXUI_INPUT_DOWN) == EXUI_OK);
    CHECK(exui_navigate(&router, &registry, EXUI_INPUT_ACTIVATE) == EXUI_OK);
    CHECK(!strcmp(exui_current(&router, &registry)->id, "exoboot/boot"));
    CHECK(exui_navigate(&router, &registry, EXUI_INPUT_NEXT_SECTION) == EXUI_OK);
    CHECK(!strcmp(exui_current(&router, &registry)->id, "exoboot/device"));
    exui_layout compact = exui_arrange(EXUI_LAYOUT_COMPACT, 1280, 720);
    CHECK(compact.sequential && compact.hierarchy.x == 854 && compact.hierarchy.width == 426);
    CHECK(compact.hierarchy.y + compact.hierarchy.height == 720);
    exui_layout full = exui_arrange(EXUI_LAYOUT_FULL, 1280, 720);
    CHECK(!full.sequential && full.sections.x == 0);
    CHECK(full.sections.width + full.hierarchy.width + full.detail.width == 1280);
    CHECK(full.hierarchy.x == full.sections.width && full.detail.x == full.hierarchy.x + full.hierarchy.width);
    for (uint32_t w = 1; w < 450; ++w) {
        exui_layout small = exui_arrange(EXUI_LAYOUT_DESKTOP, w, 17);
        CHECK(small.status.height <= 17 && small.sections.width + small.hierarchy.width + small.detail.width == w);
    }
    return 1;
}

struct persistence_fixture {
    unsigned calls;
    exui_result result;
    uint64_t revision;
    exui_theme_values saved;
};
static exui_result persist(void *context, const exui_theme_values *values, uint64_t revision)
{
    struct persistence_fixture *p = context;
    ++p->calls;
    if (p->result != EXUI_OK) return p->result;
    p->saved = *values; p->revision = revision;
    return EXUI_OK;
}

static exui_theme_request request(exui_theme_owner *owner, exui_theme_operation operation, uint64_t id)
{
    exui_theme_request q;
    memset(&q, 0, sizeof(q));
    q.operation = operation; q.expected = owner->live.version;
    q.origin = 11; q.transaction = 99; q.request_id = id;
    if (operation == EXUI_THEME_PREVIEW) {
        q.changed = UINT64_C(1) << EXUI_THEME_ACCENT;
        q.values.value[EXUI_THEME_ACCENT] = 0x8de1d3;
    }
    return q;
}

static int theme_tests(void)
{
    exui_theme_values defaults;
    exui_theme_defaults(&defaults);
    CHECK(defaults.value[EXUI_THEME_ACCENT] == 0x65cfff);
    struct persistence_fixture disk = {0};
    exui_theme_owner owner;
    CHECK(exui_theme_owner_init(&owner, 1234, &defaults, EXUI_THEME_ALL, persist, &disk) == EXUI_OK);
    exui_theme_replica replica = {0};
    CHECK(exui_theme_accept_snapshot(&replica, 81, &owner.live) == EXUI_OK);
    exui_theme_request q = request(&owner, EXUI_THEME_PREVIEW, 1);
    exui_theme_event event;
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    CHECK(event.version.revision == 2 && owner.live.editing_origin == 11 && disk.calls == 0);
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_OK);
    CHECK(replica.observed.values.value[EXUI_THEME_ACCENT] == 0x8de1d3);
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_CONFLICT);
    exui_theme_event repeat;
    CHECK(exui_theme_apply(&owner, &q, &repeat) == EXUI_OK);
    CHECK(!memcmp(&event, &repeat, sizeof(event)) && owner.event_count == 1 && disk.calls == 0);
    q.values.value[EXUI_THEME_ACCENT] ^= 1;
    CHECK(exui_theme_apply(&owner, &q, &repeat) == EXUI_CONFLICT);
    q = request(&owner, EXUI_THEME_PREVIEW, 2); q.origin = 12;
    CHECK(exui_theme_apply(&owner, &q, &repeat) == EXUI_BUSY);
    q.origin = 11; q.expected.epoch = 1233;
    CHECK(exui_theme_apply(&owner, &q, &repeat) == EXUI_STALE_SESSION);
    q = request(&owner, EXUI_THEME_SAVE, 3); disk.result = EXUI_IO;
    exui_theme_snapshot before = owner.live;
    CHECK(exui_theme_apply(&owner, &q, &repeat) == EXUI_IO);
    CHECK(!memcmp(&before, &owner.live, sizeof(before)) && disk.calls == 1 && owner.event_count == 1);
    q.request_id = 4; disk.result = EXUI_OK;
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    CHECK(disk.calls == 2 && owner.live.saved_revision == 3 && !owner.live.editing_origin);
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_OK);
    q = request(&owner, EXUI_THEME_PREVIEW, 5); q.values.value[EXUI_THEME_ACCENT] = 0x123456;
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    q = request(&owner, EXUI_THEME_CANCEL, 6);
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    CHECK(owner.live.values.value[EXUI_THEME_ACCENT] == 0x8de1d3 && disk.calls == 2);
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_RESYNC && !replica.synchronized);
    CHECK(exui_theme_accept_snapshot(&replica, 81, &owner.live) == EXUI_OK);
    q = request(&owner, EXUI_THEME_RESTORE, 7);
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    CHECK(owner.live.values.value[EXUI_THEME_ACCENT] == defaults.value[EXUI_THEME_ACCENT] && disk.calls == 3);
    CHECK(exui_theme_accept_event(&replica, 82, &event) == EXUI_STALE_SESSION);
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_OK);
    CHECK(!memcmp(&replica.observed.values, &owner.live.values, sizeof(defaults)));
    exui_theme_disconnect(&replica);
    CHECK(!replica.connected && !replica.synchronized && !replica.observed.version.epoch);

    uint8_t bytes[EXUI_THEME_FILE_BYTES]; size_t written = 0;
    CHECK(exui_theme_encode(&owner.saved, bytes, sizeof(bytes), &written) == EXUI_OK);
    CHECK(written == sizeof(bytes));
    exui_theme_values decoded;
    CHECK(exui_theme_decode(&decoded, bytes, sizeof(bytes)) == EXUI_OK);
    CHECK(!memcmp(&decoded, &owner.saved, sizeof(decoded)));
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        exui_theme_values saved = decoded;
        bytes[i] ^= 1;
        CHECK(exui_theme_decode(&decoded, bytes, sizeof(bytes)) == EXUI_INVALID);
        CHECK(!memcmp(&decoded, &saved, sizeof(decoded)));
        bytes[i] ^= 1;
        CHECK(exui_theme_decode(&decoded, bytes, i) != EXUI_OK);
    }
    CHECK(exui_theme_validate(EXUI_THEME_FONT, 1) == EXUI_UNSUPPORTED);
    CHECK(exui_theme_validate(EXUI_THEME_ACCENT, 0x1000000) == EXUI_INVALID);
    CHECK(exui_theme_validate(EXUI_THEME_TEXT_SCALE, 49) == EXUI_INVALID);

    exui_version old = owner.live.version;
    for (uint64_t i = 0; i < EXUI_THEME_EVENTS + 2u; ++i) {
        q = request(&owner, EXUI_THEME_PREVIEW, 100 + i);
        q.values.value[EXUI_THEME_ACCENT] = (uint32_t)i;
        CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    }
    exui_theme_event events[3]; written = 0;
    CHECK(exui_theme_events(&owner, old, events, 3, &written) == EXUI_RESYNC);
    exui_version after = {owner.live.version.epoch, owner.live.version.revision - 4};
    CHECK(exui_theme_events(&owner, after, events, 3, &written) == EXUI_OK && written == 3);
    CHECK(events[0].version.revision == after.revision + 1 && events[2].version.revision == after.revision + 3);
    after = events[2].version;
    CHECK(exui_theme_events(&owner, after, events, 3, &written) == EXUI_OK && written == 1);
    CHECK(events[0].version.revision == owner.live.version.revision);

    /* A lost preview editor must not leave another shell in a permanent edit
     * transaction. Expiration restores saved configuration without storage I/O. */
    exui_theme_owner lease_owner;
    CHECK(exui_theme_owner_init(&lease_owner, 2001, &defaults, EXUI_THEME_ALL, persist, &disk) == EXUI_OK);
    CHECK(exui_theme_tick(&lease_owner, 1000, &event) == EXUI_OK && !event.version.revision);
    q = request(&lease_owner, EXUI_THEME_PREVIEW, 1);
    CHECK(exui_theme_apply(&lease_owner, &q, &event) == EXUI_OK);
    unsigned persisted = disk.calls;
    CHECK(exui_theme_abort(&lease_owner, 12, &event) == EXUI_PERMISSION);
    CHECK(exui_theme_tick(&lease_owner, 1000 + EXUI_THEME_LEASE_MS - 1, &event) == EXUI_OK);
    CHECK(!event.version.revision && lease_owner.live.editing_origin == 11);
    CHECK(exui_theme_tick(&lease_owner, 1000 + EXUI_THEME_LEASE_MS, &event) == EXUI_OK);
    CHECK(event.operation == EXUI_THEME_CANCEL && event.version.revision == 3);
    CHECK(!lease_owner.live.editing_origin && disk.calls == persisted);
    CHECK(!memcmp(&lease_owner.live.values, &defaults, sizeof(defaults)));
    CHECK(exui_theme_tick(&lease_owner, 999, &event) == EXUI_INVALID);
    return 1;
}

static int replica_semantics_tests(void)
{
    exui_theme_values defaults;
    exui_theme_defaults(&defaults);
    struct persistence_fixture disk = {0};
    exui_theme_owner owner;
    CHECK(exui_theme_owner_init(&owner, 2101, &defaults, EXUI_THEME_ALL, persist, &disk) == EXUI_OK);
    exui_theme_replica replica = {0};
    CHECK(exui_theme_accept_snapshot(&replica, 81, &owner.live) == EXUI_OK);
    exui_theme_request q = request(&owner, EXUI_THEME_PREVIEW, 1);
    exui_theme_event event, invalid;
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    exui_theme_replica before = replica;
    invalid = event; invalid.saved_revision = event.version.revision;
    CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    invalid = event; invalid.values = defaults; /* changed must describe a real difference. */
    CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    invalid = event; invalid.operation = EXUI_THEME_SAVE; invalid.changed = 0;
    invalid.saved_revision = invalid.version.revision;
    CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    invalid = event; invalid.operation = EXUI_THEME_CANCEL;
    CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_OK);

    /* One revision is immutable, including editor metadata and supported bits. */
    before = replica;
    CHECK(exui_theme_accept_snapshot(&replica, 81, &owner.live) == EXUI_OK);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    for (unsigned change = 0; change < 5; ++change) {
        exui_theme_snapshot conflict = owner.live;
        switch (change) {
        case 0: conflict.values.value[EXUI_THEME_ACCENT] ^= 1; break;
        case 1: conflict.saved_revision = conflict.version.revision; break;
        case 2: conflict.supported_fields &= ~(UINT64_C(1) << EXUI_THEME_ACCENT); break;
        case 3: ++conflict.editing_origin; break;
        default: ++conflict.transaction; break;
        }
        CHECK(exui_theme_accept_snapshot(&replica, 81, &conflict) == EXUI_CONFLICT);
        CHECK(!memcmp(&replica, &before, sizeof(replica)));
    }

    q = request(&owner, EXUI_THEME_PREVIEW, 2); /* A valid no-op preview still advances revision. */
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK && event.changed == 0);
    for (unsigned change = 0; change < 5; ++change) {
        invalid = event;
        switch (change) {
        case 0: ++invalid.origin; break;
        case 1: ++invalid.transaction; break;
        case 2: ++invalid.saved_revision; break;
        case 3: invalid.operation = EXUI_THEME_RESTORE; invalid.saved_revision = invalid.version.revision; break;
        default: invalid.operation = EXUI_THEME_SAVE; break; /* saved revision is too old. */
        }
        CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
        CHECK(!memcmp(&replica, &before, sizeof(replica)));
    }
    /* Omitted wire values are meaningless when changed == 0. */
    memset(&event.values, 0, sizeof(event.values));
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_OK);
    CHECK(!memcmp(&replica.observed.values, &owner.live.values, sizeof(defaults)));

    before = replica;
    q = request(&owner, EXUI_THEME_SAVE, 3);
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    invalid = event; invalid.changed = UINT64_C(1) << EXUI_THEME_ACCENT;
    invalid.values.value[EXUI_THEME_ACCENT] ^= 1;
    CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    invalid = event; ++invalid.origin;
    CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_OK);
    CHECK(!replica.observed.editing_origin && replica.observed.saved_revision == event.version.revision);

    /* RESTORE is valid without an active editor; the owner decides whether a
     * previous saved configuration exists, not the replica. */
    before = replica;
    q = request(&owner, EXUI_THEME_RESTORE, 4);
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    invalid = event; invalid.saved_revision = before.observed.saved_revision;
    CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_OK);
    CHECK(!memcmp(&replica.observed.values, &defaults, sizeof(defaults)));

    q = request(&owner, EXUI_THEME_PREVIEW, 5);
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_OK);
    before = replica;
    CHECK(exui_theme_tick(&owner, EXUI_THEME_LEASE_MS, &event) == EXUI_OK);
    CHECK(event.operation == EXUI_THEME_CANCEL && event.version.revision != 0);
    invalid = event; ++invalid.transaction;
    CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    invalid = event; ++invalid.saved_revision;
    CHECK(exui_theme_accept_event(&replica, 81, &invalid) == EXUI_INVALID);
    CHECK(!memcmp(&replica, &before, sizeof(replica)));
    CHECK(exui_theme_accept_event(&replica, 81, &event) == EXUI_OK);
    CHECK(!memcmp(&replica.observed, &owner.live, sizeof(owner.live)) && disk.calls == 2);

    exui_theme_snapshot refreshed = owner.live;
    refreshed.values.value[EXUI_THEME_ACCENT] ^= 1;
    /* A reconnect explicitly starts a fresh observation session. */
    CHECK(exui_theme_accept_snapshot(&replica, 82, &refreshed) == EXUI_OK);
    CHECK(replica.session == 82 && replica.synchronized);
    CHECK(exui_theme_owner_init(&owner, 2102, &defaults, EXUI_THEME_ALL, persist, &disk) == EXUI_OK);
    CHECK(exui_theme_accept_snapshot(&replica, 82, &owner.live) == EXUI_OK);
    CHECK(replica.observed.version.epoch == 2102 && replica.observed.version.revision == 1);
    return 1;
}

static int wire_tests(void)
{
    exui_theme_values defaults;
    exui_theme_defaults(&defaults);
    struct persistence_fixture disk = {0};
    exui_theme_owner owner;
    CHECK(exui_theme_owner_init(&owner, 405, &defaults, EXUI_THEME_ALL, persist, &disk) == EXUI_OK);
    exui_wire_context context = {.theme = &owner, .capabilities = EXUI_CAP_THEME,
        .authenticated = 1, .can_write = 1};
    uint8_t request_bytes[EXUI_WIRE_LIMIT + 1], response[EXUI_WIRE_LIMIT], repeated[EXUI_WIRE_LIMIT];
    size_t request_size = 0, response_size = 0, repeated_size = 0;
    exui_wire_reply reply;
    CHECK(exui_wire_request(EXUI_WIRE_PROBE, (exui_version){0, 0}, NULL,
        request_bytes, sizeof(request_bytes), &request_size) == EXUI_OK);
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        response, sizeof(response), &response_size) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_PROBE, response, response_size, &reply) == EXUI_OK);
    CHECK(reply.result == EXUI_OK && reply.capabilities.schema == EXUI_THEME_SCHEMA &&
        reply.capabilities.field_count == EXUI_THEME_FIELD_COUNT && reply.capabilities.supported_fields == EXUI_THEME_ALL);
    CHECK(exui_wire_decode(EXUI_WIRE_SNAPSHOT, response, response_size, &reply) == EXUI_INVALID);
    for (size_t i = 0; i < response_size; ++i) {
        exui_wire_reply previous = reply;
        CHECK(exui_wire_decode(EXUI_WIRE_PROBE, response, i, &reply) != EXUI_OK);
        CHECK(!memcmp(&reply, &previous, sizeof(reply)));
    }
    CHECK(exui_wire_request(EXUI_WIRE_SNAPSHOT, (exui_version){0, 0}, NULL,
        request_bytes, sizeof(request_bytes), &request_size) == EXUI_OK);
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        response, sizeof(response), &response_size) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_SNAPSHOT, response, response_size, &reply) == EXUI_OK);
    CHECK(reply.snapshot.version.epoch == 405 && !memcmp(&reply.snapshot.values, &defaults, sizeof(defaults)));
    for (size_t i = 0; i < response_size; ++i)
        CHECK(exui_wire_decode(EXUI_WIRE_SNAPSHOT, response, i, &reply) != EXUI_OK);

    exui_theme_request q = request(&owner, EXUI_THEME_PREVIEW, 31);
    CHECK(exui_wire_request(EXUI_WIRE_MUTATE, (exui_version){0, 0}, &q,
        request_bytes, sizeof(request_bytes), &request_size) == EXUI_OK);
    exui_theme_snapshot before = owner.live;
    for (size_t i = 0; i < request_size; ++i) {
        exui_result rc = exui_wire_handle(&context, request_bytes, i,
            response, sizeof(response), &response_size);
        CHECK(rc != EXUI_OK || (exui_wire_decode(EXUI_WIRE_MUTATE, response, response_size, &reply) == EXUI_OK && reply.result != EXUI_OK));
        CHECK(!memcmp(&owner.live, &before, sizeof(before)) && disk.calls == 0 && owner.event_count == 0);
    }
    request_bytes[request_size] = 0;
    CHECK(exui_wire_handle(&context, request_bytes, request_size + 1,
        response, sizeof(response), &response_size) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_MUTATE, response, response_size, &reply) == EXUI_OK && reply.result == EXUI_INVALID);
    CHECK(!memcmp(&owner.live, &before, sizeof(before)));
    CHECK(exui_wire_handle(&context, request_bytes, EXUI_WIRE_LIMIT + 1,
        response, sizeof(response), &response_size) == EXUI_INVALID);
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        response, 16, &response_size) == EXUI_CAPACITY);
    CHECK(!memcmp(&owner.live, &before, sizeof(before)) && owner.event_count == 0);
    context.authenticated = 0;
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        response, sizeof(response), &response_size) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_MUTATE, response, response_size, &reply) == EXUI_OK && reply.result == EXUI_PERMISSION);
    context.authenticated = 1; context.can_write = 0;
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        response, sizeof(response), &response_size) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_MUTATE, response, response_size, &reply) == EXUI_OK && reply.result == EXUI_PERMISSION);
    CHECK(!memcmp(&owner.live, &before, sizeof(before)));
    context.can_write = 1;
    request_bytes[63] |= 0x80;
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        response, sizeof(response), &response_size) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_MUTATE, response, response_size, &reply) == EXUI_OK && reply.result == EXUI_INVALID);
    CHECK(!memcmp(&owner.live, &before, sizeof(before)));
    request_bytes[63] &= 0x7f;
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        response, sizeof(response), &response_size) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_MUTATE, response, response_size, &reply) == EXUI_OK && reply.result == EXUI_OK);
    CHECK(owner.live.version.revision == 2 && owner.event_count == 1 && disk.calls == 0);
    for (size_t i = 0; i < response_size; ++i)
        CHECK(exui_wire_decode(EXUI_WIRE_MUTATE, response, i, &reply) != EXUI_OK);
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        repeated, sizeof(repeated), &repeated_size) == EXUI_OK);
    CHECK(repeated_size == response_size && !memcmp(response, repeated, response_size));
    CHECK(owner.live.version.revision == 2 && owner.event_count == 1);
    q.values.value[EXUI_THEME_ACCENT] ^= 1;
    CHECK(exui_wire_request(EXUI_WIRE_MUTATE, (exui_version){0, 0}, &q,
        request_bytes, sizeof(request_bytes), &request_size) == EXUI_OK);
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        response, sizeof(response), &response_size) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_MUTATE, response, response_size, &reply) == EXUI_OK && reply.result == EXUI_CONFLICT);
    CHECK(owner.live.version.revision == 2 && owner.event_count == 1);
    CHECK(exui_wire_request(EXUI_WIRE_EVENTS, (exui_version){405, 1}, NULL,
        request_bytes, sizeof(request_bytes), &request_size) == EXUI_OK);
    CHECK(exui_wire_handle(&context, request_bytes, request_size,
        response, sizeof(response), &response_size) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_EVENTS, response, response_size, &reply) == EXUI_OK && reply.result == EXUI_OK);
    CHECK(reply.event_count == 1 && reply.events[0].version.revision == 2 && reply.events[0].changed == (UINT64_C(1) << EXUI_THEME_ACCENT));
    CHECK(owner.event_count == 1 && disk.calls == 0);
    return 1;
}

static int wire_lease_tests(void)
{
    exui_theme_values defaults;
    exui_theme_defaults(&defaults);
    struct persistence_fixture disk = {0};
    exui_theme_owner owner;
    CHECK(exui_theme_owner_init(&owner, 406, &defaults, EXUI_THEME_ALL, persist, &disk) == EXUI_OK);
    exui_theme_event event;
    CHECK(exui_theme_tick(&owner, 1000, &event) == EXUI_OK);
    exui_theme_request q = request(&owner, EXUI_THEME_PREVIEW, 1);
    CHECK(exui_theme_apply(&owner, &q, &event) == EXUI_OK);
    CHECK(exui_theme_tick(&owner, 1100, &event) == EXUI_OK);
    CHECK(owner.lease_deadline_ms == 1000 + EXUI_THEME_LEASE_MS);
    exui_theme_owner before = owner;
    exui_wire_context context = {.theme = &owner, .capabilities = EXUI_CAP_THEME,
        .authenticated = 1, .can_write = 1};
    uint8_t bytes[EXUI_WIRE_LIMIT], response[EXUI_WIRE_LIMIT];
    size_t size = 0, written = 0;
    exui_wire_reply reply;
    CHECK(exui_wire_request(EXUI_WIRE_EVENTS, owner.live.version, NULL,
        bytes, sizeof(bytes), &size) == EXUI_OK && size == 28);
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_EVENTS, response, written, &reply) == EXUI_OK && reply.result == EXUI_OK);
    CHECK(!memcmp(&owner, &before, sizeof(owner)));

    exui_version future = {owner.live.version.epoch, owner.live.version.revision + 1};
    CHECK(exui_wire_request(EXUI_WIRE_EVENTS, future, &q,
        bytes, sizeof(bytes), &size) == EXUI_OK && size == 44);
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_EVENTS, response, written, &reply) == EXUI_OK && reply.result == EXUI_CONFLICT);
    CHECK(!memcmp(&owner, &before, sizeof(owner)));
    CHECK(exui_wire_request(EXUI_WIRE_EVENTS, owner.live.version, &q,
        bytes, sizeof(bytes), &size) == EXUI_OK);
    memset(bytes + 20, 0, 8);
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_EVENTS, response, written, &reply) == EXUI_OK && reply.result == EXUI_INVALID);
    CHECK(!memcmp(&owner, &before, sizeof(owner)));
    CHECK(exui_wire_request(EXUI_WIRE_EVENTS, owner.live.version, &q,
        bytes, sizeof(bytes), &size) == EXUI_OK);
    CHECK(exui_wire_handle(&context, bytes, size, response, 16, &written) == EXUI_CAPACITY && written == 0);
    CHECK(!memcmp(&owner, &before, sizeof(owner)));
    context.can_write = 0;
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_EVENTS, response, written, &reply) == EXUI_OK && reply.result == EXUI_PERMISSION);
    CHECK(!memcmp(&owner, &before, sizeof(owner)));
    context.can_write = 1; q.origin = 12;
    CHECK(exui_wire_request(EXUI_WIRE_EVENTS, owner.live.version, &q,
        bytes, sizeof(bytes), &size) == EXUI_OK);
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_EVENTS, response, written, &reply) == EXUI_OK && reply.result == EXUI_PERMISSION);
    CHECK(!memcmp(&owner, &before, sizeof(owner)));
    q.origin = 11;
    CHECK(exui_wire_request(EXUI_WIRE_EVENTS, owner.live.version, &q,
        bytes, sizeof(bytes), &size) == EXUI_OK);
    memset(bytes + 28, 0, 8);
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_EVENTS, response, written, &reply) == EXUI_OK && reply.result == EXUI_INVALID);
    CHECK(!memcmp(&owner, &before, sizeof(owner)));
    CHECK(exui_wire_request(EXUI_WIRE_EVENTS, owner.live.version, &q,
        bytes, sizeof(bytes), &size) == EXUI_OK);
    bytes[size] = 0;
    CHECK(exui_wire_handle(&context, bytes, size + 1, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_EVENTS, response, written, &reply) == EXUI_OK && reply.result == EXUI_INVALID);
    CHECK(!memcmp(&owner, &before, sizeof(owner)));

    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_EVENTS, response, written, &reply) == EXUI_OK && reply.result == EXUI_OK && reply.event_count == 0);
    before.lease_deadline_ms = 1100 + EXUI_THEME_LEASE_MS;
    CHECK(!memcmp(&owner, &before, sizeof(owner)) && disk.calls == 0);
    CHECK(exui_theme_tick(&owner, before.lease_deadline_ms - 1, &event) == EXUI_OK && !event.version.revision);
    CHECK(exui_theme_tick(&owner, before.lease_deadline_ms, &event) == EXUI_OK && event.operation == EXUI_THEME_CANCEL);
    CHECK(!owner.live.editing_origin && owner.live.version.revision == 3 && disk.calls == 0);
    return 1;
}

static int wire_feature_tests(void)
{
    exui_registry registry;
    exui_registry_init(&registry);
    exui_module module = {"fixture.features", &feature_template, 1, NULL, 0, NULL, 0};
    CHECK(exui_register(&registry, &module) == EXUI_OK);
    struct owner_fixture provider = {0, {123, 1}, 0, 0, EXUI_OK, EXUI_OK, 0, 0};
    exui_provider binding = {"test.owner", &provider, owner_read, owner_change};
    CHECK(exui_bind(&registry, &binding) == EXUI_OK);
    exui_theme_values defaults;
    exui_theme_defaults(&defaults);
    exui_theme_owner theme;
    CHECK(exui_theme_owner_init(&theme, 407, &defaults, EXUI_THEME_ALL, NULL, NULL) == EXUI_OK);
    exui_wire_context context = {.theme = &theme, .capabilities = EXUI_CAP_THEME,
        .authenticated = 1, .can_write = 1, .registry = &registry,
        .access = {EXUI_ENV_OS, 0x100, EXUI_PERM_READ | EXUI_PERM_CONFIGURE, 71, 1}};
    uint8_t bytes[EXUI_WIRE_LIMIT], response[EXUI_WIRE_LIMIT];
    size_t size = 0, written = 0;
    exui_wire_reply reply;
    CHECK(exui_wire_feature_request("test.setting", NULL, bytes, sizeof(bytes), &size) == EXUI_OK);
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_READ, response, written, &reply) == EXUI_OK && reply.result == EXUI_OK);
    CHECK(reply.feature_value.type == EXUI_INT && reply.feature_value.number == 0 &&
        reply.feature_version.epoch == 123 && reply.feature_version.revision == 1 && provider.reads == 1);
    for (size_t prefix = 0; prefix < written; ++prefix) {
        exui_wire_reply previous = reply;
        CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_READ, response, prefix, &reply) != EXUI_OK);
        CHECK(!memcmp(&reply, &previous, sizeof(reply)));
    }
    context.registry = NULL;
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_READ, response, written, &reply) == EXUI_OK && reply.result == EXUI_UNAVAILABLE);
    CHECK(provider.reads == 1);
    context.registry = &registry;
    bytes[16] = 0;
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_READ, response, written, &reply) == EXUI_OK && reply.result == EXUI_INVALID);
    CHECK(provider.reads == 1);

    exui_change change = {{EXUI_INT, 4, {0}}, {123, 1}, 11, 1};
    CHECK(exui_wire_feature_request("test.setting", &change, bytes, sizeof(bytes), &size) == EXUI_OK);
    for (size_t prefix = 0; prefix < size; ++prefix) {
        exui_result result = exui_wire_handle(&context, bytes, prefix, response, sizeof(response), &written);
        CHECK(result != EXUI_OK || (exui_wire_decode(EXUI_WIRE_FEATURE_CHANGE, response, written, &reply) == EXUI_OK && reply.result != EXUI_OK));
        CHECK(provider.writes == 0 && provider.number == 0 && provider.version.revision == 1);
    }
    bytes[size] = 0;
    CHECK(exui_wire_handle(&context, bytes, size + 1, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_CHANGE, response, written, &reply) == EXUI_OK && reply.result == EXUI_INVALID);
    CHECK(exui_wire_handle(&context, bytes, size, response, 31, &written) == EXUI_CAPACITY && written == 0);
    CHECK(provider.writes == 0 && provider.number == 0);
    context.authenticated = 0;
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_CHANGE, response, written, &reply) == EXUI_OK && reply.result == EXUI_PERMISSION);
    context.authenticated = 1; context.can_write = 0;
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_CHANGE, response, written, &reply) == EXUI_OK && reply.result == EXUI_PERMISSION);
    context.can_write = 1; context.access.permissions = EXUI_PERM_READ;
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_CHANGE, response, written, &reply) == EXUI_OK && reply.result == EXUI_PERMISSION);
    CHECK(provider.writes == 0 && provider.number == 0);
    context.access.permissions |= EXUI_PERM_CONFIGURE;
    change.value.number = 3;
    CHECK(exui_wire_feature_request("test.setting", &change, bytes, sizeof(bytes), &size) == EXUI_OK);
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_CHANGE, response, written, &reply) == EXUI_OK && reply.result == EXUI_INVALID);
    CHECK(provider.writes == 0 && provider.number == 0);
    change.value.number = 4;
    CHECK(exui_wire_feature_request("test.setting", &change, bytes, sizeof(bytes), &size) == EXUI_OK);
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_CHANGE, response, written, &reply) == EXUI_OK && reply.result == EXUI_OK);
    CHECK(provider.writes == 1 && provider.number == 4 && reply.feature_version.epoch == 123 && reply.feature_version.revision == 2);
    CHECK(exui_wire_handle(&context, bytes, size, response, sizeof(response), &written) == EXUI_OK);
    CHECK(exui_wire_decode(EXUI_WIRE_FEATURE_CHANGE, response, written, &reply) == EXUI_OK && reply.result == EXUI_CONFLICT);
    CHECK(provider.writes == 2 && provider.number == 4 && provider.version.revision == 2);
    CHECK(theme.event_count == 0 && theme.live.version.revision == 1);
    return 1;
}

int main(void)
{
    if (!registry_tests() || !registry_admission_tests() || !router_tests() || !theme_tests() ||
        !replica_semantics_tests() || !wire_tests() || !wire_lease_tests() || !wire_feature_tests()) return 1;
    printf("Shared UI core: %u checks passed (registry/router/theme/wire, synthetic owners only)\n", checks);
    return 0;
}
