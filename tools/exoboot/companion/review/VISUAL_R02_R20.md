# R20 — Companion unified visual R02

Disposition: source review complete; approved for isolated Windows x64 preview
build and offline qualification. Physical-console acceptance is separate.

The existing Companion source at `5e69f44d02e742575fa38de7d4878378ffc06959`
had its transport, package, telemetry, platform, gateway, shared models and
update/theme boundaries reviewed in the preserved baseline reports. This lane
changes the native presentation and its graphic resources. It does not import
new firmware commands or replace the existing owner services.

## Reviewed changes

- `src/ui.cpp` now consumes canonical SVG command geometry through the common
  Direct2D painter. Five roots, safe middle Inspector, Home branding and a
  four-section Zephyr shade retain the actual source model and callbacks.
- Root hover/focus does not dispatch owner changes. Opening a functional route
  and changing a setting remain separate actions with existing revision and
  permission checks. Underlying editor/router state survives the shade.
- Native buttons retain accessible roles; Combo/Slider semantics remain native.
  Destination-size geometry and the transparent application resource replace
  the previous stretched icon source. Target/factory lifetime is explicit.
- Gamepad selection/edit confirmation/cancellation, header keyboard reachability
  and snapshot preservation were independently inspected after concrete fixes.
- Canonical vectors/presentation/tokens/painter and their exact seven-file
  provenance mirror are checked in. The shared opcode namespace correction
  preserves geometry and all icon identifiers.
- CMake changes only add the checked-in include root; RC uses the new reviewed
  ICO. The existing server toolchain, WebView2 digest checks and linker settings
  remain. The review digest now includes `third_party/exoboot_ui`.

The final UI SHA-256 is
`db40e8a8ecb2d69e749383a7d88010baf9336b4118b4dc1e24b5cbfe0f397528`.
Shared vectors are
`afc44f6e335f329d845eb01dbda647ef4b79c54aac4d084642c0d20fd225cfdc`;
the Direct2D painter is
`7404f46d8418ea329212b7ff99e0b678e35ec8df7dac24d9c065ee014367bcf9`.
The complete build-input identity is recorded by `scripts/review_gate.py` in
`review/R20.json`, not inferred solely from these selected files.

## Independent findings closed

Desktop-services re-read and closed all four findings: native subclass admission
for Combo/Slider, preservation of a temporary controller choice across irrelevant
snapshots with invalidation on real owner/session changes, full header Tab cycle,
and control render-target recreation after BindDC failure. The source author
recorded the same final identities in `VECTOR_UI_SOURCE_REVIEW.md`.

No remaining blocking finding was reported in this source scope. Source review
is not a compiler or runtime result. Compiler findings require a reviewed source
correction and renewed digest. A build at the previous baseline is not evidence
for the R02 interface.

## Qualification boundaries

Use an isolated offline instance/profile for initial Windows testing. The
inherited explicit Open IPMI action can navigate a loopback WebView even in
offline mode; do not invoke it against a live gateway during visual QA.
Do not connect USB, import an owner key, install an update, change autostart in
the normal profile, or touch the physical console. The user's requested guest
mode and per-archive manual-risk acknowledgement stay in the existing handlers.
Missing providers, unqualified theme-event latency, OS overlay hosting and
autonomous rollback remain explicitly unverified. This record authorizes no
hardware deployment and makes no production-release claim.
