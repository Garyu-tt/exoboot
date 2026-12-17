# Exoboot unified visual system — R02

This is an implementation on the existing Exoboot interfaces, continuing the
original [R01 assets / PR274](https://github.com/Garyu-tt/exoboot/pull/274) and
[Nyx navigation / PR244](https://github.com/Garyu-tt/exoboot/pull/244). It preserves
their route identities and owners. Firmware control protocols are not redesigned
by a graphic resource or a screen mockup.

## Review entry points

- [Design guide](GUIDE.md): typography, semantic palettes, vectors, components,
  navigation, input, accessibility and performance boundaries.
- [Editable screen catalog](catalog.html): 73 SVG screen/state references. Open
  locally in a browser; no network service is required. All reference data is
  explicitly synthetic. `screens.json` maps the actual Connect phase inventory.
- [Implementation parity](PARITY.md): what is wired to existing owners and what
  still requires a real provider or target qualification.
- [Audit](AUDIT.md), [build instructions](BUILD.md),
  [validation](VALIDATION.md), [progress](PROGRESS.md) and [roadmap](ROADMAP.md).

The primary shell remains five equally distributed full-height roots, a middle
hierarchy and a functional Inspector. Hover/focus only selects and explains.
An explicit action opens a function. Branding lives on Home. Zephyr is a
four-section top drawer inside Exoboot; the OS host keeps the right-side overlay
contract and excludes recursive Exoboot entries.

## Shared implementation

`tokens.json`, `presentation.json`, the original route registry and R01 SVGs are
the editable sources. `generated/` contains deterministic C/CSS/route metadata
and 118 vector assets (293 shapes, 2,658 path commands). Native/D2D/SDL consumers
use the same path geometry. A destination-sized bounded raster cache is an
implementation detail of the native renderer, not a stretched source bitmap.

`native/` owns portable vector/cache and Zephyr presentation adapters;
`windows/` owns the Direct2D path painter. `tools/design/` contains development
generators, never a Python runtime dependency of the Windows executables.

## Actual Web renderer, synthetic gateway

The following is a screenshot of the implemented Web interface in Chromium,
using the repository's fake session fixture. It is not a physical-console image.

![Implemented Web interface, synthetic session](review/web/web-home-1280.png)

![Implemented four-section Zephyr drawer](review/web/web-zephyr-drawer-1280.png)

The full desktop applications, exact build receipts and offline Windows evidence
are in their respective source/review directories. Static SVGs, desktop renders,
browser fixtures and physical hardware evidence have different meanings and are
kept distinguishable throughout this delivery.
