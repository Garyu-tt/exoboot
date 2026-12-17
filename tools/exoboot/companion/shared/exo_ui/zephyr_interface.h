/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXUI_ZEPHYR_INTERFACE_H
#define EXUI_ZEPHYR_INTERFACE_H
#include "core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The original runtime/compositor are compiled as C. Forward declarations
 * keep their C99 implementation headers out of C++ presentation adapters. */
struct exo_zr;
struct exo_zcap_registry;
struct exo_zs_module;
struct exo_iris_view;

enum {
    EXUI_ZEPHYR_CONSUME_CHORD = 1u,
    EXUI_ZEPHYR_SHOW = 2u,
    EXUI_ZEPHYR_HIDE = 4u,
    EXUI_ZEPHYR_MODULE_ROUTES = 1u + 5u + 5u * 32u
};

/* The host already owns the display and physical input. Acquiring focus
 * must prevent a handled chord/overlay action reaching the underlying OS.
 * This callback does not authorize a feature change or acquire hardware. */
typedef exui_result (*exui_zephyr_focus_fn)(void *context, int acquire);
typedef struct {
    void *context;
    exui_zephyr_focus_fn focus;
} exui_zephyr_host;

typedef struct {
    uint32_t abi;
    exui_registry *registry;
    exui_router *router;
    struct exo_zr *lifecycle;
    struct exo_zcap_registry *capabilities;
    exui_access access;
    exui_zephyr_host host;
    uint64_t observation_revision;
    uint8_t attached, focused;
} exui_zephyr;

typedef struct {
    const exui_route *route;
    exui_rect bounds;
    exui_result availability;
    uint8_t selected;
} exui_zephyr_row;

/* A renderer command model, not another settings or parameter owner.
 * Pointers refer to immutable registered descriptors. Feature observations
 * are short-lived copies from their existing owner, never persisted here. */
typedef struct {
    exui_layout layout;
    const exui_route *current;
    exui_zephyr_row rows[EXUI_VISIBLE_ITEMS];
    size_t row_count, total_rows, page;
    const exui_feature *feature;
    exui_value observed;
    exui_version version;
    exui_result detail_result;
    uint8_t visible, can_back, detail;
} exui_zephyr_view;

/* Fresh zero-initialized instance only; all objects remain caller-owned.
 * One serialized host thread owns this adapter and its shared registry.
 * context is the original EXO_ZCTX_GUEST or EXO_ZCTX_NATIVE_OS enum value.
 * Requires an actual OS host session, EXUI_ENV_OS, and a nonzero session.
 * No OS installation, scanout, input hooks or resident service is implied. */
exui_result exui_zephyr_init(exui_zephyr *, exui_registry *, exui_router *,
    struct exo_zr *, struct exo_zcap_registry *, const exui_access *,
    unsigned context, uint32_t capability_epoch, uint32_t width,
    uint32_t height, exui_zephyr_host);

/* Optional binding of the actual attached service observation. The adapter
 * storage must outlive the registry, including after stop. No audio/display
 * provider is inferred from this runtime observation. */
exui_result exui_zephyr_bind_runtime(exui_zephyr *);
exui_result exui_zephyr_update_access(exui_zephyr *, const exui_access *);
exui_result exui_zephyr_publish_capability(exui_zephyr *, unsigned capability,
    unsigned owner, uint32_t epoch, uint32_t generation, unsigned state);

/* Reuses exo_zr's neutral/armed/latched physical-chord policy. The canonical
 * shared router survives legacy runtime nav resets, hide and disconnect.
 * The host still owns standalone HOME/Capture delivery and arbitration. */
exui_result exui_zephyr_chord(exui_zephyr *, int input_valid, int home,
    int capture, unsigned *effects);
exui_result exui_zephyr_stop(exui_zephyr *);
exui_result exui_zephyr_input(exui_zephyr *, exui_input_intent);
exui_result exui_zephyr_open(exui_zephyr *, const char *canonical_or_alias);
exui_result exui_zephyr_view_read(exui_zephyr *, exui_zephyr_view *);
exui_result exui_zephyr_change(exui_zephyr *, const char *feature_id,
    const exui_change *, exui_version *);

/* Stable caller-owned BGRX base, BGRA drawer and independent BGRX output.
 * Host retains buffers, presents output and waits for actual retirement.
 * The wrapper never writes the base or changes its resolution. */
exui_result exui_zephyr_compose(const exui_zephyr *,
    const struct exo_iris_view *base, const struct exo_iris_view *drawer,
    unsigned char *output, size_t capacity, size_t stride);

/* Project an original static exo_zs_module into the common registry once.
 * Existing opaque action IDs resolve to an existing canonical route or
 * feature. Exactly one may be supplied on EXUI_OK; EXUI_UNAVAILABLE keeps
 * a disabled leaf. This pure resolver must not execute an action or I/O.
 * Results remain readable until the next resolver invocation; the adapter
 * retains IDs from registered descriptors, never the resolver's storage.
 * No feature definition, provider, parameter value or hardware behavior is
 * copied. The original descriptors and adapter storage have static lifetime. */
typedef exui_result (*exui_zephyr_resolve_fn)(void *, unsigned action,
    const char **route, const char **feature);
typedef struct {
    uint8_t registered;
    char module_id[EXUI_MAX_ID + 1u];
    char ids[EXUI_ZEPHYR_MODULE_ROUTES][EXUI_MAX_ID + 1u];
    exui_route routes[EXUI_ZEPHYR_MODULE_ROUTES];
    exui_module module;
} exui_zephyr_module;
exui_result exui_zephyr_register_module(exui_registry *, exui_zephyr_module *,
    const struct exo_zs_module *, exui_zephyr_resolve_fn, void *);

#ifdef __cplusplus
}
#endif
#endif
