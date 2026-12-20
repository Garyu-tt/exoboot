/* SPDX-License-Identifier: MIT */
#ifndef P1_NATIVE_OUTPUT_ROUTE_H
#define P1_NATIVE_OUTPUT_ROUTE_H
#include <stddef.h>
#include <stdint.h>

/* Metadata only. Tokens identify live, immutable caller records, never raw fds.
 * All tokens and KMS object IDs are nonzero. A known LINEAR modifier is zero. */
enum { P1_ROUTE_MAX_CANDIDATES = 64 };
typedef enum {
    P1_FACT_UNKNOWN, P1_FACT_NO, P1_FACT_YES, P1_FACT_ERROR
} P1RouteFact;
typedef enum {
    P1_OWNER_UNKNOWN, P1_OWNER_FREE, P1_OWNER_NVIDIA_STREAM, P1_OWNER_OTHER
} P1RouteOwner;
typedef enum {
    P1_SYNC_UNKNOWN, P1_SYNC_EXPLICIT, P1_SYNC_IMPLICIT
} P1RouteSync;
typedef enum {
    P1_ROUTE_NONE, P1_ROUTE_KEEP_STREAM, P1_ROUTE_LOCAL_KMS, P1_ROUTE_SPLIT_KMS
} P1RouteKind;

typedef struct {
    uint64_t epoch, render_device, render_file;
} P1RouteHost;
typedef struct {
    P1RouteHost host;
    uint64_t owner, display_device, egl_display, stream, output_layer, native_state;
} P1RouteStream;
typedef struct {
    uint32_t fourcc;
    uint64_t modifier;
    P1RouteFact modifier_known;
} P1RouteFormat;
typedef struct {
    P1RouteHost host;
    P1RouteFormat format;
    uint64_t frame, layout; /* content generation and immutable per-plane layout */
} P1RouteSource;
typedef struct {
    P1RouteSource source;
    uint64_t display_device, display_file, mode, properties, sync_contract;
    uint32_t connector, crtc, plane, framebuffer;
    P1RouteSync sync;
} P1RouteState;

typedef struct {
    P1RouteState key; /* record by value at the time of each observation */
    P1RouteFact success;
} P1RouteProof;
typedef struct {
    P1RouteState requested;
    uint64_t current_mode;
    /* Evaluate in this order. A definitive NO leaves later facts UNKNOWN
     * and proofs absent. A missing result before that point aborts selection. */
    P1RouteFact kms, compatible_pair, connected, active_connector_crtc;
    P1RouteFact available_plane_for_crtc, supports_format_pair;
    P1RouteFormat checked_pair;
    P1RouteProof imported, synchronized, tested;
    P1RouteFact producer_ready_contract, release_contract;
    P1RouteFact atomic_test_only_without_modeset;
} P1RouteCandidate;

typedef struct {
    P1RouteHost host;
    P1RouteOwner owner;
    uint64_t owner_token;
    const P1RouteStream *bound;
    /* Ignored while a stream is bound. KMS capability is for the physical
     * renderer, not the set of commands permitted on a render-node fd. */
    P1RouteFact renderer_has_kms, inventory_complete;
    P1RouteSource source;
    const P1RouteCandidate *candidates;
    size_t count;
} P1RouteQuery;
typedef struct {
    P1RouteKind kind;
    P1RouteStream stream;
    P1RouteState kms;
} P1OutputRoute;

/* Serialized snapshots only. No acquisition, modesetting or ownership changes. */
P1OutputRoute p1_native_output_route(const P1RouteQuery *);
int p1_native_output_route_current(const P1OutputRoute *, const P1RouteQuery *);
#endif
