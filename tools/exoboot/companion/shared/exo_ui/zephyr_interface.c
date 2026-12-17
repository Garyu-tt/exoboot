/* SPDX-License-Identifier: GPL-2.0-only */
#include "zephyr_interface.h"
#include "catalog.h"
#include "zephyr_runtime.h"
#include "iris_compose.h"
#include <stdio.h>
#include <string.h>

static int valid(const exui_zephyr *z)
{
    return z && z->abi == EXUI_ABI && z->registry && z->router &&
        z->registry->abi == EXUI_ABI && z->router->abi == EXUI_ABI &&
        z->lifecycle && z->capabilities && z->host.focus;
}

static exui_result roots_valid(const exui_registry *r)
{
    static const char *const ids[] = {
        "zephyr/system", "zephyr/modules", "zephyr/connections",
        "zephyr/exoboot", "zephyr/settings"
    };
    const exui_route *rows[EXUI_VISIBLE_ITEMS];
    size_t total = 0;
    size_t count = exui_children(r, "zephyr", 0, rows, EXUI_VISIBLE_ITEMS, &total);
    if (total != EXUI_VISIBLE_ITEMS || count != EXUI_VISIBLE_ITEMS)
        return EXUI_INVALID;
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(rows[i]->id, ids[i]) ||
            !(rows[i]->flags & EXUI_ROUTE_SECTION) ||
            strcmp(rows[i]->context, "zephyr")) return EXUI_INVALID;
    }
    if (!(rows[3]->flags & EXUI_ROUTE_ALIAS) ||
        !rows[3]->target || strcmp(rows[3]->target, "exoboot")) return EXUI_INVALID;
    return EXUI_OK;
}

exui_result exui_zephyr_init(exui_zephyr *z, exui_registry *registry,
    exui_router *router, struct exo_zr *lifecycle,
    struct exo_zcap_registry *capabilities, const exui_access *access,
    unsigned context, uint32_t capability_epoch, uint32_t width,
    uint32_t height, exui_zephyr_host host)
{
    if (!z || z->abi || !registry || !router || !lifecycle || !capabilities ||
        !access || access->environment != EXUI_ENV_OS || !access->os_running ||
        !access->session_epoch || !host.focus || !capability_epoch ||
        (context != EXO_ZCTX_GUEST && context != EXO_ZCTX_NATIVE_OS) ||
        width < 3 || width > EXO_IRIS_MAX_DIM || !height ||
        height > EXO_IRIS_MAX_DIM || roots_valid(registry) != EXUI_OK ||
        router->abi != EXUI_ABI) return EXUI_INVALID;

    /* Invalid admission has no effect on the supplied registry or router. */
    if (!exui_current(router, registry)) {
        exui_result result = exui_open(router, registry, "zephyr");
        if (result != EXUI_OK) return result;
    }
    if (exo_zr_init(lifecycle, (enum exo_zcap_context)context, width, height) ||
        exo_zcap_init(capabilities, (enum exo_zcap_context)context, capability_epoch))
        return EXUI_INVALID;
    memset(z, 0, sizeof(*z));
    z->abi = EXUI_ABI;
    z->registry = registry;
    z->router = router;
    z->lifecycle = lifecycle;
    z->capabilities = capabilities;
    z->access = *access;
    z->host = host;
    z->observation_revision = 1;
    z->attached = 1;
    return EXUI_OK;
}

static exui_result read_runtime(void *context, const exui_feature *feature,
    exui_value *value, exui_version *version)
{
    const exui_zephyr *z = context;
    if (!valid(z) || !feature || !value || !version ||
        strcmp(feature->id, "zephyr.runtime.running")) return EXUI_UNAVAILABLE;
    if (!z->observation_revision) return EXUI_CAPACITY;
    memset(value, 0, sizeof(*value));
    value->type = EXUI_BOOL;
    value->number = z->attached != 0;
    *version = (exui_version){z->access.session_epoch, z->observation_revision};
    return EXUI_OK;
}

exui_result exui_zephyr_bind_runtime(exui_zephyr *z)
{
    if (!valid(z) || !z->attached) return EXUI_UNAVAILABLE;
    exui_provider binding = {"zephyr.runtime", z, read_runtime, NULL};
    return exui_bind(z->registry, &binding);
}

exui_result exui_zephyr_update_access(exui_zephyr *z, const exui_access *access)
{
    if (!valid(z) || !z->attached || !access) return EXUI_INVALID;
    if (access->session_epoch != z->access.session_epoch) return EXUI_STALE_SESSION;
    if (access->environment != EXUI_ENV_OS || !access->os_running)
        return EXUI_OS_REQUIRED;
    z->access = *access;
    return EXUI_OK;
}

exui_result exui_zephyr_publish_capability(exui_zephyr *z, unsigned capability,
    unsigned owner, uint32_t epoch, uint32_t generation, unsigned state)
{
    if (!valid(z) || !z->attached) return EXUI_UNAVAILABLE;
    if (owner > EXO_ZOWNER_ASMODEUS || state > EXO_ZCAP_FAULT)
        return EXUI_INVALID;
    if (epoch != z->capabilities->epoch) return EXUI_STALE_SESSION;
    return exo_zcap_publish(z->capabilities, capability,
        (enum exo_zcap_owner)owner, epoch, generation,
        (enum exo_zcap_state)state) ? EXUI_INVALID : EXUI_OK;
}

static exui_result release_focus(exui_zephyr *z)
{
    if (!z->focused) return EXUI_OK;
    exui_result result = z->host.focus(z->host.context, 0);
    if (result == EXUI_OK) z->focused = 0;
    return result;
}

exui_result exui_zephyr_chord(exui_zephyr *z, int input_valid,
    int home, int capture, unsigned *effects)
{
    if (effects) *effects = 0;
    if (!valid(z) || !z->attached || !effects) return EXUI_UNAVAILABLE;
    if ((input_valid != 0 && input_valid != 1) || (home != 0 && home != 1) ||
        (capture != 0 && capture != 1)) return EXUI_INVALID;
    unsigned action = exo_zr_chord(z->lifecycle, input_valid, home, capture);
    *effects = action;
    if ((action & EXO_ZR_SHOW) && !z->focused) {
        exui_result result = z->host.focus(z->host.context, 1);
        if (result != EXUI_OK) {
            z->lifecycle->visible = 0;
            *effects = (action & EXO_ZR_CONSUME_CHORD) | EXO_ZR_HIDE;
            return result;
        }
        z->focused = 1;
    }
    if (!z->lifecycle->visible) return release_focus(z);
    return EXUI_OK;
}

exui_result exui_zephyr_stop(exui_zephyr *z)
{
    if (!valid(z)) return EXUI_INVALID;
    if (z->attached) {
        exo_zr_stop(z->lifecycle);
        /* A detached provider cannot leave readiness observations behind. */
        memset(z->capabilities, 0, sizeof(*z->capabilities));
        z->attached = 0;
        z->access.os_running = 0;
        z->access.capabilities = 0;
        z->observation_revision = z->observation_revision == UINT64_MAX ?
            0 : z->observation_revision + 1u;
    }
    return release_focus(z);
}

exui_result exui_zephyr_input(exui_zephyr *z, exui_input_intent intent)
{
    if (!valid(z) || !z->attached || !z->focused || !z->lifecycle->visible)
        return EXUI_UNAVAILABLE;
    /* A compact detail occupies the same area as the hierarchy. Its native
     * control adapter handles value focus; do not silently move a sibling
     * selection that this sequential view is not currently displaying. */
    if (intent == EXUI_INPUT_UP || intent == EXUI_INPUT_DOWN || intent == EXUI_INPUT_ACTIVATE) {
        const exui_route *route = exui_current(z->router, z->registry);
        size_t total = 0;
        if (!route) return EXUI_INVALID;
        exui_children(z->registry, route->id, 0, NULL, 0, &total);
        if (!total) return EXUI_UNSUPPORTED;
    }
    return exui_navigate(z->router, z->registry, intent);
}

exui_result exui_zephyr_open(exui_zephyr *z, const char *route)
{
    if (!valid(z) || !z->attached || !z->focused || !z->lifecycle->visible)
        return EXUI_UNAVAILABLE;
    return exui_open(z->router, z->registry, route);
}

static const exui_route *canonical(const exui_registry *r, const exui_route *v)
{
    for (unsigned guard = 0; v && guard <= r->route_count; ++guard) {
        if (!(v->flags & EXUI_ROUTE_ALIAS)) return v;
        v = exui_find_route(r, v->target);
    }
    return NULL;
}

static exui_result availability(const exui_zephyr *z, const exui_route *route)
{
    const exui_route *target = canonical(z->registry, route);
    if (!target) return EXUI_UNAVAILABLE;
    if (target->feature_id) {
        exui_value observed;
        exui_version version;
        return exui_read(z->registry, target->feature_id, &z->access,
            &observed, &version);
    }
    if (!(target->flags & (EXUI_ROUTE_FOLDER | EXUI_ROUTE_CONTEXT | EXUI_ROUTE_SECTION)) &&
        target->renderer_view == EXUI_VIEW_GENERIC && target->legacy_page < 0)
        return EXUI_UNAVAILABLE;
    return EXUI_OK; /* Navigation only; this never authorizes an action. */
}

exui_result exui_zephyr_view_read(exui_zephyr *z, exui_zephyr_view *view)
{
    if (!view) return EXUI_INVALID;
    memset(view, 0, sizeof(*view));
    if (!valid(z) || !z->attached) return EXUI_UNAVAILABLE;
    const exui_route *current = exui_current(z->router, z->registry);
    exui_view_state *state = exui_current_view(z->router);
    if (!current || !state) return EXUI_INVALID;
    uint32_t width = z->lifecycle->rect.x + z->lifecycle->rect.width;
    view->layout = exui_arrange(EXUI_LAYOUT_COMPACT, width, z->lifecycle->rect.height);
    view->current = current;
    view->visible = z->lifecycle->visible != 0;
    view->can_back = (current->parent && *current->parent) || z->router->history_position;
    const exui_route *rows[EXUI_VISIBLE_ITEMS];
    size_t selected = state->selected_child == EXUI_NONE ? 0 : state->selected_child;
    exui_children(z->registry, current->id, 0, rows, EXUI_VISIBLE_ITEMS, &view->total_rows);
    if (selected >= view->total_rows) selected = 0;
    view->page = selected / EXUI_VISIBLE_ITEMS;
    view->row_count = exui_children(z->registry, current->id, view->page,
        rows, EXUI_VISIBLE_ITEMS, &view->total_rows);
    for (size_t i = 0; i < view->row_count; ++i) {
        exui_rect area = view->layout.hierarchy;
        uint32_t top = (uint32_t)(area.height * i / view->row_count);
        uint32_t bottom = (uint32_t)(area.height * (i + 1u) / view->row_count);
        view->rows[i].route = rows[i];
        view->rows[i].bounds = (exui_rect){area.x, area.y + top, area.width, bottom - top};
        view->rows[i].availability = availability(z, rows[i]);
        view->rows[i].selected = view->page * EXUI_VISIBLE_ITEMS + i == selected;
    }
    view->detail = view->row_count == 0;
    view->detail_result = EXUI_UNSUPPORTED;
    if (current->feature_id) {
        view->feature = exui_find_feature(z->registry, current->feature_id);
        view->detail_result = exui_read(z->registry, current->feature_id,
            &z->access, &view->observed, &view->version);
    } else if (view->detail) view->detail_result = availability(z, current);
    return EXUI_OK;
}

exui_result exui_zephyr_change(exui_zephyr *z, const char *feature,
    const exui_change *change, exui_version *version)
{
    if (version) memset(version, 0, sizeof(*version));
    if (!valid(z) || !z->attached || !z->focused || !z->lifecycle->visible)
        return EXUI_UNAVAILABLE;
    /* Single owner callback, once. No auto-retry or shadow configuration. */
    return exui_change_value(z->registry, feature, &z->access, change, version);
}

exui_result exui_zephyr_compose(const exui_zephyr *z,
    const struct exo_iris_view *base, const struct exo_iris_view *drawer,
    unsigned char *output, size_t capacity, size_t stride)
{
    if (!valid(z) || !z->attached || !base ||
        base->width != z->lifecycle->rect.x + z->lifecycle->rect.width ||
        base->height != z->lifecycle->rect.height) return EXUI_INVALID;
    struct exo_iris_view destination = {output, capacity, stride, base->width, base->height};
    size_t span = exo_iris_span(&destination);
    if (!span || exo_iris_overlap(z, sizeof(*z), output, span) ||
        exo_iris_overlap(z->lifecycle, sizeof(*z->lifecycle), output, span) ||
        exo_iris_overlap(z->capabilities, sizeof(*z->capabilities), output, span) ||
        exo_iris_overlap(z->registry, sizeof(*z->registry), output, span) ||
        exo_iris_overlap(z->router, sizeof(*z->router), output, span)) return EXUI_INVALID;
    if (!z->lifecycle->visible)
        return exo_iris_frame(base, NULL, 0, output, capacity, stride) ? EXUI_INVALID : EXUI_OK;
    if (!z->focused || !drawer ||
        exo_iris_overlap(drawer, sizeof(*drawer), output, span) ||
        drawer->width != z->lifecycle->rect.width ||
        drawer->height != z->lifecycle->rect.height) return EXUI_INVALID;
    struct exo_iris_layer layer = {*drawer, z->lifecycle->rect.x, z->lifecycle->rect.y};
    return exo_iris_frame(base, &layer, 1, output, capacity, stride) ? EXUI_INVALID : EXUI_OK;
}

static int module_key(const char *key)
{
    if (!key || !*key) return 0;
    for (unsigned i = 0; key[i]; ++i) {
        unsigned char c = (unsigned char)key[i];
        if (i >= 32 || !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_')) return 0;
    }
    return 1;
}

static exui_result add_route(exui_zephyr_module *out, const char *parent,
    const char *label, const char *target, const char *feature, uint16_t flags)
{
    size_t i = out->module.route_count;
    if (i >= EXUI_ZEPHYR_MODULE_ROUTES) return EXUI_CAPACITY;
    out->routes[i] = (exui_route){out->ids[i], parent, "zephyr", target,
        feature, label, label, 5, flags, -1, EXUI_VIEW_GENERIC};
    ++out->module.route_count;
    return EXUI_OK;
}

exui_result exui_zephyr_register_module(exui_registry *registry,
    exui_zephyr_module *out, const struct exo_zs_module *source,
    exui_zephyr_resolve_fn resolve, void *context)
{
    struct exo_zs_registry validation = {0};
    if (!registry || !out || out->registered || !source || !resolve ||
        !module_key(source->key) || exo_zs_register(&validation, source) ||
        !exui_find_route(registry, "zephyr/modules")) return EXUI_INVALID;
    memset(out, 0, sizeof(*out));
    int n = snprintf(out->module_id, sizeof(out->module_id), "zephyr.module.%s", source->key);
    if (n < 0 || (size_t)n >= sizeof(out->module_id)) return EXUI_INVALID;
    out->module.id = out->module_id;
    out->module.routes = out->routes;
    n = snprintf(out->ids[0], sizeof(out->ids[0]), "zephyr/modules/%s", source->key);
    if (n < 0 || (size_t)n >= sizeof(out->ids[0])) return EXUI_INVALID;
    exui_result result = add_route(out, "zephyr/modules", source->title, NULL, NULL, EXUI_ROUTE_FOLDER);
    if (result != EXUI_OK) return result;
    for (unsigned section = 0; section < EXO_ZS_SECTIONS; ++section) {
        size_t folder = out->module.route_count;
        n = snprintf(out->ids[folder], sizeof(out->ids[folder]),
            "zephyr/modules/%s/section-%u", source->key, section);
        if (n < 0 || (size_t)n >= sizeof(out->ids[folder])) return EXUI_INVALID;
        result = add_route(out, out->ids[0], source->sections[section].title,
            NULL, NULL, EXUI_ROUTE_FOLDER);
        if (result != EXUI_OK) return result;
        for (unsigned leaf = 0; leaf < source->sections[section].count; ++leaf) {
            const struct exo_zs_leaf *item = &source->sections[section].leaves[leaf];
            const char *target = NULL, *feature = NULL;
            result = resolve(context, item->action, &target, &feature);
            if (result != EXUI_OK && result != EXUI_UNAVAILABLE) return result;
            if (result == EXUI_OK) {
                if (!!target == !!feature) return EXUI_INVALID;
                if (target) {
                    const exui_route *registered = exui_find_route(registry, target);
                    if (!canonical(registry, registered)) return EXUI_INVALID;
                    /* A resolver may reuse its scratch strings on its next
                     * invocation. Keep the registered descriptor's identity,
                     * preserving alias semantics without retaining scratch. */
                    target = registered->id;
                } else {
                    const exui_feature *registered = exui_find_feature(registry, feature);
                    if (!registered) return EXUI_INVALID;
                    feature = registered->id;
                }
            } else target = feature = NULL;
            size_t slot = out->module.route_count;
            if (slot >= EXUI_ZEPHYR_MODULE_ROUTES) return EXUI_CAPACITY;
            n = snprintf(out->ids[slot], sizeof(out->ids[slot]),
                "zephyr/modules/%s/section-%u/leaf-%u", source->key, section, leaf);
            if (n < 0 || (size_t)n >= sizeof(out->ids[slot])) return EXUI_INVALID;
            result = add_route(out, out->ids[folder], item->title, target, feature,
                target ? EXUI_ROUTE_ALIAS : 0);
            if (result != EXUI_OK) return result;
        }
    }
    result = exui_register(registry, &out->module);
    if (result == EXUI_OK) out->registered = 1;
    return result;
}
