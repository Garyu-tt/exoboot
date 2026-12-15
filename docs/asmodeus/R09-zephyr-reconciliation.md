# R09 — reconcile ASMODEUS and ZEPHYR

Base: ebd666bca59fa98bf617c20856ddae4423c4e202 (parallel native ZEPHYR).
Source: #266 HEAD 7d5080f276379a7c8f9e0bbbd167aadd119b95cb.
The integration branch is separate; neither original branch nor master was rewritten.
#266 remains a draft reference. No merge/deployment.

## Port
Independent ASMODEUS R01–R05 headers, importer, tests and audit documents;
approved wind asset, license, generator and asset test copied and verified.
Do not port the competing R06–R08 GUI or chord implementation. Preserve the
selected base's existing physical input path, deferred UI tick, route IDs and
MEAPI wire protocol.

## UI
ZEPHYR uses the existing EXO_ROOT_ROUTES and EXO_CHILD_ROUTES definitions.
Exactly five groups: Home, Boot, Device, Connections, Settings.
Boot includes Virtual Media; opening its existing native inspection screen
does not enable guest hotplug. Device has ASMODEUS telemetry and explicitly
unavailable runtime policy. Existing native callbacks retain their owners.
Home/Device telemetry view copies the registry at opening; not a live redraw.
The approved wind mask is drawn via the native alpha decoder or drawing
fallback. No new sampler, clock or voltage writes, active WLAN, storage
export, or remote control action. Existing hotkey remains unchanged; nested
dialogs must be dismissed through their native controls.

## Shared registry
asmodeus_telemetry.h projects ten existing metric IDs, plus GPU as unobserved
because no validated GPU frequency source is present. All sample timestamps,
states and integer units are preserved; battery mW is not system consumption.
Read only on the serialized registry-owner thread. No second history buffer
or hardware poll. Existing registry drives the MEAPI transport unchanged.

## Acceptance
Host test against exact base telemetry_registry.h blob
6b56e92e7223ba36f3026a30e542732b51ddd805:
    cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
      -Inyx/nyx_gui/frontend/widgets tests/asmodeus/test_asmodeus_telemetry.c -o /tmp/as-tel
    /tmp/as-tel

302 checks PASS in the local container; no sanitizer report. Checked mapping,
zero/negative values, missing/failure/stale states, timer wrap, no registry
mutation. Tested and committed blob identities match:
asmodeus_telemetry.h e2c5f8438ba27e6dd462b86b32a616fd9e801c44;
test_asmodeus_telemetry.c 0e6cf94dba3ce0d508262e9c3a1aea6aa4c7b35d.
GUI source readback exact: 999c82e97481b0811d9638c24cb4202a8522e1e0.

Full target compilation, native rendering/input testing and physical acceptance
not performed. Previously ported tests not rerun on this branch. Minerva
reader is present but not wired into this base's startup. GPU and runtime
policy unsupported; Horizon virtual-media functionality not added. Before
integration into a shared branch, identify the current upstream branch tip,
review changes against it and pass native build/acceptance without bypassing
existing gates.
