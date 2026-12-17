# Shared core source review — R20

Status: **source review complete; concrete findings corrected and frozen for independent reread**. No compilation, compiler probe, test executable, USB operation or firmware flash was performed during this review. Test cases below are written source, not claimed executions.

## Scope and provenance

Canonical source: `shared/exo_ui/core.{h,c}`, `theme.{h,c}`, `wire.{h,c}` and `tests/shared_ui_tests.c` in the isolated Companion checkout. The provider implementations, UI, Python gateway and active upstream projects were not modified by this review. Public types and ABI remain unchanged. Root owns the subsequent byte-identical upstream mirror and the compilation gate.

Registry/catalog, original Zephyr R07 lifecycle/R08 IRIS contracts and native MEAPI dispatch were read as dependencies. The separate adapter/dispatch report is `../exoboot-integration/docs/companion-shared-interface-review.md`. Base commit IDs and exact current file fingerprints are in `SHARED_CORE_SOURCE_FREEZE.json`.

## Corrected findings

| ID | Severity | Source | Finding and concrete correction |
|---|---|---|---|
| C1 | R20 blocker, medium | `core.c`, `exui_register` | Multi-hop alias cycles and absent alias targets could enter the registry. The entire chain now resolves against existing plus candidate descriptors before atomic admission. Forward references and cross-context aliases remain valid. |
| C2 | R20 blocker, medium | `core.c`, `exui_register` | A section could claim the Zephyr context while using a different root parent, bypassing the five-root admission limit and breaking section navigation. Contexts now resolve to parentless, non-alias context roots with matching IDs; descendants share their parent's context; direct context children must be sections; nested contexts, sections below non-contexts and alias parents are rejected. |
| C3 | R20 blocker, medium | `wire.c`, EVENTS | A keepalive could renew the editor lease before a future/zero cursor or insufficient response capacity was rejected. Cursor, authorization, required fields and full response capacity now pass before the sole `theme_touch` call. Errors have no lease mutation. |
| C4 | R20 blocker, medium | `theme.c`, snapshot replica | A snapshot could change values/editor/saved revision/supported fields while retaining the same session, owner epoch and revision. Same-version snapshots now require identical meaningful fields. New session or owner epoch starts a fresh observation path. Comparison does not depend on struct padding. |
| C5 | R20 blocker, medium | `theme.c`, event replica | Syntactically valid deltas could steal a live editor, invent a saved revision, save/cancel without an editor, or restore while editing. Replica acceptance now follows the transitions actually emitted by `theme_apply` and `theme_abort`, and applies the event only after every check succeeds. |
| C6 | Defensive correctness, medium | `core.c`, provider change result | A faulty provider could return success with a zero epoch/revision, or leave version bytes on an error. The wrapper calls it once, clears error metadata and rejects invalid success metadata. It does not retry, undo or reconstruct owner state. |

## Event semantics retained

PREVIEW preserves the saved revision and either starts an edit or continues the same origin/transaction. An actual no-op preview is valid: the request can select a field while the emitted difference mask is zero. SAVE and CANCEL require the current editor; SAVE publishes the new saved revision and has no changed values; CANCEL preserves the prior saved revision. RESTORE is valid with no active editor and publishes the new saved revision. Whether a previous saved configuration exists is private owner state and is not fabricated by the replica. Abort/lease expiration emits the same valid CANCEL transition without persistence.

Only values whose bits are set in `event.changed` are meaningful on the wire. The accepted difference mask must match actual changed values. Empty masks, omitted value payloads and an ordinary identical snapshot remain valid. A sequence gap still requires resynchronization; this policy was not changed.

## Addressed regression source

- Admission rejects alias cycles/missing targets, parent cycles, context spoofing, nested contexts, misplaced sections and children of aliases without changing the registry. A valid forward alias chain resolves into the other shell's existing canonical leaf.
- Existing duplicate/five-section bounds, provider authorization and negative enum coverage are retained.
- Provider fixtures exercise a dirty error output and success with an independently zero epoch or zero revision. Each case proves a single callback invocation and preserves the actual owner's mutation, avoiding a fake rollback assertion.
- Replica fixtures reject each same-version conflict and impossible event transition without changing the replica; accept real owner-generated Preview, Save, Restore and lease-expiration Cancel; and retain a valid no-op preview and explicit reconnect/new-epoch path.
- EVENTS fixtures verify invalid/future cursors, insufficient response capacity, wrong editor, missing origin, write denial and trailing bytes cannot extend the lease. A successful empty delta renews only the deadline and expires at the renewed time without persistence.
- FEATURE_READ/FEATURE_CHANGE fixtures exercise the actual new wire branches: bounded decoding, every truncated change request, exact lengths, absent registry, embedded NUL, authorization/write permissions, schema validation, owner compare-and-swap rejection and error replies. These use synthetic callbacks only.
- The router fixture now expects `zephyr/system` on first context alias entry, matching the existing policy of selecting the first section. The parent's earlier `early_route = EXUI_ROUTE_CONTEXT` correction is retained.

## Other reviewed properties

Admission remains transactional and descriptor lifetimes remain caller-owned. Route/history serialization stores canonical IDs, checks exact bounds, rejects aliases/duplicates and skips views for removed modules without resurrecting modules. Views, history, roots and response/event buffers are bounded. Provider changes remain delegated under the owner's compare-and-swap; shared code does not implement device hardware policy. Theme persistence precedes publication; failed persistence does not publish a successful event. Event-ring overflow requests a snapshot. Mutation replies reserve sufficient space before invoking the owner.

The serialized-owner requirement is material: shared registry/theme code does not add locks, threads, transport or timers. Platform adapters must serialize owner access and supply a monotonic clock. Capability negotiation remains required before the new MA_INTERFACE extension is used on any physical firmware; the user's reported flashed version is not evidence that this source is installed.

## Verification boundary

All reviewed source was read after the fixes. A bounded text check found no trailing whitespace and confirmed final newlines in these scoped files. Canonical Zephyr adapter copies compare byte-identical with the isolated firmware mirror. The shared core mirror is intentionally left to root after independent reread. Source inspection found no remaining blocker within this scope; compiler/runtime, whole-integration and physical-device acceptance are separate pending gates. This report does not approve deployment or claim the absent installed OS overlay binding exists.

## Frozen source fingerprints

### Core

| File | SHA-256 |
|---|---|
| `shared/exo_ui/core.h` | `41c0979f357b157b25d3d4d8ced437c259773a5caca06be863a75368db96ef8c` |
| `shared/exo_ui/core.c` | `a2b628642217ec531158739888c460649309a988cd870ee91100b158acd679fc` |
| `shared/exo_ui/theme.h` | `d404075f6d497e87276429f7268e9cf04d2bf682791f6428c700014b396673ed` |
| `shared/exo_ui/theme.c` | `888e135488c8d43572fd31d299337c8ff25eb13af9e5bfc78bcc15dfcc47deb1` |
| `shared/exo_ui/wire.h` | `ad271deb256e137a547058c2782871c76aac8b62f51bb14dffc15be6c1192dfe` |
| `shared/exo_ui/wire.c` | `dd2195124ecc2e9c3cb1049630a7685824b9b69d208ee8cfece6ab49cdee92c6` |
| `tests/shared_ui_tests.c` | `1e686d460fc477ede2c7d5bfc4778edf7a75c47842104397912c6cbf2bf5545d` |

### Adapter

| File | SHA-256 |
|---|---|
| `shared/exo_ui/zephyr_interface.h` | `502a4ac8ad180162b54d91c8501befc41a2c6d9ab05c011b9d7bf1143f60786b` |
| `shared/exo_ui/zephyr_interface.c` | `403b88b841436e5a1992ae814c6763b86de1f9598bc91473bf254ff59c40e180` |
| `tests/zephyr_interface_tests.c` | `92e64a4a8297a10557025c6065e3e698e60572bd97be95c8e0a6a9fe83526b00` |

### Firmware

| File | SHA-256 |
|---|---|
| `exoboot/remote/meapi_link.h` | `6b7d1bf1c0c105d278fd545b25ccd1f2eb1d9940b31dd63d6cea053c68fa12b4` |
| `tests/exoboot_meapi_link.c` | `020368d4e6de5a44c23a95e9212685b4dc6730ae6a09d8255bb8dac7e237a7f9` |
| `docs/companion-shared-interface-review.md` | `28b5055f45f1d9f8f77144f04d31e5acd4223253244eccb8f206de7082404c34` |

