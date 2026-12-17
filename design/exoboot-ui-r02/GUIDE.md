# Exoboot — unified visual system R02

This is an implementation guide and an editable visual source set. Product
capabilities are defined by their existing owners, not by these pictures. The
screen catalog uses explicitly synthetic data. Runtime verification is recorded
separately in `review/` and `PROGRESS.md`.

## Foundation and scope

The original resources are preserved from [PR 274](https://github.com/Garyu-tt/exoboot/pull/274),
commit `cf9ff9b9ada756b3314d289116637a037e3af9f6`. R02 consumes those SVGs rather
than redrawing their identity. The current public implementation base is
`46b741f4f51efd6525c22e1aa53caa2538a34815` (the existing PR 244 interface). Its
five root IDs and twelve legacy page IDs remain authoritative. In particular,
this work does not replace the older boot callbacks, MEAPI authentication,
KVM input ownership, power service, update validation or runtime module registry.

The latest owner direction in issue 267 supersedes earlier recursive-shell
proposals: Zephyr is a four-section top drawer inside Exoboot; the running-OS
presentation remains a right-side overlay opened by Capture + HOME. Exoboot is
not added recursively to that overlay. Existing internal folder and function IDs
remain intact, even where their presentation groups change.

## Visual identity

The original two chevrons identify Exoboot. Zephyr retains its mint wind mark.
Companion and Connect use transparent family marks derived from those chevrons;
their secondary details distinguish a desktop companion from a connection
observer. Application ICO files are derivatives for Windows resource loading,
not the UI's icon source. UI icons render vector geometry at their final size.

No icon receives its own colored square, circle or card. A selected **row** may
receive a restrained full-width accent wash and a leading rule. These are
selection semantics, not icon backgrounds. Disabled controls retain their
outline and explanation; opacity alone does not convey availability.

Logotype, product name and actual version belong on Home. The top strip is for
back navigation, connection/source/access, useful runtime indicators and the
Zephyr handle. A disconnected application never fabricates a firmware version.
The interface revision `R02` is separate from the installed device version.

## Canonical source files

| Source | Responsibility | Consumers |
| --- | --- | --- |
| `tokens.json` | Palettes, type scale, spacing, dimensions, motion | CSS and C/C++ generated tokens |
| `../exoboot-vector-r01/svg/` | Original 107 UI icons and six family marks | SVG sprite and vector command compiler |
| `assets/ui/` | Additional notification, guest, rotary and drawer symbols | Same compiler and sprite |
| `../../tools/exoboot/connect/assets/connect.svg` | Connect's transparent family mark | Shared vector set and ICO derivative |
| `../../nyx/nyx_gui/frontend/registry/root_routes.h` | Existing root/page IDs and canonical grouping | Nyx, generated Web routes, desktop projection |
| `route-copy.json` | RU root/page copy and Web availability projection | Route generator |
| `presentation.json` | Shared safe Inspector descriptions plus explicit renderer overrides | Web and desktop presentation metadata |
| `generated/vectors.h` | Bounded MOVE/LINE/CUBIC/CLOSE command data | Native AA cache and Direct2D geometry |
| `native/zephyr_view.*` | Four presentation groups over the existing runtime registry | Nyx drawer and runtime integration contract |
| `windows/vector_d2d.hpp` | Cached device-independent Direct2D paths | Companion and Connect |

Generated data is checked in. Python is used only for development generators;
Windows EXEs do not embed Python, Node, Qt or Electron. There is no second
settings database in the visual library. Platform adapters consume the original
owner state and expose an explicit unavailable state if the owner is absent.

## Palette and typography

Obsidian is taken from the existing Exoboot theme constants. Daylight is a new
legible desktop adaptation of the same roles, not an independent visual brand.
Renderer mappings are semantic: changing accent does not change error meaning.

| Role | Obsidian | Daylight | Use |
| --- | --- | --- | --- |
| Base | `#0A0E15` | `#F1F4F8` | Main canvas |
| Chrome | `#131A24` | `#E4EBF2` | Rail/status/overlay |
| Surface | `#141D29` | `#FFFFFF` | Middle hierarchy |
| Border | `#293749` | `#B7C6D6` | Quiet dividers, never sole focus cue |
| Active | `#153D50` | `#D2E8F4` | Selected row |
| Accent | `#65CFFF` | `#14678D` | Selected labels, focus, primary action |
| Text | `#E4EAF2` | `#172536` | Content |
| Muted | `#9DAFC3` | `#485E76` | Explanations and secondary data |
| Mint | `#8DE1D3` | `#236B60` | Healthy/Zephyr/telemetry |
| Warning | `#F0C79F` | `#82511A` | Consent and recoverable attention |
| Danger | `#FFB4B4` | `#A5283E` | Destructive/error semantics |

Inter is the preferred design face. Windows uses the already installed Segoe UI
fallback through DirectWrite; Web uses the same ordered system stack. No remote
font request or silent font installation is required. Nyx retains its existing
embedded font capabilities: this source does not invent Cyrillic glyph coverage.
Unifying the type roles does not mean substituting unsupported glyphs.

Type roles are 12/14/16/22/32/48 logical pixels with regular, medium and semibold
weights. Small labels are secondary; control meaning and availability must not
depend on a tiny all-caps caption. Telemetry uses tabular figures where supported.
The desktop base line height is approximately 1.45; descriptions use 1.55–1.7.
Text may wrap and its container may scroll. It must never disappear under an
adjacent control just to preserve an arbitrary fixed-height screenshot.

## Three-column shell

Five global tabs fill the full **available navigation height below the status
strip**, divided equally. Icons sit above their labels, without individual
backgrounds. The design desktop rail is 112 logical pixels; middle hierarchy
280; the right Inspector consumes the remaining width. These are adaptable
dimensions, not firmware ABI constants. Nyx retains its proven 1280×720 geometry
and 32px status strip; its 30px header actions remain a documented touch-target
exception requiring later physical qualification.

The middle column presents folders and functional rows. A two-line row uses a
short title plus a precise description. The right column shows context, current
state, dependencies, permitted controls and explicit operations. It is never a
second copy of the feature owner. General rows, separators and aligned metrics
replace an expanse of unrelated cards.

Desktop/Web reduce column widths at intermediate viewports. At a narrow width,
the persistent five-item rail remains; hierarchy and Inspector occupy the
remaining region sequentially. Returning restores the selected item and scroll.
The 390px design references describe this responsive behavior; they are not an
Android application or evidence that native Windows supports a 390px window.
Native windows preserve their declared minimum sizes and DPI-aware layouts.

## Navigation and input

1. Focus or mouse hover selects a root/row and refreshes safe explanatory context.
2. It never executes a device command, applies a setting or opens a new session.
3. A/Enter/click explicitly opens the selected functional view.
4. A setting enters an explicit edit mode where required; confirm commits and
   cancel restores the owner's last accepted value or the uncommitted draft.
5. B/Escape returns or closes the current overlay. It is not a fifth Zephyr item.

Keyboard focus is visible with an accent outline, independent of selection.
F6 moves between columns. D-pad changes selection; activation uses a rising edge
and held navigation has bounded repeat. KVM uses its existing input mapping only
while the frame owns focus/control; leaving the frame or opening context releases
held input. Overlay/dialog focus is confined to that view and restored on close.
Touch uses the same semantic actions with adequate targets. Swipe-to-close is a
design intent until a renderer has actual gesture support and runtime evidence;
it must not be described as tested by the static drawings.

The root registry remains the single route inventory. The Web hash is a canonical
route, not an accumulating stack of shell instances. Internal IDs are preserved
for compatibility. A context switch reuses existing views and must not recurse
Exoboot → Zephyr → Exoboot. Modules appear through the existing registry; the
four-group projection includes registered non-core modules without editing the
global five-tab navigation source.

## Zephyr presentations

**Inside Exoboot:** the top handle opens a sheet below the status strip. Its four
sections are System, Modules, Connections and Settings. Widgets use existing
observations. The three-column shell remains underneath with its selection and
scroll intact. The underlying view is inactive until the drawer closes.

**Running OS:** retain the existing right-side overlay occupying approximately a
third of the screen, Capture + HOME and the OS's remaining area. Four groups
project the same registered folders/functions without deleting their stable
identifiers. R02 supplies the shared view model; an installed running-OS host
binding and physical chord validation are separate acceptance gates. No runtime
success is inferred from a header-only API or a mockup.

## Components and operation states

| Component | Required states and behavior |
| --- | --- |
| Root/row | Rest, hover, selected, focused, unavailable; focus and selected differ |
| Toggle | Off/on/focused/disabled; pending only when an owner write is in flight |
| Slider/selector | Value and unit; explicit edit/confirm/cancel; owner range validation |
| Primary action | Enabled only with capability and current session; disabled reason nearby |
| Graph | Current sample/history, empty, stale, failed; gaps are gaps, never zero values |
| Progress | Determinate only with observed counts; otherwise an honest activity state |
| Dialog | Concrete operation, consequence, cancellation first, one explicit commit |
| Setup/update wizard | Step context, validation result, current selection, cancel/recovery |
| Notification | Event from the current state transition, deduplication, no success without evidence |
| Module inspector | Owner, availability, dependencies, allowed action; absent provider is visible |

The telemetry cache is observed; refreshing the UI does not alter sensor sample
frequency. Battery net power is labelled as such, not as whole-system power.
Unavailable values use an em dash and a reason. Synthetic screen values are
watermarked and never entered into a product connection reducer.

## Companion and Connect

Companion uses Win32, C++20, Direct2D/DirectWrite and the existing embedded
WebView2 path. Its own vector icon and ICO derivative have transparent backgrounds.
The visual layer retains actual USB, package, telemetry, theme and gateway service
contracts. Guest mode does not load an owner key. Discovery, handshake, owner
authorization, declared capabilities and theme synchronization are separate facts.
A matching palette alone never proves the console is connected.

Connect is a separate native connection observer. SetupAPI enumerates present
interface metadata; it never claims a device handle or creates a second USB
worker. It uses bounded HTTP GET to the existing numeric-loopback gateway.
The UI distinguishes waiting, discovery, checking, pending session, denied,
unsupported, ready, Guest, reconnecting, paused, demo and offline preview states.
Its Open action rechecks a response initiated after the click, configuration,
authority, epoch and freshness. Guest/pause/close/configuration changes cancel or
prohibit pending Open.

Connect's delivered system notification path is `Shell_NotifyIconW`/`NIF_INFO`.
A notification click restores Connect; it cannot identify a past notification's
epoch and therefore never blindly opens that session. Open remains a separate
freshly checked action. Actionable WinRT Toast registration/activation is a
documented dependency, not a simulated feature. Tray icon, tooltip and normal
window give the same meaning. Offline QA is a separate singleton/profile and
never reads or writes ordinary preferences, probes PnP or opens the gateway.

## Theme ownership and conflicts

`tokens.json` is the design source. The console Theme Editor remains the runtime
owner. A renderer adapter maps supported owner properties to visual roles and
updates only affected paints. Persistent configuration, live telemetry, running
OS state and temporary view/draft state remain separate.

The public gateway at the pinned base does not expose a theme endpoint. Web
therefore labels palette changes as local and disables Follow console theme.
Companion's existing shared-theme extension is separately capability/version
negotiated against the matching firmware integration; these frontend changes
do not publish or invent its server implementation. On reconnect, a client
reads the current owner revision before proposing any change. An outdated local
draft must not overwrite it. Conflict retains the draft and asks for a new read;
cancel restores the last acknowledged theme. No fallback timer can claim
sub-100ms console synchronization without physical measurements.

## Motion, rendering and performance bounds

Use 120ms small-state transitions and 180ms panels, with the defined ease curve.
Respect reduced motion in renderers with that capability; avoid animated layout
rebuilds. Selection updates only the affected regions. Theme changes must not
restart KVM, create a second transport or block input handling.

The native software vector adapter draws at the destination size with 4×4 edge
sampling. Its cache is bounded to 40 entries/384KiB, 128px maximum side, with
bounded commands, edges, shapes and recursion. Borrowed cache pixels are used
synchronously; an LVGL persistent image must not retain them after eviction.
Windows caches device-independent paths and recreates only target resources on
device loss. Web graphs size their backing canvas to the observed device-pixel
ratio (bounded at 3), skip invisible canvases and keep only the existing bounded
sample history. SVG assets require no network font or image request.

These are source bounds, not measured frame-time or hardware-acceleration
acceptance. KVM concurrency, GPU fallback, maximum-DPI work-area behavior and
physical console rendering remain explicit runtime tests.

## Assets, previews and validation

Run `python3 tools/design/generate_design.py`,
`python3 tools/design/compile_vectors.py`,
`python3 tools/design/presentation_header.py` and
`python3 tools/design/render_screens.py` from the repository root. The first
three generators support deterministic checking as documented by `--help`.
`catalog.html` opens locally and links all 73 editable SVG screen/state references.
Their explicit viewport transforms are portable across browser and PDF renderers.

Read `PARITY.md` for actual integration limits and `PROGRESS.md` for executed
evidence. Static SVGs, source review, compiler success, Windows execution and
physical-device acceptance are different evidence levels. No firmware is deployed
as part of visual generation, source review or automated offline validation.

Original licenses and attributions remain in the R01 source. R02 project code is
GPL-2.0-only unless an existing file states otherwise; Zephyr/Lucide derivation
notices are retained. Generated mirrors include provenance and are checked for
drift rather than maintained as independent sources.
