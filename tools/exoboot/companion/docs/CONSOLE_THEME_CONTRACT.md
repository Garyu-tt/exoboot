# Console theme contract — shared interface integration preview

Status: **implemented source contract under integration review**, 0.2.0,
2026-12-17. This replaces the earlier read-only proposal based on master
`fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`. The new opcode is now explicitly
implemented in the isolated firmware patch; it is no longer an unassigned
proposal. This document does not claim that the patch is installed or physically
validated on the owner's console.

## 1. Provenance and capability boundary

The current base is isolated merge
`575b521debadb94074cf71643db8207a4ccdf3e0`, with parents
`46b741f4f51efd6525c22e1aa53caa2538a34815` (five-root UI) and
`b5d8e78b9165b5c0f2d339a3a222ab21d375ded6` (ASMODEUS/Zephyr reconciliation).
The shared-interface extension is additional source on that base. The older
master survey correctly found no theme getter in its exact tree; that historical
absence must not be applied to the newly implemented patch.

The canonical implementation is Companion
[`shared/exo_ui/theme.h`](../shared/exo_ui/theme.h),
[`theme.c`](../shared/exo_ui/theme.c),
[`wire.h`](../shared/exo_ui/wire.h) and
[`wire.c`](../shared/exo_ui/wire.c), mirrored into firmware `exoboot/interface`.
The native owner lives in `nyx/nyx_gui/interface_owner.c`; the firmware dispatcher
and header are `bdk/usb/usb_gadget_exr.c` and `exoboot/remote/meapi_admin.h`.
The management-lane predicate in `meapi_link.h` explicitly routes the new command.
No active parallel project or physical device was changed by this source work.

**`MA_INTERFACE=0x21e` is a new negotiated extension.** Every request, including
PROBE and read operations, passes through the existing owner HMAC/session checks.
Companion requires successful PROBE in the exact current authenticated session
before snapshots, events or writes. Old firmware without the extension stays
Unsupported and uses the selected local appearance. Guest and offline sessions
do not negotiate privileged theme operations.

The owner reports having flashed the required version; the exact installed
commit remains unknown. Physical theme acceptance is NOT_RUN. HELLO, PING's
opaque word 3 and INFO's implementation revision/route are not theme capability
evidence. INFO remains a route/implementation observation, not a palette or theme
identifier. The Windows source-reference string is likewise not device evidence.

## 2. One owner, validated replicas

The serialized console owner holds:

- a nonzero owner epoch and monotonic live revision;
- a saved revision, current values and saved values;
- the current editor origin/transaction, if any;
- a bounded event ring and successful-request deduplication receipts;
- the previous saved configuration for the current owner's Restore operation;
- an explicit supported-field mask and a persistence callback.

Companion and browser views observe that owner. They do not persist an independent
console-authoritative theme or reconstruct hardware/configuration ownership.
The shared registry/router supplies stable parameter and navigation definitions;
renderers apply the subset they implement.

A snapshot carries owner epoch/revision, saved revision, supported mask, editor
origin/transaction and all 30 values. Companion binds it additionally to the
nonzero host session epoch. Disconnect, key/mode replacement, unavailable provider
or a new transport session invalidates that observation. Same session, owner epoch
and revision cannot carry different values or editor metadata: conflicting
same-version snapshots are rejected. A new session/epoch starts an explicit
fresh observation path.

A visible Synced state requires a validated current snapshot, current session
and enabled synchronization. Source-derived Obsidian colors, an imported INI,
a screenshot or a remembered preference never satisfy that requirement. Local
appearance remains available when synchronization is disabled or unsupported;
renderer accessibility/high-contrast behavior remains local policy.

## 3. Schema 1: 30 bounded fields

All schema values are uint32. IDs are fixed by `exui_theme_field`, not inferred
from their order in a UI control. The first fourteen fields are 24-bit RGB roles:

| ID | Field | Source default |
|---|---|---|
| 0 | `palette.base` | `#0A0E15` |
| 1 | `palette.chrome` | `#131A24` |
| 2 | `palette.surface` | `#141D29` |
| 3 | `palette.border` | `#293749` |
| 4 | `palette.active` | `#153D50` |
| 5 | `palette.accent` | `#65CFFF` |
| 6 | `palette.text` | `#E4EAF2` |
| 7 | `palette.muted` | `#9DAFC3` |
| 8 | `palette.disabled` | `#30363D` |
| 9 | `palette.disabled_text` | `#A0A0A0` |
| 10 | `palette.deep` | `#090C12` |
| 11 | `palette.raised` | `#182330` |
| 12 | `palette.accent_mid` | `#49A9D5` |
| 13 | `palette.accent_dark` | `#387A9E` |

The source palette originates from `bdk/exo_ui_theme.h`; the common schema keeps
these defaults. Choosing them without a console is source-based branding, not
synchronization.

| ID | Field | Valid schema values |
|---|---|---|
| 14 | `resources.font` | 0, built-in resource only |
| 15 | `resources.icons` | 0, built-in resource only |
| 16 | `surface.opacity` | 0..255 |
| 17 | `metrics.text_scale` | 50..200 percent |
| 18 | `metrics.spacing` | 0..64 |
| 19 | `metrics.row_height` | 24..128 |
| 20 | `metrics.radius` | 0..24 |
| 21 | `metrics.focus_width` | 1..8 |
| 22 | `animation.duration_ms` | 0..1000 ms |
| 23 | `animation.reduced_motion` | 0 or 1 |
| 24 | `resources.wallpaper` | 0, built-in resource only |
| 25 | `graph.line` | 24-bit RGB |
| 26 | `graph.fill` | 24-bit RGB |
| 27 | `legacy.background` | 24-bit RGB |
| 28 | `legacy.hue` | 0..359; zero uses the legacy neutral-color path |
| 29 | `appearance.dark` | 0 or 1 |

Unknown fields/high mask bits and out-of-range values are rejected. Nonzero
font/icon/wallpaper resource IDs return Unsupported; no unverified file/resource
loader is implied. A known schema field may still be unavailable on a given owner.

### Renderer support is narrower than the schema

PROBE and SNAPSHOT carry the owner's supported-field mask. An edit whose mask
contains unsupported fields is rejected; its presence in the editor's field list
does not make it writable. A renderer also has its own applied subset:

| Renderer/source | Currently applied subset |
|---|---|
| Native Nyx binding | The 14 color roles, legacy background/hue and dark appearance; its `NYX_THEME_FIELDS` does not claim metrics, font resources, wallpaper or animation support |
| Companion Direct2D | Colors, dark appearance, graph colors, animation duration and reduced motion, where the owner supports them; remaining layout/resource fields are not claimed to alter this renderer |
| Existing web page adapter | Supported color roles, graph colors and CSS color scheme; it observes the owner and updates existing properties rather than rebuilding KVM/navigation |
| Synthetic Zephyr host fixture | Its declared color/opacity subset on a generated frame; this does not describe an installed OS compositor |

The effective applied set is the intersection of validated owner support and
renderer implementation. Different rendering APIs need not produce pixel-identical
fonts, layout, opacity or animation. Physical support and rendering behavior still
need acceptance on the actual installed revision.

Companion currently uses Segoe UI through DirectWrite/GDI. Upstream
`interui_20.c`/`interui_30.c` contain ASCII bitmap descriptors from
`Inter-UI-Regular-stretched.ttf`, not a redistributable source font file in this
repository. There is no completed desktop font port; Russian rendering uses the
desktop font/fallback path. Built-in resource ID 0 must not be advertised as a
matching external font package.

## 4. Explicit editing, CAS and lease semantics

Each mutation includes the expected owner epoch/revision, nonzero origin,
request ID and transaction. The existing owner serializes the comparison and
change. A conflict refreshes the observation before another explicit user choice;
a stale request is never silently rewritten and replayed against a newer version.

| Operation | Owner behavior |
|---|---|
| Preview | Validate changed fields, change live values and acquire/continue the same editor transaction; no persistent storage write |
| Save | Require the active matching editor; persist current values before publishing success; advance saved revision and release the editor |
| Cancel | Require the matching editor; restore saved values, leave saved revision unchanged and release the editor; no persistent write |
| Restore | Require no active editor and an available previous saved configuration; persist that configuration, advance saved revision and publish the event |

The previous configuration is bounded owner state for this theme operation,
not an unlimited durable history and not firmware A/B recovery. An owner without
a persistence callback cannot Save/Restore. Missing previous state is Unavailable.
A second origin/transaction cannot take over an active editor.

A valid Preview request can select a value already equal to the current one;
its event then has a zero difference mask while still advancing the revision and
holding the editor. SAVE also has no changed values. Only fields named in an
event's `changed` mask are meaningful on the wire. Replicas verify the actual
mask/differences, editor transition and saved-revision transition before applying
anything. Invalid events do not partially update the replica.

The owner retains 32 events and up to eight successful-request receipts. Consumers
receive at most two events per wire reply. Duplicate committed requests can return
the original receipt while present in that bounded deduplication cache; reusing an
ID for different content conflicts. Host code still never automatically retries
an uncertain mutation. An event gap/overflow requires a fresh owner snapshot,
not guessed intermediate values or a local saved copy.

An edit has a **30,000 ms preview lease**. The platform supplies a monotonic clock
and calls `exui_theme_tick`; a matching keepalive renews the lease. Cursor,
authorization, required fields and reply capacity are validated before renewal.
Lease expiration or an owner-disconnect abort restores saved values and emits
Cancel without persistence. A platform that stops calling its owner loop cannot
claim timely lease processing. This editing lease is entirely separate from the
unqualified autonomous 60-second boot rollback.

## 5. Exact extension envelope and negotiation

The existing signed MEAPI body starts with `0x21e`, followed by command and
shared ABI, all LE32. ABI is 1. Maximum request body and extension reply are
480 bytes; the ordinary MEAPI receipt/generation/sequence/CRC checks still apply.
The outer successful receipt reports A=1 and B=the extra-byte count.

| Command | Request body | Successful extension reply |
|---|---|---|
| 1 — PROBE | 12 bytes | 40 bytes: header plus theme schema, field count, registry ABI, capabilities and supported mask |
| 2 — SNAPSHOT | 12 bytes | 184 bytes: header, six LE64 metadata words and 30 LE32 values |
| 3 — EVENTS | 28 bytes, or 44 with editor origin/transaction keepalive | Header/count and 0..2 events, maximum 380 bytes |
| 4 — MUTATE | 64 bytes plus four bytes for each changed field | One acknowledged event, maximum 200 bytes |
| 5 — FEATURE_READ | 16 bytes plus a bounded registered feature ID | Version and typed value, maximum 175 bytes |
| 6 — FEATURE_CHANGE | Bounded ID, expected version/origin/request and typed value, maximum 286 bytes | 32 bytes with the acknowledged provider version |

Each reply starts with LE32 magic `0x49555845` (`EXUI`), ABI, command and typed
result. Error replies are exactly 16 bytes. The decoder rejects mismatched
commands/ABI, excess bytes, invalid counts/ranges and malformed values before
publishing a result. Feature IDs are bounded at 95 bytes; text values at 127.
FEATURE_CHANGE delegates to the registered owner's validation/access/CAS logic;
it is not an arbitrary hardware opcode or remote shell.

PROBE announces schema 1, field count 30, shared registry ABI and only actual
provider capabilities. A negotiated theme bit does not prove a running Zephyr
OS host. The canonical command definitions live in the patch, so this is a
reviewable mapping defined by this source patch rather than a guessed private command.
It is not appended to HELLO/INFO or inferred from unrelated status fields.

## 6. Native settings and persistence

The existing canonical settings file is `bootloader/nyx.ini`; `nyx.tmp` and
`nyx.bak` are used by the firmware configuration transaction helpers.
The `[config]` legacy fields remain:

| Key | Storage and encoding | Source default |
|---|---|---|
| `themebg` | `n_cfg.theme_bg`, hexadecimal RGB | `101e30` |
| `themecolor` | `n_cfg.theme_color`, decimal hue | `205` |

The default predicate treats background 0, `0x2D2D2D`, or the pair
`0x101E30`/205 as Obsidian. Its visible base resolves to `0x0A0E15`, so the two
legacy integers are not themselves a complete applied palette. The shared
legacy conversion preserves this predicate and the integer LVGL hue/neutral
conversion; its additional role derivation is a new canonical policy, not a
claim that every historical custom LVGL surface was pixel-identical.

The patch adds `[config] interface_theme`, a hex encoding of the bounded
136-byte `EXTH` record: magic, schema 1, field count 30, values and CRC32. It
contains configuration only, not sessions, preview ownership, live measurements
or provider readiness. The blob and both compatibility fields use the same
existing **recoverable single-file commit**: temporary file, `f_sync`, close and
backup/rename steps. Upstream `config_commit.h` does not promise atomic FAT
directory updates under power loss; recovery uses the backup. Do not describe
this as guaranteed power-loss atomicity.

Persistence publishes success only after the callback succeeds. The native
binding does not create another SD settings owner, and it respects competing
native save/staging operations. An invalid/unknown stored schema is not silently
overwritten. With no new record, valid legacy fields initialize the owner.
Imported local INI data remains imported configuration, not proof of the live
console's currently applied theme.

## 7. Gateway and observation boundaries

Direct USB uses the authenticated DeviceClient. When IPMI/KVM already owns USB,
Companion uses the new bounded `POST /api/interface` broker on that gateway.
Only the existing gateway worker signs/sends the command; browser/HTTP threads do
not open another USB session, create another owner or issue a competing HELLO.
The web theme adapter consumes snapshots/events through that same worker and
invalidates observations on its session change. `X-Exoboot-Gateway-Epoch` pins the
gateway USB owner separately from the theme's own epoch: initial PROBE obtains it,
subsequent requests carry it, and the broker compares it under its admission lock.
A stale request is rejected as known not-sent before dispatch. Missing/changed
reply provenance is never accepted as a successful write. The native app does
not install or launch another Python gateway.

Read-only screenshots remain a separate established interface in
`meapi_screen.h`/`meapi_screen.py`. A validated capture can show visible colors at
capture time, but a game/modal/wallpaper/preview can obscure theme tokens. Pixel
inference does not become a theme ID, supported mask or a Synced snapshot.
The new implementation uses its explicit structured contract instead of silently
substituting screenshot polling for metadata.

## 8. Acceptance still required

The source includes bounded codec, malformed-prefix, CAS, concurrent-editor,
deduplication, persistence-failure, lease, immutable-snapshot and event-transition
fixtures. At this 0.2.0 documentation checkpoint the new review/build/runtime
sequence has not been completed; these written fixtures are not reported as
executed tests.

Acceptance must identify the actual firmware and test old-firmware Unsupported,
current snapshot/default/custom values, simultaneous native/desktop/web editors,
preview/save/cancel/restore, stale events, disconnect/reconnect, unsupported fields
and persistence recovery. Timing must be measured on the actual transport and
renderer. A 20 ms scheduling interval in source is not a demonstrated end-to-end
100 ms guarantee. Physical acceptance remains NOT_RUN, and no automatic console
flash, reboot or configuration change is performed as part of development.
