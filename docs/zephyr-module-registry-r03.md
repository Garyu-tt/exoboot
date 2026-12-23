# ZEPHYR R03 — native module catalog

> **SUPERSEDED by ZEPHYR R07:** The Nyx renderer described here is historical
> and is not linked in current firmware. ZEPHYR is runtime-only; see
> [ZEPHYR runtime R07](zephyr-runtime-r07.md).

The R03 prototype defined a static presentation registry with twelve stable
module IDs and unique keys, separate from the existing five root/twelve legacy
route IDs. Seven entries opened existing native routes. ASMODEUS, Bluetooth,
audio, display and Ethernet remained disabled pending provider integration.
Connectivity exposed existing USB/Wi-Fi tools, not a claim of live Wi-Fi.
Virtual Media exposed existing inspection, not guest hotplug.

The historical Nyx window rendered its rows from the catalog, computed content
height, and reused existing modal-safe route callbacks. This was a catalog, not
dynamic runtime discovery, OS adapter registration or hardware ownership.
There was no firmware deployment, hardware change or HOS integration.
Regression coverage was added to the route preservation workflow.

Each formatted row description had its own static storage: the Nyx detail
label retained a reference until its window was destroyed.
