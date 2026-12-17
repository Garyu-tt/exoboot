/* SPDX-License-Identifier: GPL-2.0-only */
/* Synthetic presentation/raster regression. No device, SD, USB or OS API.
 * Compile/run only after the source-review gate recorded by the owner. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../design/exoboot-ui-r02/native/vector_cache.h"
#include "../design/exoboot-ui-r02/native/zephyr_view.h"
#include "../design/exoboot-ui-r02/generated/tokens.h"
#include "../nyx/nyx_gui/frontend/registry/zephyr_builtins.h"

#define M(x,y) {EXV_OP_MOVE,x,y,0,0,0,0}
#define L(x,y) {EXV_OP_LINE,x,y,0,0,0,0}
#define Z {EXV_OP_CLOSE,0,0,0,0,0,0}
static const exv_command ring_commands[] = {
    M(2,2),L(22,2),L(22,22),L(2,22),Z,
    M(8,8),L(8,16),L(16,16),L(16,8),Z
};
static const exv_shape ring_shape = {
    ring_commands, sizeof(ring_commands)/sizeof(ring_commands[0]),
    EXV_COLOR_CURRENT, EXV_COLOR_NONE, 0
};
static const exv_asset ring = {"synthetic-ring",24,24,&ring_shape,1};
static const exv_command dot_commands[] = {M(12,12),L(12,12)};
static const exv_shape dot_shape = {dot_commands,2,EXV_COLOR_NONE,EXV_COLOR_CURRENT,4};
static const exv_asset dot = {"synthetic-round-cap",24,24,&dot_shape,1};

static unsigned painted(const uint32_t *pixels, unsigned count)
{
    unsigned result = 0;
    for (unsigned i = 0; i < count; ++i) result += pixels[i] >> 24 != 0;
    return result;
}
static void test_raster(void)
{
    uint32_t guarded[24*24+2];
    guarded[0] = UINT32_C(0x12345678); guarded[24*24+1] = UINT32_C(0x87654321);
    uint32_t *pixels = guarded + 1;
    assert(!exv_rasterize(&ring,24,24,0x8de1d3,pixels,24*24));
    assert(pixels[12*24+12] == 0); /* Opposite winding is an actual hole. */
    assert(pixels[4*24+4] == UINT32_C(0xff8de1d3));
    assert(guarded[0] == UINT32_C(0x12345678) && guarded[24*24+1] == UINT32_C(0x87654321));
    assert(!exv_rasterize(&dot,24,24,0xaabbcc,pixels,24*24));
    assert(pixels[11*24+11] == UINT32_C(0xffaabbcc));
    assert(pixels[8*24+8] == 0);
    unsigned fractional = 0;
    for (unsigned i = 0; i < 24*24; ++i)
        fractional += (pixels[i] >> 24) != 0 && (pixels[i] >> 24) != 255;
    assert(fractional); /* Round dot coverage survives the final-size cache. */

    exv_command invalid_command = L(1,1); /* No starting MOVE. */
    exv_shape invalid_shape = {&invalid_command,1,EXV_COLOR_CURRENT,EXV_COLOR_NONE,0};
    exv_asset invalid = {"invalid",24,24,&invalid_shape,1};
    assert(exv_rasterize(&invalid,24,24,0,pixels,24*24) < 0);
    assert(!painted(pixels,24*24));
    assert(exv_rasterize(&ring,24,24,0x1000000,pixels,24*24) < 0);
    pixels[0] = 0x11223344;
    assert(exv_rasterize(&ring,129,24,0,pixels,24*24) < 0 && pixels[0] == 0x11223344);
    assert(exv_rasterize(&ring,24,24,0,pixels,24*24-1) < 0 && pixels[0] == 0x11223344);

    /* Every original SVG asset must fit the parser's shape/curve bounds;
     * verify the shipped role sizes rather than resampling a 24px result. */
    uint32_t role[EXD_ICON_NAV*EXD_ICON_NAV];
    for (unsigned id = 0; id < EXV_COUNT; ++id) {
        assert(!exv_rasterize(ExvGet((exv_id)id),24,24,0xbac8ed,pixels,24*24));
        assert(painted(pixels,24*24));
    }
    for (unsigned id = EXO_ROOT_HOME; id < EXO_PAGE_COUNT; ++id) {
        assert(!exv_rasterize(ExvGet(exv_route_icons[id]),EXD_ICON_NAV,EXD_ICON_NAV,0x8de1d3,
                              role,EXD_ICON_NAV*EXD_ICON_NAV));
        assert(painted(role,EXD_ICON_NAV*EXD_ICON_NAV));
    }
    assert(!exv_rasterize(ExvGet(EXV_BRAND_EXOBOOT),EXD_ICON_NAV,EXD_ICON_NAV,0xff0000,
                          role,EXD_ICON_NAV*EXD_ICON_NAV));
    for (unsigned i = 0; i < EXD_ICON_NAV*EXD_ICON_NAV; ++i)
        if (role[i] >> 24) assert((role[i] & 0xffffffu) == 0x24c6f5u);
    assert(!ExvGet((exv_id)-1) && !ExvGet(EXV_COUNT));
    assert(exv_route_icons[EXO_PAGE_MANAGEMENT] == EXV_REMOTE);
    assert(exv_route_icons[EXO_ROOT_HOME] == EXV_HOME);
}
static void test_cache(void)
{
    struct exv_cache cache;
    exv_cache_init(&cache,2u*24*24*4);
    const struct exv_raster *first = exv_cache_get(&cache,&ring,24,24,0x112233);
    assert(first && first->pixels[4*24+4] == UINT32_C(0xff112233));
    assert(exv_cache_get(&cache,&ring,24,24,0x112233) == first);
    const struct exv_raster *different = exv_cache_get(&cache,&ring,24,24,0x445566);
    assert(different && different->pixels[4*24+4] == UINT32_C(0xff445566));
    assert(cache.bytes == cache.budget);
    assert(exv_cache_get(&cache,&dot,24,24,0x778899));
    assert(cache.bytes <= cache.budget); /* Evicted memory is accounted for. */
    assert(!exv_cache_get(&cache,&ring,56,56,0));
    cache.clock = UINT32_MAX;
    assert(exv_cache_get(&cache,&dot,24,24,0x778899));
    assert(cache.clock == 1);
    exv_cache_clear(&cache);
    assert(cache.bytes == 0 && cache.budget == 2u*24*24*4);
    for (unsigned i = 0; i < EXV_CACHE_SLOTS; ++i) assert(!cache.entries[i].pixels);
}
static void test_groups(void)
{
    struct exo_zs_registry registry = {0};
    struct exo_zs_nav nav;
    unsigned group = EXO_ZP_SYSTEM, action = 0;
    assert(!exo_zs_register_native(&registry));
    assert(registry.count == 5 && EXO_ZS_SECTIONS == 5 && EXO_ZP_GROUP_COUNT == 4);
    struct exo_zs_registry original = registry;
    struct exo_zp_page view;
    assert(!exo_zp_select_group(&registry,&nav,&group,EXO_ZP_SYSTEM));
    assert(!exo_zp_page(&registry,&nav,group,0,&view) && view.count == 3);
    assert(view.items[0].folder == 0 && view.items[1].folder == 1 && view.items[2].folder == 3);
    assert(!exo_zp_select(&registry,&nav,group,0,0,&action));
    assert(exo_zp_select(&registry,&nav,group,0,0,&action) == 1 && action == EXO_ZEPHYR_HARDWARE);
    assert(exo_zp_back(&nav,group) == 1 && !exo_zp_back(&nav,group));
    assert(!exo_zp_select_group(&registry,&nav,&group,EXO_ZP_SETTINGS));
    assert(!exo_zp_page(&registry,&nav,group,0,&view) && view.count == 2);
    assert(view.items[0].folder == 2 && view.items[1].folder == 4);
    assert(!exo_zp_select_group(&registry,&nav,&group,EXO_ZP_MODULES));
    assert(!exo_zp_page(&registry,&nav,group,0,&view) && view.count == 2);
    assert(!strcmp(registry.modules[view.items[0].module]->key,"virtual-media"));
    assert(!exo_zp_select(&registry,&nav,group,0,0,&action));
    assert(!exo_zp_page(&registry,&nav,group,0,&view) && view.count == 5);
    assert(!exo_zp_select(&registry,&nav,group,0,2,&action));
    assert(exo_zp_select(&registry,&nav,group,0,0,&action) == 1 && action == EXO_ZA_NONE);
    struct exo_zcap_registry capabilities;
    assert(!exo_zephyr_native_snapshot(&capabilities));
    assert(exo_zephyr_native_route(&capabilities,action) == EXO_PAGE_COUNT);
    assert(exo_zephyr_native_route(&capabilities,EXO_ZEPHYR_ASMODEUS) == EXO_PAGE_COUNT);
    assert(exo_zephyr_native_route(&capabilities,EXO_ZEPHYR_MEAPI) == EXO_PAGE_MANAGEMENT);
    assert(!exo_zp_select_group(&registry,&nav,&group,EXO_ZP_CONNECTIONS));
    assert(!exo_zp_page(&registry,&nav,group,0,&view) && view.count == 2);
    struct exo_zs_nav before = nav;
    assert(exo_zp_select_group(&registry,&nav,&group,EXO_ZP_GROUP_COUNT) < 0);
    assert(!memcmp(&before,&nav,sizeof(nav)));
    assert(exo_zp_select(&registry,&nav,group,0,99,&action) < 0 && action == EXO_ZS_NONE);
    assert(exo_zp_page(&registry,&nav,group,1,&view) < 0 && !view.count);
    assert(!memcmp(&registry,&original,sizeof(registry))); /* Borrowed descriptors, no rewrite. */

    /* A provider added through the existing registry appears without a
     * global-route edit. Its five folders and opaque action IDs survive. */
    static const struct exo_zs_leaf extension_leaf[] = {{"Provider action",501}};
    static const struct exo_zs_module extension = {"third-party","Third party",{
        {"Overview",extension_leaf,1},{"Metrics",NULL,0},{"Files",NULL,0},
        {"Options",NULL,0},{"About",NULL,0}}};
    static const struct exo_zs_module recursive = {"exoboot","Exoboot",{
        {"Overview",NULL,0},{"Boot",NULL,0},{"Device",NULL,0},
        {"Connections",NULL,0},{"Settings",NULL,0}}};
    assert(!exo_zs_register(&registry,&extension));
    assert(!exo_zs_register(&registry,&recursive));
    assert(!exo_zp_select_group(&registry,&nav,&group,EXO_ZP_MODULES));
    assert(!exo_zp_page(&registry,&nav,group,0,&view) && view.count == 3);
    assert(!strcmp(registry.modules[view.items[2].module]->key,"third-party"));
    for (unsigned i = 0; i < view.count; ++i)
        assert(strcmp(registry.modules[view.items[i].module]->key,"exoboot"));
    assert(!exo_zp_select(&registry,&nav,group,0,2,&action));
    assert(!exo_zp_page(&registry,&nav,group,0,&view) && view.count == 5);
    assert(!strcmp(view.items[4].title,"About"));
    assert(!exo_zp_select(&registry,&nav,group,0,0,&action));
    assert(exo_zp_select(&registry,&nav,group,0,0,&action) == 1 && action == 501);
    assert(exo_zephyr_native_route(&capabilities,action) == EXO_PAGE_COUNT);
    assert(registry.modules[5] == &extension && registry.modules[6] == &recursive);
}
static void test_surface_boundary(void)
{
    struct exo_zr runtime;
    struct exo_zp_page view;
    struct exo_zs_rect rect;
    assert(exo_zr_init(&runtime,EXO_ZCTX_PREBOOT,1280,720) < 0);
    assert(exo_zp_runtime_page(&runtime,EXO_ZP_SYSTEM,0,&view,&rect) < 0);
    assert(!exo_zr_init(&runtime,EXO_ZCTX_GUEST,1280,720));
    assert(!exo_zs_register_native(&runtime.registry)); /* Synthetic descriptor fixture only. */
    assert(exo_zp_runtime_page(&runtime,EXO_ZP_SYSTEM,0,&view,&rect) < 0); /* Hidden. */
    exo_zr_chord(&runtime,1,0,0);
    assert(exo_zr_chord(&runtime,1,1,1) & EXO_ZR_SHOW);
    unsigned group = EXO_ZP_SYSTEM;
    assert(!exo_zp_select_group(&runtime.registry,&runtime.nav,&group,EXO_ZP_SYSTEM));
    struct exo_zr before = runtime;
    assert(!exo_zp_runtime_page(&runtime,group,0,&view,&rect));
    assert(rect.x == 854 && rect.y == 0 && rect.width == 426 && rect.height == 720);
    assert(!memcmp(&before,&runtime,sizeof(runtime))); /* Rendering does not own lifecycle. */
    rect = exo_zp_drawer_rect(1280,720);
    assert(rect.x == 0 && rect.y == 32 && rect.width == 1280 && rect.height == 476);
    rect = exo_zp_drawer_rect(7,12);
    assert(rect.y + rect.height <= 12);
}
int main(void)
{
    test_raster(); test_cache(); test_groups(); test_surface_boundary();
    puts("R02 synthetic vector/cache and Zephyr presentation regressions: PASS");
    return 0;
}
