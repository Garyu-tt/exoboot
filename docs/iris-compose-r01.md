# IRIS R01 — independent layer compositor

IRIS is the display composition component. It has no ZEPHYR or Nyx
dependency. A stable base image and zero to sixteen independent BGRA
layers are composed in bottom-to-top order into a separate output.
Layer positions are arbitrary within the image. All bounds and destination
overlap checks precede writes. The existing ZEPHYR adapter retains the
one-third drawer geometry and lifecycle policy.

This is a CPU reference compositor, not a hardware display controller,
GPU backend, OS driver or actual scanout integration. No live OS
presentation or performance claim. Out-of-bounds layers are rejected
rather than clipped. Caller owns synchronization and physical backing.
The prior five ZEPHYR host regressions passed in run 49667782208;
Obsidian Visual still failed independently. New IRIS CI runs separately.
Nyx and Horizon unchanged.
