# IRIS R02 — surface and scene lifecycle

A fixed-capacity scene manages up to sixteen caller-owned surfaces with
position, z order, visibility and generation handles. Equal z uses slot
order. Creation, replacement and removal validate the current handle;
reused slots get new generations. Clear retires handles without resetting
the counter. Initialize only a fresh scene; handles must not cross scene
instances. A rejected update leaves the prior layer intact.

A frame gathers visible surfaces and passes their ordered descriptors to
the independent R01 compositor. The caller serializes all operations,
owns stable pixel storage, and retires backing after replacement/removal.
No allocation, GPU backend, runtime display adapter, hardware scanout,
or client isolation is claimed. Handles are not security credentials.
Nyx and Horizon unchanged. Regression covers ordering, equal z, hide,
movement, invalid update, stale handle, capacity, teardown and overflow.

R01 exact-head CI 49668177784: IRIS and all five ZEPHYR host tests passed;
route inventory passed but Obsidian Visual failed independently.
