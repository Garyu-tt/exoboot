# R68n49 - identity-bound SD ownership reference

Parent 1ab85412. Compose sd_identity and storage_owner through a
trusted serialized snapshot callback. Bind a fresh arbiter to one
valid CID/capacity/initialization epoch. Check the bound identity
before claim, begin, end, drain and release. Snapshot failure or
mismatch latches SO_FAULT, preserving outstanding operation state.
No in-place rebind or reset. Stale ownership tickets on unchanged
media remain rejected without invalidating the current owner.
No live SD driver binding or new hardware operations. Caller must
use the adapter for all accesses and serialize evidence and I/O;
direct use of the underlying arbiter bypasses these checks.

136 reference scenarios per native x86-64, AArch64/QEMU and
ASan/UBSan: five owner types, five identity failure types and five
lifecycle phases, normal ownership handoffs/read-only permissions,
uncertain retirement and rejection of stale tickets. CI extended.
Regression: owner 2102, identity 1299, block adapter 56, real FatFs
39, visual 27, routes 34, MEAPI 240 (234 passed, six skipped).

Cached CID and sampled presence cannot establish continuous physical
identity. No physical DMA retirement, all-path exclusion, hardware
qualification, firmware build or installation. GUI save disabled.
Next: compose the identity-bound adapter with block and filesystem
lifecycle on the existing RAM-disk fixture before live admission.
