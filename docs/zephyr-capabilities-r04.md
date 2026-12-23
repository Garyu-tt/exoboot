# ZEPHYR R04 — capability snapshots

> **SUPERSEDED by ZEPHYR R07:** The Nyx adapter/renderer described here is a
> historical test fixture and is not linked in current firmware. ZEPHYR is
> runtime-only; see [ZEPHYR runtime R07](zephyr-runtime-r07.md).

Shared C contract in exoboot/core/zephyr_capabilities.h. Seventeen
capabilities, five named provider domains, seven observation states,
execution context, epoch and per-capability generation. A context change
invalidates old observations. Wrong owner, stale sequence and invalid
capability/state are refused. READY is never action authorization.
Caller owns serialization and authenticates providers outside this
contract; owner IDs are not security credentials.

The historical/test-only Nyx adapter published only existing menu availability
and static unavailability. Virtual media inspection was distinct from guest
hotplug, Wi-Fi profiles from live Wi-Fi, MEAPI local menu from remote readiness,
and ASMODEUS telemetry from policy. No runtime provider was connected then.
The historical native renderer used the snapshot to select route availability
and display state. Existing route callbacks remained the only action path.

In that prototype, snapshots were local to the opened Nyx menu, not persistent
cross-OS state. Future runtime providers must use their own serialized registry
and lifecycle, with explicit adapter integration. The prototype made no
hardware changes, guest-hotplug activation or Horizon changes. It had host
regression coverage in route preservation CI, but no hardware qualification.
