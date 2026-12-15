# ZEPHYR R04 — capability snapshots

Shared C contract in exoboot/core/zephyr_capabilities.h. Seventeen
capabilities, five named provider domains, seven observation states,
execution context, epoch and per-capability generation. A context change
invalidates old observations. Wrong owner, stale sequence and invalid
capability/state are refused. READY is never action authorization.
Caller owns serialization and authenticates providers outside this
contract; owner IDs are not security credentials.

Nyx adapter publishes only existing menu availability and static
unavailability. Virtual media inspection is distinct from guest hotplug,
Wi-Fi profiles from live Wi-Fi, MEAPI local menu from remote readiness,
ASMODEUS telemetry from policy. No runtime provider is connected yet.
The native renderer uses the snapshot to select route availability and
display state. Existing route callbacks remain the only action path.

Snapshots are local to the opened Nyx menu, not persistent cross-OS
state. Future runtime providers must use their own serialized registry
and lifecycle, with explicit adapter integration. No hardware changes,
no guest hotplug activation, no Horizon changes. Host regression in
route preservation CI; no hardware qualification.
