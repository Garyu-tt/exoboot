# S31 compressed-base memory capacity checkpoint

This packet records a read-only arithmetic gate and its source/observation
inputs. It does not record a physical launch, BusyBox qualification, successful
Linux/KDE session or a proven NVIDIA allocation bound.

`inputs.json` distinguishes the operator's reported historical meminfo values,
the completed compressed packer size/hash, the backend author's 8 MiB reserve
and 256 MiB complete COW-file cap, exact stock input-copy sizes, and explicit
policy allowances. `stock-kernel-prefix.log` is an exact copy of the first five
lines from the preserved original stock run; its decoded ELF is 66692624 bytes.
`source-identities.json` pins the pre-lifetime-change source and native kernel
configuration. `primary-sources.json` pins upstream memory-accounting and
ramfs semantics.

The operator-reported MemFree 3481124 KiB includes CmaFree 515072 KiB. The gate
preserves the whole latter amount and gives no credit for MemAvailable/Cached.
The compressed artifact rounds from 682305938 bytes to 682307584 bytes of 4 KiB
pages. Pre-stage accounts for that future residency; post-stage credits only
the supplied measured resident extent already reflected in live MemFree.
Unallocated remaining pages are still reserved. The complete COW cap is always
reserved, including its on-file metadata; heap index/maps/buffers are separate.

The peak is the maximum of startup and steady requirements. Startup reserves
the input copies plus the greater of the 38 MiB staging phase and a conservative
128 MiB decoder allowance, plus 16 MiB core policy. Steady reserves the selected
input lifetime, core policy and 256 MiB VirtIO GPU host shadows. The additional
128 MiB host reserve is a policy allowance, not a measured renderer limit.

At that historical snapshot, the unchanged old input lifetime refuses by
53416621 bytes. A separately implemented and qualified early-release lifetime
would leave 48062464 bytes under these same explicit assumptions. The runtime
author and independent reviewer received that proposed host-only change; this
packet does not claim it was already qualified. A fresh memory read, actual
qualified binary/backend identities and renderer/RSS/CMA observations remain
necessary before interpreting a fit as useful for a bounded physical trial.

`offline-result.json` records **26 passing** arithmetic/refusal controls on
the exact script/test hashes, using the local awk implementation. Tests cover
integer boundaries, staging equivalence, partial residency, startup dominance,
arbitrary irrelevant cache estimates, malformed/missing/duplicate fields,
swap, unsupported 1024 MiB LD16 configuration and over-credit attempts.

See [native-memory-admission.md](../../../tools/p1/native-memory-admission.md)
for the portable BusyBox invocation, contract, retained alternatives and the
specific conditions for S31. No network, module, mount, disk or device action
was performed by this development lane.
