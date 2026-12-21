/* SPDX-License-Identifier: MIT */
#include "native-output-route.h"

static int host_equal(P1RouteHost a, P1RouteHost b) {
    return a.epoch == b.epoch && a.render_device == b.render_device &&
        a.render_file == b.render_file;
}
static int format_equal(P1RouteFormat a, P1RouteFormat b) {
    return a.fourcc == b.fourcc && a.modifier == b.modifier &&
        a.modifier_known == b.modifier_known;
}
static int source_equal(P1RouteSource a, P1RouteSource b) {
    return host_equal(a.host, b.host) && format_equal(a.format, b.format) &&
        a.frame == b.frame && a.layout == b.layout;
}
static int same_path(const P1RouteState *a, const P1RouteState *b) {
    return a->display_device == b->display_device && a->connector == b->connector &&
        a->crtc == b->crtc && a->plane == b->plane;
}
static int state_equal(const P1RouteState *a, const P1RouteState *b) {
    return same_path(a, b) && source_equal(a->source, b->source) &&
        a->display_file == b->display_file && a->mode == b->mode &&
        a->properties == b->properties && a->framebuffer == b->framebuffer &&
        a->sync == b->sync && a->sync_contract == b->sync_contract;
}
static int proven(const P1RouteProof *p, const P1RouteState *s) {
    return p->success == P1_FACT_YES && state_equal(&p->key, s);
}
static int conflicts(const P1RouteCandidate *a, const P1RouteCandidate *b) {
    const P1RouteState *x = &a->requested, *y = &b->requested;
    if (x->display_device != y->display_device)
        return x->display_file == y->display_file;
    if (same_path(x, y) || a->kms != b->kms) return 1;
    if (x->connector == y->connector && a->connected && b->connected &&
        a->connected != b->connected) return 1;
    if (a->active_connector_crtc == P1_FACT_YES && b->active_connector_crtc == P1_FACT_YES) {
        if (x->connector == y->connector && x->crtc != y->crtc) return 1;
        if (x->crtc == y->crtc && a->current_mode != b->current_mode) return 1;
    }
    return 0;
}

/* Zero excludes a known unsuitable path. Missing or failed observations
 * invalidate the entire snapshot, even after finding a usable candidate. */
static int qualify(const P1RouteQuery *q, const P1RouteCandidate *c) {
    const P1RouteState *s = &c->requested;
    if (!source_equal(q->source, s->source) || !s->display_device ||
        !s->display_file || !s->connector || !s->crtc || !s->plane ||
        s->connector == s->crtc || s->connector == s->plane || s->crtc == s->plane)
        return -1;
    int local = s->display_device == q->host.render_device;
    if (!local && s->display_file == q->host.render_file) return -1;
    if (local && c->kms != q->renderer_has_kms) return -1;
    const P1RouteFact facts[] = {
        c->kms, c->compatible_pair, c->connected, c->active_connector_crtc,
        c->available_plane_for_crtc, c->supports_format_pair
    };
    int excluded = 0;
    for (size_t i = 0; i < sizeof facts / sizeof facts[0]; ++i) {
        if (excluded) {
            if (facts[i] != P1_FACT_UNKNOWN) return -1;
        } else if (facts[i] == P1_FACT_NO) excluded = 1;
        else if (facts[i] != P1_FACT_YES) return -1;
    }
    if (c->supports_format_pair && !format_equal(s->source.format, c->checked_pair))
        return -1;
    if (excluded) {
        if (c->imported.success || c->synchronized.success || c->tested.success ||
            c->producer_ready_contract || c->release_contract ||
            c->atomic_test_only_without_modeset) return -1;
        return 0;
    }
    if (local != (q->renderer_has_kms == P1_FACT_YES) ||
        !s->mode || s->mode != c->current_mode || !s->properties ||
        !s->framebuffer || s->framebuffer == s->plane ||
        s->framebuffer == s->connector || s->framebuffer == s->crtc ||
        !s->sync_contract || (s->sync != P1_SYNC_EXPLICIT && s->sync != P1_SYNC_IMPLICIT) ||
        c->producer_ready_contract != P1_FACT_YES || c->release_contract != P1_FACT_YES ||
        c->atomic_test_only_without_modeset != P1_FACT_YES ||
        !proven(&c->imported, s) || !proven(&c->synchronized, s) || !proven(&c->tested, s))
        return -1;
    return 1;
}

P1OutputRoute p1_native_output_route(const P1RouteQuery *q) {
    const P1OutputRoute none = {0};
    if (!q || !q->host.epoch || !q->host.render_device || !q->host.render_file)
        return none;
    if (q->owner == P1_OWNER_NVIDIA_STREAM) {
        const P1RouteStream *s = q->bound;
        if (!s || !host_equal(q->host, s->host) || !s->owner || s->owner != q->owner_token ||
            !s->display_device || !s->egl_display || !s->stream ||
            !s->output_layer || !s->native_state) return none;
        return (P1OutputRoute){.kind=P1_ROUTE_KEEP_STREAM, .stream=*s};
    }
    if (q->owner != P1_OWNER_FREE || q->owner_token || q->bound ||
        (q->renderer_has_kms != P1_FACT_NO && q->renderer_has_kms != P1_FACT_YES) ||
        q->inventory_complete != P1_FACT_YES || !q->candidates ||
        !q->count || q->count > P1_ROUTE_MAX_CANDIDATES) return none;
    const P1RouteSource *source = &q->source;
    if (!host_equal(q->host, source->host) || !source->frame || !source->layout ||
        !source->format.fourcc || source->format.fourcc == UINT32_MAX ||
        source->format.modifier_known != P1_FACT_YES ||
        source->format.modifier == UINT64_C(0x00ffffffffffffff) ||
        source->format.modifier == UINT64_MAX) return none;

    const P1RouteState *selected = NULL;
    for (size_t i = 0; i < q->count; ++i) {
        const P1RouteCandidate *c = &q->candidates[i];
        for (size_t j = 0; j < i; ++j)
            if (conflicts(c, &q->candidates[j])) return none;
        int valid = qualify(q, c);
        if (valid < 0 || (valid && selected)) return none;
        if (valid) selected = &c->requested;
    }
    if (!selected) return none;
    P1RouteKind kind = q->renderer_has_kms == P1_FACT_YES ?
        P1_ROUTE_LOCAL_KMS : P1_ROUTE_SPLIT_KMS;
    return (P1OutputRoute){.kind=kind, .kms=*selected};
}

int p1_native_output_route_current(const P1OutputRoute *r, const P1RouteQuery *q) {
    if (!r || r->kind == P1_ROUTE_NONE) return 0;
    P1OutputRoute now = p1_native_output_route(q);
    if (r->kind != now.kind) return 0;
    if (r->kind != P1_ROUTE_KEEP_STREAM) return state_equal(&r->kms, &now.kms);
    const P1RouteStream *a = &r->stream, *b = &now.stream;
    return host_equal(a->host, b->host) && a->owner == b->owner &&
        a->display_device == b->display_device && a->egl_display == b->egl_display &&
        a->stream == b->stream && a->output_layer == b->output_layer &&
        a->native_state == b->native_state;
}
