/* SPDX-License-Identifier: MIT */
#include "native-output-route.h"
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;
#define CHECK(expr) do { ++checks; if (!(expr)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)
#define YES P1_FACT_YES
#define NO P1_FACT_NO
#define UNKNOWN P1_FACT_UNKNOWN
#define ERROR_FACT P1_FACT_ERROR

typedef struct {
    P1RouteQuery q;
    P1RouteStream stream;
    P1RouteCandidate c[P1_ROUTE_MAX_CANDIDATES];
} Fixture;

static void bind_proofs(P1RouteCandidate *c) {
    c->imported = c->synchronized = c->tested = (P1RouteProof){c->requested, YES};
}
static void setup(Fixture *f) {
    const P1RouteHost host = {101, 201, 301};
    const P1RouteSource source = {
        host, {UINT32_C(0x34325258), UINT64_C(0x0300000000000011), YES}, 401, 501
    };
    f->q = (P1RouteQuery){
        .host=host, .owner=P1_OWNER_FREE, .renderer_has_kms=NO,
        .inventory_complete=YES, .source=source, .candidates=f->c, .count=1
    };
    f->stream = (P1RouteStream){host, 700, 202, 702, 703, 704, 705};
    f->c[0] = (P1RouteCandidate){
        .requested={source, 202, 302, 502, 503, 504, 31, 32, 33, 34, P1_SYNC_EXPLICIT},
        .current_mode=502, .kms=YES, .compatible_pair=YES, .connected=YES,
        .active_connector_crtc=YES, .available_plane_for_crtc=YES,
        .supports_format_pair=YES, .checked_pair=source.format,
        .producer_ready_contract=YES, .release_contract=YES,
        .atomic_test_only_without_modeset=YES
    };
    bind_proofs(&f->c[0]);
}
static void activate(Fixture *f) {
    f->q.owner = P1_OWNER_NVIDIA_STREAM;
    f->q.owner_token = f->stream.owner;
    f->q.bound = &f->stream;
}
static void rejected(const Fixture *f) {
    P1OutputRoute r = p1_native_output_route(&f->q);
    CHECK(r.kind == P1_ROUTE_NONE && !r.stream.owner && !r.kms.display_device);
    CHECK(!p1_native_output_route_current(&r, &f->q));
}
#define DENY(change) do { setup(&f); change; rejected(&f); } while (0)

static void ownership(void) {
    Fixture f;
    setup(&f);
    CHECK(p1_native_output_route(NULL).kind == P1_ROUTE_NONE);
    CHECK(!p1_native_output_route_current(NULL, &f.q));
    P1OutputRoute kms = p1_native_output_route(&f.q);
    activate(&f);
    P1OutputRoute keep = p1_native_output_route(&f.q);
    CHECK(keep.kind == P1_ROUTE_KEEP_STREAM && keep.stream.stream == 703);
    CHECK(!keep.kms.display_device && !p1_native_output_route_current(&kms, &f.q));
    f.q.candidates = NULL;
    f.q.count = SIZE_MAX;
    f.q.renderer_has_kms = ERROR_FACT;
    CHECK(p1_native_output_route_current(&keep, &f.q));
    f.stream.output_layer++;
    CHECK(!p1_native_output_route_current(&keep, &f.q));
    DENY(f.q.owner = P1_OWNER_UNKNOWN);
    DENY(f.q.owner = P1_OWNER_OTHER);
    DENY(f.q.bound = &f.stream);
    DENY(f.q.owner_token = 701);
    DENY(activate(&f); f.q.bound = NULL);
    DENY(activate(&f); f.q.owner_token++);
    DENY(activate(&f); f.stream.host.epoch++);
    DENY(activate(&f); f.stream.host.render_device++);
    DENY(activate(&f); f.stream.host.render_file++);
    DENY(activate(&f); f.stream.display_device = 0);
    DENY(activate(&f); f.stream.egl_display = 0);
    DENY(activate(&f); f.stream.stream = 0);
    DENY(activate(&f); f.stream.output_layer = 0);
    DENY(activate(&f); f.stream.native_state = 0);
}

static void topology(void) {
    Fixture f;
    setup(&f);
    P1RouteCandidate *c = &f.c[0];
    P1OutputRoute split = p1_native_output_route(&f.q);
    CHECK(split.kind == P1_ROUTE_SPLIT_KMS && split.kms.display_device == 202);
    CHECK(!split.stream.owner && p1_native_output_route_current(&split, &f.q));
    CHECK(!p1_native_output_route_current(&split, NULL));
    f.q.renderer_has_kms = YES;
    c->requested.display_device = f.q.host.render_device;
    c->requested.sync = P1_SYNC_IMPLICIT;
    c->requested.source.format.modifier = 0; /* explicitly known LINEAR */
    f.q.source = c->requested.source;
    c->checked_pair = f.q.source.format;
    bind_proofs(c);
    CHECK(p1_native_output_route(&f.q).kind == P1_ROUTE_LOCAL_KMS);
    CHECK(!p1_native_output_route_current(&split, &f.q));
    DENY(f.q.host.epoch = 0);
    DENY(f.q.host.render_device = 0);
    DENY(f.q.host.render_file = 0);
    DENY(f.q.count = 0);
    DENY(f.q.count = P1_ROUTE_MAX_CANDIDATES + 1);
    DENY(f.q.count = SIZE_MAX);
    DENY(f.q.candidates = NULL);
    DENY(f.q.inventory_complete = NO);
    DENY(f.q.inventory_complete = UNKNOWN);
    DENY(f.q.renderer_has_kms = ERROR_FACT);
    DENY(f.q.renderer_has_kms = UNKNOWN);
    DENY(f.q.renderer_has_kms = YES);
    DENY(c->requested.display_device = f.q.host.render_device; bind_proofs(c));
    DENY(c->requested.display_file = f.q.host.render_file; bind_proofs(c));
    DENY(c->requested.connector = c->requested.crtc; bind_proofs(c));
    DENY(c->requested.plane = c->requested.framebuffer; bind_proofs(c));
    DENY(c->current_mode++);
    DENY(c->requested.mode = c->current_mode = 0; bind_proofs(c));
    DENY(f.q.source.frame++);
    DENY(f.q.source.layout++);
    DENY(f.q.source.host.epoch++);
    DENY(c->checked_pair.fourcc++);
    DENY(c->checked_pair.modifier++);
    DENY(c->checked_pair.modifier_known = UNKNOWN);
    DENY(c->kms = NO);
    DENY(c->compatible_pair = NO);
    DENY(c->connected = NO);
    DENY(c->active_connector_crtc = NO);
    DENY(c->available_plane_for_crtc = NO);
    DENY(c->supports_format_pair = NO);
    DENY(c->imported.success = NO);
    DENY(c->synchronized.success = ERROR_FACT);
    DENY(c->tested.success = NO);
    DENY(c->producer_ready_contract = UNKNOWN);
    DENY(c->release_contract = NO);
    DENY(c->atomic_test_only_without_modeset = NO);
    DENY(c->requested.sync = P1_SYNC_IMPLICIT; bind_proofs(c); c->release_contract = UNKNOWN);
#define INVALID(field,value) DENY(c->requested.field = value; f.q.source = c->requested.source; \
    c->checked_pair = f.q.source.format; bind_proofs(c))
    INVALID(source.frame, 0);
    INVALID(source.layout, 0);
    INVALID(source.format.fourcc, 0);
    INVALID(source.format.modifier_known, UNKNOWN);
    INVALID(source.format.modifier, UINT64_C(0x00ffffffffffffff));
    INVALID(source.format.modifier, UINT64_MAX);
    INVALID(display_device, 0);
    INVALID(display_file, 0);
    INVALID(properties, 0);
    INVALID(sync_contract, 0);
    INVALID(sync, P1_SYNC_UNKNOWN);
    INVALID(sync, (P1RouteSync)99);
    INVALID(plane, 0);
    INVALID(crtc, 0);
    INVALID(connector, 0);
    INVALID(framebuffer, 0);
#undef INVALID
}

static void stale_proofs(void) {
    Fixture f;
    setup(&f);
    P1RouteCandidate *c = &f.c[0];
    P1RouteProof *proofs[] = {&c->imported, &c->synchronized, &c->tested};
    for (size_t i = 0; i < 3; ++i) {
        P1RouteProof *p = proofs[i];
        DENY(p->success = UNKNOWN);
#define STALE(field) DENY(++p->key.field)
        STALE(source.host.epoch);
        STALE(source.host.render_device);
        STALE(source.host.render_file);
        STALE(source.frame);
        STALE(source.layout);
        STALE(source.format.fourcc);
        STALE(source.format.modifier);
        STALE(source.format.modifier_known);
        STALE(display_device);
        STALE(display_file);
        STALE(mode);
        STALE(properties);
        STALE(sync_contract);
        STALE(connector);
        STALE(crtc);
        STALE(plane);
        STALE(framebuffer);
        STALE(sync);
#undef STALE
    }
    setup(&f);
    P1OutputRoute old = p1_native_output_route(&f.q);
    c->requested.properties++; /* same object IDs, different rectangles */
    bind_proofs(c);
    CHECK(p1_native_output_route(&f.q).kind == P1_ROUTE_SPLIT_KMS);
    CHECK(!p1_native_output_route_current(&old, &f.q));
}

static void inventory(void) {
    Fixture f;
    setup(&f);
    P1RouteCandidate *a = &f.c[0], *b = &f.c[1];
    f.q.count = 2;
    *b = *a;
    rejected(&f);
    b->requested.display_device++;
    bind_proofs(b);
    rejected(&f); /* same file token on two devices */
    b->requested.display_file++;
    bind_proofs(b);
    rejected(&f); /* two compatible controllers */
    b->tested.success = ERROR_FACT;
    rejected(&f); /* never select the first and ignore a later failure */
    b->imported.success = b->synchronized.success = b->tested.success = UNKNOWN;
    b->producer_ready_contract = b->release_contract = UNKNOWN;
    b->atomic_test_only_without_modeset = UNKNOWN;
    b->connected = UNKNOWN;
    rejected(&f);
    b->connected = NO;
    rejected(&f); /* contradictory facts after a definitive exclusion */
    b->active_connector_crtc = b->available_plane_for_crtc = UNKNOWN;
    b->supports_format_pair = UNKNOWN;
    CHECK(p1_native_output_route(&f.q).kms.display_device == 202);
    b->active_connector_crtc = ERROR_FACT;
    rejected(&f);
    b->connected = b->active_connector_crtc = b->available_plane_for_crtc = YES;
    b->supports_format_pair = NO;
    CHECK(p1_native_output_route(&f.q).kms.display_device == 202);
    b->checked_pair.modifier++;
    rejected(&f); /* a stale negative cannot resolve ambiguity */
    b->checked_pair = a->checked_pair;
    P1RouteCandidate t = *b;
    *b = *a; *a = t;
    CHECK(p1_native_output_route(&f.q).kms.display_device == 202);
    f.q.count = P1_ROUTE_MAX_CANDIDATES;
    for (size_t i = 2; i < f.q.count; ++i) {
        f.c[i] = *a;
        f.c[i].requested.plane += (uint32_t)i;
    }
    CHECK(p1_native_output_route(&f.q).kms.display_device == 202);
    f.c[f.q.count - 1].compatible_pair = ERROR_FACT;
    rejected(&f);
}

static void exclusions(void) {
    Fixture f;
    for (unsigned i = 0; i < 6; ++i) {
        setup(&f);
        f.q.count = 2;
        P1RouteCandidate *b = &f.c[1];
        *b = (P1RouteCandidate){.requested=f.c[0].requested, .current_mode=502,
                                .checked_pair=f.q.source.format};
        b->requested.display_device++;
        b->requested.display_file++;
        P1RouteFact *facts[] = {
            &b->kms, &b->compatible_pair, &b->connected, &b->active_connector_crtc,
            &b->available_plane_for_crtc, &b->supports_format_pair
        };
        for (unsigned j = 0; j < i; ++j) *facts[j] = YES;
        rejected(&f);
        *facts[i] = ERROR_FACT;
        rejected(&f);
        *facts[i] = NO;
        CHECK(p1_native_output_route(&f.q).kms.display_device == 202);
    }
}

int main(void) {
    ownership();
    topology();
    stale_proofs();
    inventory();
    exclusions();
    printf("native-output-route PASS checks=%u\n", checks);
    return 0;
}
