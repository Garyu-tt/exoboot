# R03 Web shared-theme adapter — independent source review

**Disposition: source PASS after two focused corrections.** The final nine-file
freeze is `1c64c68f99e58c6c3a5ef75978478fcb2b3e3cc2eb4e6b5e80a2fec2917fbf96`.
Each listed file's actual byte length and SHA-256 matched the manifest. The
reviewer did not modify product or test sources, run JS/Chromium tests, compile,
or interact with a console. This disposition permits the root's planned scoped
synthetic tests; it is not their execution result.

## Closed findings

1. **Stale palette could be reapplied while resynchronizing.** An interface
   failure correctly cleared visual properties and marked the observer
   unavailable, while retaining its last snapshot for strict version checks.
   The original media-query callback could then call `apply(observed)` and
   falsely restore a synchronized appearance before receiving fresh owner
   state. The final callback requires `wanted && observed && !resync &&
   gatewayEpoch !== null`. The added fixture covers failed event/read, media
   changes, absence of stale CSS, and recovery only after a fresh snapshot.
2. **QA worker cleanup error could skip later cleanup.** The new synthetic
   theme worker's `close()` asserts termination and worker health. Initially
   such an assertion occurred before CDP, owned Chromium, and HTTP shutdown.
   The final harness uses nested `try/finally` blocks, so every subsequent
   cleanup boundary is reached even if an earlier cleanup raises.

Both fixes were reread in their final source. There are no remaining blockers
in the inspected change.

## Contract and presentation checks

- The unchanged browser codec is byte-identical to the reviewed donor, SHA
  `445675750876bdbdcbb12cfad792ace95959a23b98cb93e5f8cbb08ca68955d1`.
  It constructs only existing ABI1 PROBE/SNAPSHOT/EVENTS, commands 1/2/3 under
  `0x21e`; it exposes no mutation builder. Negotiation requires schema1,
  registry ABI1, 30 fields, valid supported-mask bounds, and the theme
  capability mask `0x00000002`.
- Mapping was checked against the published Companion's canonical `theme.h`:
  fields 0..7 map to base/chrome/surface/border/active/accent/text/muted;
  fields 22/23 control supported animation/reduced motion; fields 25/26 are
  graph line/fill; field 29 is color scheme. Unsupported font, icon, geometry,
  wallpaper, and other roles are not inferred. The renderer reports when no
  supported visual property can be applied.
- Owner versions remain BigInt and immutable decoded snapshots. Events require
  matching owner epoch, consecutive revisions, exact changed-value masks,
  editor ownership, and valid save/cancel/restore transitions. These checks
  agree with the existing C owner/replica. A gap fetches a new snapshot and
  never constructs an inferred theme or a mutation.
- Gateway epoch, local fetch generation, and owner epoch/revision remain
  separate. Only a running, connected, capability-positive current browser
  session starts requests. The existing console publisher supplies local
  `running`; no fictitious status-API field is introduced. Disconnect and
  retired generations abort old work and clear owner overrides. A late old
  response cannot paint the next session or clear its active controller.
- HTTP reads require exact binary MIME and epoch headers, canonical 16..480
  Content-Length, and no encoded body. Stream chunks are bounded against the
  declared length; incomplete or oversized replies fail. An AbortController
  deadline covers fetch/body reading, and rejection also releases the body.
  Only one current-generation exchange is active. Poll and visibility callbacks
  preserve that admission rule.
- The adapter changes CSS properties and three status labels; it does not
  rebuild KVM, focus, navigation, or control-lease objects. Graph fills and
  traces split at unavailable samples; their source paths do not join gaps.
  Actual rendered pixels remain part of the subsequent browser run.
- OS forced colors clear the owner overrides; OS reduced motion wins over an
  observed animation duration. These changes do not issue owner writes. Local
  appearance selection turns follow off, clears overrides, and lets existing
  navigation issue one repaint. Only the follow preference is stored; owner
  values, versions, and previews are not persisted in browser storage.
- Unsupported firmware and disconnected/error states remain explicit. A
  synthetic source gets a demonstration label. The new browser observer does
  not add pairing authority or prove that the public firmware implements the
  optional dispatcher. Its dependency remains successful runtime negotiation
  through the existing authenticated gateway worker.

## Test-source assessment

The Node test source covers read-only command generation, exact/immutable
owner versions, field validation, editor transitions, gaps/replay, bounded
response bodies, retired gateway responses, single active requests, opt-out,
local preference-only persistence, media precedence, localization, and the
closed stale-media finding. These are synthetic contract tests, not a browser
rendering or hardware result.

The additional Chromium harness uses a fresh temporary browser profile and
ephemeral loopback gateway. Its `SyntheticTheme` supplies explicitly synthetic
ABI receipts to the real broker on one worker thread, admits only read commands,
and records every command. Preview changes come from the test driver, not a
browser mutation endpoint. It does not replace or claim to execute the actual
firmware owner. The extended harness checks the real DOM route/focus/frame
continuity, semantic graph colors, local opt-out/fresh re-observation, and
system media preferences. Any recorded delta/frame time is explicitly marked
synthetic with `physical_latency_claim: false`.

The fixture starts and joins its owned worker with deadlines, and the corrected
cleanup reaches worker, CDP, browser process, and HTTP server. No physical USB
owner, normal user profile, production gateway, SDK installation, or firmware
operation is part of the inspected harness.

## Final fingerprints

| File | SHA-256 |
|---|---|
| `tools/exoboot/web/interface-wire.js` | `445675750876bdbdcbb12cfad792ace95959a23b98cb93e5f8cbb08ca68955d1` |
| `tools/exoboot/web/interface-theme.js` | `e4b43f599b4d757254426caef40b24aef02fd46befdd2cab1e6cdf3ac3942ef2` |
| `tools/exoboot/web/index.html` | `a90b288292bbfb5aac38a739ae875b5bfb40afb9fbb0a98a4c26063a10e5538d` |
| `tools/exoboot/web/navigation.js` | `01e86233df08c75afbb213752e55e76f9d46ad146bd233f1b4245d35207bf1bd` |
| `tools/exoboot/web/console.js` | `7b0946b1675e3e1b600f465cb0936387e6b7200cc9d9d2465570f3c548991e5b` |
| `tools/exoboot/web/telemetry.js` | `a41a9721c6b702a60923f1b24b99e3c70e2225b7ed982459566cd8d94d03afc0` |
| `tests/exoboot_interface_theme.test.cjs` | `8ffd345822e430554002416529f014cf17579ba376214932c00327bb26c2cb46` |
| `tests/exoboot_visual_browser.py` | `81fb74e6081a08cc6ca611825578de0d3040b1196b9e6894f6ca9c902702accc` |
| `tests/exoboot_theme_fixture.py` | `5de633cc51acea49e63ae9ed7a9f6795c67397d024f4a4a79aa0ccebd9b8ac0e` |
