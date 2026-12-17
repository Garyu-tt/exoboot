# Zephyr runtime integration — source-backed status

## Provenance and scope

This work uses **Garyu-tt/exoboot**, not the unrelated Zephyr RTOS project.

| Source | Exact revision | Meaning |
| --- | --- | --- |
| Original Companion firmware reference | `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781` | Earlier master baseline; it does not contain the later telemetry or Zephyr runtime contracts. |
| Current five-root UI branch | `46b741f4f51efd6525c22e1aa53caa2538a34815` | `feat/nyx-r01-five-root-shell-20261213`; Zephyr R07/R08 and IRIS reference compositor. |
| Parallel ASMODEUS integration | `b5d8e78b9165b5c0f2d339a3a222ab21d375ded6` | `integration/asmodeus-zephyr-r09`; ASMODEUS owners and the older Nyx Control Center presentation. This is not a newer OS adapter. |
| Common ancestor | `ebd666bca59fa98bf617c20856ddae4423c4e202` | The two branches diverged. |
| Isolated merged base | `575b521debadb94074cf71643db8207a4ccdf3e0` | Both parents retained; old competing Zephyr window/hotkey block removed. No active project checkout was modified. |

The merged source is in `/workspace/scratch/3eb8805dcb6e/exoboot-integration` and the isolated mirbi checkout `/srv/mirbi/memory/projects/exoboot-companion-20261217-3eb8805d/exoboot-ui-integration-source`. Readbacks of the pinned source documents/headers are retained in `review/zephyr-source-readback.json`, `review/zephyr-shell-readback.json` and `review/iris-readback.json`.

## Existing implementation and actual limits

The primary documents [R07 runtime](https://github.com/Garyu-tt/exoboot/blob/46b741f4f51efd6525c22e1aa53caa2538a34815/docs/zephyr-runtime-r07.md) and [R08 composition](https://github.com/Garyu-tt/exoboot/blob/46b741f4f51efd6525c22e1aa53caa2538a34815/docs/zephyr-compose-r08.md) explicitly describe portable contracts rather than an installed service or running-OS overlay. Searching their entry points found definitions and host tests, with no production OS caller.

- `exoboot/core/zephyr_runtime.h`: lifecycle restricted to guest/native-OS contexts; neutral/armed/latched HOME+Capture, one toggle per physical chord, disconnect and stop teardown. Its legacy local navigation resets on toggles.
- `exoboot/core/zephyr_shell.h`: static linked presentation descriptors, at most16modules, five sections per module,32leaves per section. Action IDs are opaque. This does not own hardware, permissions, configuration, OS providers or persistent state.
- `exoboot/core/zephyr_capabilities.h`: seventeen observations, five provider domains, seven observation states, context/epoch/generation validation. READY is an observation, never permission.
- `exoboot/core/zephyr_compose.h` and `iris_compose.h`: existing CPU composition into a separate output, stable BGRX base and straight-alpha BGRA overlay, bounded4096dimensions and disjoint backing. No source framebuffer write or underlying resolution change.
- `iris_scene.h` and `iris_present.h`: provider-owned surface lifetimes and two-buffer/damage contracts. Successful presentation acknowledgement means the platform actually displayed the candidate and retired the previous front. No hardware fence, scanout, GPU or native compositor binding exists in those files.

Historical `nyx/nyx_gui/frontend/registry/zephyr_{modules,builtins,native_caps}.h` catalogs are documented as superseded R01–R06 fixtures, not runtime providers. Their menu availability must not be imported as proof of a running OS or remote service. No real audio/display/Bluetooth provider or bootloader-to-OS persistence is implemented by these contracts.

The R09 [reconciliation document](https://github.com/Garyu-tt/exoboot/blob/b5d8e78b9165b5c0f2d339a3a222ab21d375ded6/docs/asmodeus/R09-zephyr-reconciliation.md) and `nyx/nyx_gui/frontend/widgets/asmodeus_telemetry.h` preserve existing Nyx telemetry ownership. `as_tel_read` is only a projection of its serialized registry: ten measured IDs and an unobserved GPU frequency. `nyx/nyx_gui/asmodeus_snapshot.h` returns board/startup-memory observations; these must not be reinterpreted as live tuning controls. Battery net power is not total-system power.

## New shared adapter

The implementation is `shared/exo_ui/zephyr_interface.h/.c`. It is compiled as C against the **unchanged original** `zephyr_runtime.h` and `iris_compose.h`. The firmware uses its `exoboot/core` include path; the standalone Companion source includes four byte-identical headers under `third_party/exoboot_runtime`, with exact upstream paths and SHA-256 values in `SOURCE_MANIFEST.json`. The public adapter header uses forward declarations and can be included by C++ presenters.

The caller supplies the one common `exui_registry`, `exui_router`, existing runtime/capability objects, a real host-session access snapshot and a focus callback. The adapter never initializes a second functional registry or copies parameter state. Its optional `zephyr.runtime` provider reports whether this particular host service is attached; it does not imply that any unrelated OS service exists.

The runtime's own legacy navigation is deliberately unused. Canonical routes, remembered contexts, selections and scroll live in the shared router and survive show/hide and physical-input disconnect. Module registration projects an original static `exo_zs_module` once into aliases or references to already registered features, through a pure action-ID resolver. The resolver cannot be an action dispatcher. Missing bindings remain unavailable leaves; registering a module does not add a global root.

The global Zephyr roots are System, Modules, Connections, Exoboot and Settings. Exoboot is an alias into the existing Exoboot context; `exoboot/system/zephyr` returns to the existing Zephyr context. Re-entry does not instantiate another shell.

`exui_zephyr_view_read` produces a compact sequential rendering model with at most five hierarchy rows, or the current detail feature. Its value is an ephemeral owner observation. All changes go through `exui_change_value` once, with the caller's current access and expected version. The existing provider implements validation/storage/compare-and-swap. The adapter neither persists a replica nor retries a mutation.

Focus is acquired only when the runtime opens; a failed focus acquisition keeps it hidden. A failed release remains visible as a host error and can be retried during teardown without restarting the runtime. The host must still arbitrate standalone HOME/Capture delivery. The adapter does not install OS-wide input interception.

Theme rendering uses the same authoritative owner supplied by the host glue, or an accepted shared replica for a separate process. The adapter does not create a theme owner. No additional audio, memory, voltage, clock, power or storage implementation is added.

## Executable host service and tests

`tools/zephyr_host_panel.c` is an executable service harness using the actual shared catalog, router, owner, Zephyr lifecycle and IRIS compositor. It requires the explicit `--synthetic-host` argument. It accepts bounded semantic commands on stdin and can write a separate PPM composition fixture. Labels and availability are emitted in view records; its PPM rectangles are a compositor fixture, **not the final graphical product interface**.

The host fixture has one transient theme owner. Preview and cancel work through that owner; Save is unavailable because there is no persistent owner callback. Its base image is deliberately synthetic. There is no native OS scanout attachment, resident installation, physical-device access, remote MEAPI call or firmware modification. Lease checks run when the command loop processes input; production hosts must tick the owner in their event loop.

Example finite acceptance input, after the reviewed target is compiled:

```text
show
view
open zephyr/system/status
view
open zephyr/exoboot
view
accent 8DE1D3
frame synthetic-zephyr.ppm
cancel
hide
quit
```

`tests/zephyr_interface_tests.c` covers wrong-context rejection, exact five roots, capability-owner/epoch checks, focus failure, chord latching, no invisible sibling selection on a detail view, unavailable OS services, one-time module projection, route preservation, independent-frame composition and overlap rejection, timer/teardown behavior and stopped-service observation.

`tests/shared_ui_tests.c` covers registry admission/ownership, version conflicts, permission gates, canonical cross-context navigation, durable transient navigation encoding, theme conflicts/deduplication/persistence failure/lease expiry, delta resynchronization, and bounded authenticated wire decoding. The fixture providers are explicitly synthetic. The typed telemetry parser has its own synthetic tests.

At this source checkpoint, these newly written tests have **not yet been compiled or executed**. The root agent owns the independent review/build gate. Later execution receipts must be attached separately; prior CI results cited by upstream documents are not new test results from this task.

## Remaining platform dependency

A real running-OS host must bind stable display frames, presentation completion/retirement, input focus/arbitration, authenticated owner transport and concrete OS service providers. The current repository does not contain that binding. This adapter is executable host integration, not evidence of an installed Switch sysmodule. Horizon support and physical deployment are not claimed. The physical console is not flashed by this task.

