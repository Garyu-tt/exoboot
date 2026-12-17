/* SPDX-License-Identifier: GPL-2.0-only
 * Adapter acceptance with explicitly synthetic host surfaces/input owners.
 * This is not an installed OS overlay or physical-console test.
 */
#include "zephyr_interface.h"
#include "catalog.h"
#include "zephyr_runtime.h"
#include "iris_compose.h"
#include <stdio.h>
#include <string.h>

static unsigned checks;
#define CHECK(condition) do { ++checks; if (!(condition)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); return 0; \
} } while (0)

struct host_fixture { unsigned acquire, release; exui_result acquire_result, release_result; };
static exui_result focus(void *context, int acquire)
{
    struct host_fixture *host = context;
    if (acquire) { ++host->acquire; return host->acquire_result; }
    ++host->release; return host->release_result;
}

static unsigned resolves;
static exui_result resolve(void *context, unsigned action, const char **route, const char **feature)
{
    (void)context;
    ++resolves;
    if (action == 11) { *route = "exoboot/device/hardware"; return EXUI_OK; }
    if (action == 22) { *feature = "zephyr.runtime.running"; return EXUI_OK; }
    return EXUI_UNAVAILABLE;
}

static const struct exo_zs_leaf first_leaves[] = {
    {"Existing hardware view", 11}, {"Existing runtime observation", 22}, {"No provider", 33}
};
static const struct exo_zs_module module_source = {
    "fixture-module", "Fixture module", {
        {"Overview", first_leaves, 3}, {"Media", NULL, 0}, {"Connections", NULL, 0},
        {"Diagnostics", NULL, 0}, {"Settings", NULL, 0}
    }
};
static const struct exo_zs_module scratch_module_source = {
    "scratch-module", "Scratch resolver module", {
        {"Overview", first_leaves, 3}, {"Media", NULL, 0}, {"Connections", NULL, 0},
        {"Diagnostics", NULL, 0}, {"Settings", NULL, 0}
    }
};
static exui_zephyr_module module_storage, invalid_storage, scratch_storage;
static char resolver_scratch[EXUI_MAX_ID + 1u];
static unsigned scratch_calls;
static exui_result scratch_resolve(void *context, unsigned action, const char **route,
    const char **feature)
{
    (void)context;
    ++scratch_calls;
    if (action == 11) {
        strcpy(resolver_scratch, "exoboot/device/hardware");
        *route = resolver_scratch;
        return EXUI_OK;
    }
    if (action == 22) {
        strcpy(resolver_scratch, "zephyr.runtime.running");
        *feature = resolver_scratch;
        return EXUI_OK;
    }
    strcpy(resolver_scratch, "scratch-reused");
    return EXUI_UNAVAILABLE;
}

static int test_adapter(void)
{
    exui_registry registry;
    exui_router router;
    exui_registry_init(&registry);
    exui_router_init(&router);
    CHECK(exui_register_platform(&registry) == EXUI_OK);
    struct exo_zr runtime;
    struct exo_zcap_registry capabilities;
    exui_zephyr adapter = {0};
    struct host_fixture host = {0};
    exui_access access = {EXUI_ENV_OS, 0, EXUI_PERM_READ | EXUI_PERM_CONFIGURE, 7001, 1};
    exui_zephyr_host binding = {&host, focus};
    CHECK(exui_zephyr_init(&adapter, &registry, &router, &runtime, &capabilities,
        &access, EXO_ZCTX_PREBOOT, 41, 12, 60, binding) == EXUI_INVALID);
    CHECK(router.current == EXUI_NONE && !adapter.abi);
    CHECK(exui_zephyr_init(&adapter, &registry, &router, &runtime, &capabilities,
        &access, EXO_ZCTX_NATIVE_OS, 41, 12, 60, binding) == EXUI_OK);
    CHECK(exui_zephyr_bind_runtime(&adapter) == EXUI_OK);
    CHECK(exui_zephyr_bind_runtime(&adapter) == EXUI_DUPLICATE);
    CHECK(runtime.enabled && !runtime.visible && runtime.registry.count == 0);
    CHECK(!strcmp(exui_current(&router, &registry)->id, "zephyr"));
    CHECK(exui_zephyr_input(&adapter, EXUI_INPUT_DOWN) == EXUI_UNAVAILABLE);
    exui_zephyr_view view;
    CHECK(exui_zephyr_view_read(&adapter, &view) == EXUI_OK);
    CHECK(!view.visible && view.row_count == 5 && view.total_rows == 5 && view.layout.sequential);
    CHECK(view.layout.hierarchy.x == 8 && view.layout.hierarchy.width == 4);
    CHECK(!strcmp(view.rows[3].route->id, "zephyr/exoboot"));

    CHECK(exui_zephyr_publish_capability(&adapter, EXO_ZCAP_AUDIO, EXO_ZOWNER_MEDIA,
        41, 1, EXO_ZCAP_READY) == EXUI_INVALID);
    CHECK(exui_zephyr_publish_capability(&adapter, EXO_ZCAP_AUDIO, EXO_ZOWNER_PLATFORM,
        40, 1, EXO_ZCAP_READY) == EXUI_STALE_SESSION);
    CHECK(exui_zephyr_publish_capability(&adapter, EXO_ZCAP_AUDIO, EXO_ZOWNER_PLATFORM,
        41, 1, EXO_ZCAP_READY) == EXUI_OK);
    CHECK(exui_zephyr_publish_capability(&adapter, EXO_ZCAP_AUDIO, EXO_ZOWNER_PLATFORM,
        41, 1, EXO_ZCAP_BUSY) == EXUI_INVALID);
    CHECK(exo_zcap_get(&capabilities, EXO_ZCAP_AUDIO) == EXO_ZCAP_READY);
    CHECK(adapter.access.capabilities == 0); /* Observation is not a permission grant. */

    unsigned effects = 99;
    CHECK(exui_zephyr_chord(&adapter, 1, 1, 1, &effects) == EXUI_OK && effects == 0);
    CHECK(exui_zephyr_chord(&adapter, 1, 0, 0, &effects) == EXUI_OK && effects == 0);
    host.acquire_result = EXUI_IO;
    CHECK(exui_zephyr_chord(&adapter, 1, 1, 1, &effects) == EXUI_IO);
    CHECK(effects == (EXUI_ZEPHYR_CONSUME_CHORD | EXUI_ZEPHYR_HIDE));
    CHECK(!adapter.focused && !runtime.visible && host.acquire == 1);
    host.acquire_result = EXUI_OK;
    CHECK(exui_zephyr_chord(&adapter, 1, 0, 0, &effects) == EXUI_OK);
    CHECK(exui_zephyr_chord(&adapter, 1, 1, 1, &effects) == EXUI_OK);
    CHECK(effects == (EXUI_ZEPHYR_CONSUME_CHORD | EXUI_ZEPHYR_SHOW));
    CHECK(adapter.focused && runtime.visible && host.acquire == 2);
    CHECK(exui_zephyr_chord(&adapter, 1, 1, 1, &effects) == EXUI_OK);
    CHECK(effects == EXUI_ZEPHYR_CONSUME_CHORD && host.acquire == 2);
    CHECK(exui_zephyr_open(&adapter, "zephyr/system/audio") == EXUI_OK);
    CHECK(exui_zephyr_view_read(&adapter, &view) == EXUI_OK);
    CHECK(view.detail && view.detail_result == EXUI_UNAVAILABLE);
    CHECK(exui_zephyr_open(&adapter, "zephyr/system/status") == EXUI_OK);
    CHECK(exui_zephyr_view_read(&adapter, &view) == EXUI_OK);
    CHECK(view.detail && view.detail_result == EXUI_OK && view.observed.number == 1);
    CHECK(exui_zephyr_input(&adapter, EXUI_INPUT_DOWN) == EXUI_UNSUPPORTED);
    CHECK(exui_zephyr_input(&adapter, EXUI_INPUT_ACTIVATE) == EXUI_UNSUPPORTED);
    CHECK(!strcmp(exui_current(&router, &registry)->id, "zephyr/system/status"));
    exui_change change = {{EXUI_BOOL, 0, {0}}, view.version, 42, 1};
    exui_version version;
    CHECK(exui_zephyr_change(&adapter, "zephyr.runtime.running", &change, &version) == EXUI_READ_ONLY);

    unsigned old_features = registry.feature_count, old_routes = registry.route_count;
    CHECK(exui_zephyr_register_module(&registry, &module_storage, &module_source, resolve, NULL) == EXUI_OK);
    CHECK(resolves == 3 && registry.feature_count == old_features && registry.route_count == old_routes + 9);
    CHECK(exui_zephyr_register_module(&registry, &module_storage, &module_source, resolve, NULL) == EXUI_INVALID);
    CHECK(resolves == 3);
    const exui_route *roots[5]; size_t total = 0;
    CHECK(exui_children(&registry, "zephyr", 0, roots, 5, &total) == 5 && total == 5);
    CHECK(exui_zephyr_open(&adapter, "zephyr/modules/fixture-module/section-0") == EXUI_OK);
    CHECK(exui_zephyr_view_read(&adapter, &view) == EXUI_OK);
    CHECK(view.row_count == 3 && view.rows[0].availability == EXUI_OK &&
        view.rows[1].availability == EXUI_OK && view.rows[2].availability == EXUI_UNAVAILABLE);
    CHECK(exui_zephyr_open(&adapter, "zephyr/modules/fixture-module/section-0/leaf-0") == EXUI_OK);
    CHECK(!strcmp(exui_current(&router, &registry)->id, "exoboot/device/hardware"));
    CHECK(resolves == 3); /* Rendering/navigation do not redispatch module actions. */
    struct exo_zs_module invalid = module_source;
    invalid.key = "bad/module";
    old_routes = registry.route_count;
    CHECK(exui_zephyr_register_module(&registry, &invalid_storage, &invalid, resolve, NULL) == EXUI_INVALID);
    CHECK(registry.route_count == old_routes && !invalid_storage.registered);

    /* The resolver owns one reusable result buffer. Previously every stored
     * route/feature ID pointed at its final contents after registration. */
    CHECK(exui_zephyr_register_module(&registry, &scratch_storage, &scratch_module_source,
        scratch_resolve, NULL) == EXUI_OK);
    CHECK(scratch_calls == 3);
    const exui_route *scratch_alias = exui_find_route(&registry,
        "zephyr/modules/scratch-module/section-0/leaf-0");
    const exui_route *scratch_feature = exui_find_route(&registry,
        "zephyr/modules/scratch-module/section-0/leaf-1");
    CHECK(scratch_alias && scratch_alias->target == exui_find_route(&registry, "exoboot/device/hardware")->id);
    CHECK(scratch_feature && scratch_feature->feature_id == exui_find_feature(&registry, "zephyr.runtime.running")->id);
    strcpy(resolver_scratch, "scratch-overwritten-again");
    CHECK(exui_zephyr_open(&adapter, scratch_alias->id) == EXUI_OK);
    CHECK(!strcmp(exui_current(&router, &registry)->id, "exoboot/device/hardware"));
    CHECK(exui_zephyr_open(&adapter, scratch_feature->id) == EXUI_OK);
    CHECK(exui_zephyr_view_read(&adapter, &view) == EXUI_OK);
    CHECK(view.detail_result == EXUI_OK && view.observed.number == 1 && scratch_calls == 3);

    CHECK(exui_zephyr_open(&adapter, "exoboot/boot/slots") == EXUI_OK);
    exui_current_view(&router)->scroll_y = 42;
    CHECK(exui_zephyr_chord(&adapter, 1, 0, 0, &effects) == EXUI_OK);
    CHECK(exui_zephyr_chord(&adapter, 1, 1, 1, &effects) == EXUI_OK);
    CHECK(!runtime.visible && !adapter.focused && host.release == 1);
    CHECK(exui_current_view(&router)->scroll_y == 42);
    CHECK(exui_zephyr_chord(&adapter, 1, 0, 0, &effects) == EXUI_OK);
    CHECK(exui_zephyr_chord(&adapter, 1, 1, 1, &effects) == EXUI_OK);
    CHECK(runtime.visible && exui_current_view(&router)->scroll_y == 42);

    enum { WIDTH = 12, HEIGHT = 60, BASE_STRIDE = WIDTH * 4 + 8,
        DRAWER_WIDTH = WIDTH / 3, DRAWER_STRIDE = DRAWER_WIDTH * 4 + 4 };
    unsigned char base[BASE_STRIDE * HEIGHT], backup[sizeof(base)], output[sizeof(base)];
    unsigned char drawer[DRAWER_STRIDE * HEIGHT];
    memset(base, 0xab, sizeof(base)); memset(drawer, 0x91, sizeof(drawer));
    for (unsigned y = 0; y < HEIGHT; ++y) {
        for (unsigned x = 0; x < WIDTH; ++x) {
            unsigned char *p = base + y * BASE_STRIDE + x * 4;
            p[0] = 10; p[1] = 20; p[2] = 30; p[3] = 77;
        }
        for (unsigned x = 0; x < DRAWER_WIDTH; ++x) {
            unsigned char *p = drawer + y * DRAWER_STRIDE + x * 4;
            p[0] = 200; p[1] = 100; p[2] = 50; p[3] = 128;
        }
    }
    memcpy(backup, base, sizeof(base)); memset(output, 0xcc, sizeof(output));
    struct exo_iris_view base_view = {base, sizeof(base), BASE_STRIDE, WIDTH, HEIGHT};
    struct exo_iris_view drawer_view = {drawer, sizeof(drawer), DRAWER_STRIDE, DRAWER_WIDTH, HEIGHT};
    CHECK(exui_zephyr_compose(&adapter, &base_view, &drawer_view, output, sizeof(output), BASE_STRIDE) == EXUI_OK);
    CHECK(!memcmp(base, backup, sizeof(base)));
    for (unsigned y = 0; y < HEIGHT; ++y) {
        for (unsigned x = 0; x < WIDTH; ++x) {
            unsigned char *p = output + y * BASE_STRIDE + x * 4;
            CHECK(p[0] == (x < 8 ? 10 : 105) && p[1] == (x < 8 ? 20 : 60) &&
                p[2] == (x < 8 ? 30 : 40) && p[3] == 77);
        }
        for (unsigned pad = WIDTH * 4; pad < BASE_STRIDE; ++pad) CHECK(output[y * BASE_STRIDE + pad] == 0xcc);
    }
    CHECK(exui_zephyr_compose(&adapter, &base_view, &drawer_view, base, sizeof(base), BASE_STRIDE) == EXUI_INVALID);
    CHECK(!memcmp(base, backup, sizeof(base)));
    memset(output, 0xcc, sizeof(output));
    CHECK(exui_zephyr_compose(&adapter, &base_view, &drawer_view, output, 3, BASE_STRIDE) == EXUI_INVALID);
    CHECK(output[0] == 0xcc && output[sizeof(output) - 1] == 0xcc);
    drawer_view.width = 3;
    CHECK(exui_zephyr_compose(&adapter, &base_view, &drawer_view, output, sizeof(output), BASE_STRIDE) == EXUI_INVALID);
    drawer_view.width = DRAWER_WIDTH;

    /* The layer descriptor itself also belongs to the provider. Copying it
     * into a local IRIS layer must not permit output to overwrite its source. */
    union {
        struct exo_iris_view descriptor;
        unsigned char bytes[BASE_STRIDE * HEIGHT];
    } overlapping_descriptor;
    unsigned char descriptor_backup[sizeof(overlapping_descriptor.bytes)];
    memset(&overlapping_descriptor, 0xcc, sizeof(overlapping_descriptor));
    overlapping_descriptor.descriptor = drawer_view;
    memcpy(descriptor_backup, overlapping_descriptor.bytes, sizeof(descriptor_backup));
    CHECK(exui_zephyr_compose(&adapter, &base_view, &overlapping_descriptor.descriptor,
        overlapping_descriptor.bytes, sizeof(overlapping_descriptor.bytes), BASE_STRIDE) == EXUI_INVALID);
    CHECK(!memcmp(descriptor_backup, overlapping_descriptor.bytes, sizeof(descriptor_backup)));

    CHECK(exui_zephyr_chord(&adapter, 0, 0, 0, &effects) == EXUI_OK);
    CHECK(effects == EXUI_ZEPHYR_HIDE && !runtime.visible && !adapter.focused);
    CHECK(exui_zephyr_compose(&adapter, &base_view, NULL, output, sizeof(output), BASE_STRIDE) == EXUI_OK);
    for (unsigned y = 0; y < HEIGHT; ++y)
        CHECK(!memcmp(output + y * BASE_STRIDE, base + y * BASE_STRIDE, WIDTH * 4));
    CHECK(!strcmp(exui_current(&router, &registry)->id, "exoboot/boot/slots"));
    CHECK(exui_current_view(&router)->scroll_y == 42);
    exui_access wrong_session = access; ++wrong_session.session_epoch;
    CHECK(exui_zephyr_update_access(&adapter, &wrong_session) == EXUI_STALE_SESSION);
    CHECK(exui_zephyr_chord(&adapter, 1, 0, 0, &effects) == EXUI_OK);
    CHECK(exui_zephyr_chord(&adapter, 1, 1, 1, &effects) == EXUI_OK);
    host.release_result = EXUI_IO;
    CHECK(exui_zephyr_stop(&adapter) == EXUI_IO);
    CHECK(!adapter.attached && !runtime.enabled && !capabilities.abi && adapter.focused);
    CHECK(exui_zephyr_change(&adapter, "zephyr.runtime.running", &change, &version) == EXUI_UNAVAILABLE);
    exui_value observation;
    CHECK(exui_read(&registry, "zephyr.runtime.running", &access, &observation, &version) == EXUI_OK);
    CHECK(observation.number == 0 && version.revision == 2);
    host.release_result = EXUI_OK;
    CHECK(exui_zephyr_stop(&adapter) == EXUI_OK && !adapter.focused);
    CHECK(exui_zephyr_stop(&adapter) == EXUI_OK && version.revision == 2);
    return 1;
}

int main(void)
{
    if (!test_adapter()) return 1;
    printf("Zephyr shared adapter: %u checks passed (synthetic OS host only)\n", checks);
    return 0;
}
