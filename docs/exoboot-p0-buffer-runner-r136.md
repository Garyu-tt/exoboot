# R136 - freestanding generated buffer lifecycle

Extract bounded copy, tail zeroing, permission observations, cache
publication, synchronous invocation, retirement and clearing from the
Linux adapter. Common code works with one caller-owned 4 KiB buffer,
validates source disjointness and alignment, and requires explicit
provider callbacks. No allocator or Linux functions in the common
module. Keep the existing persistent runner and terminal quarantine.
The Linux adapter still owns VMA transitions and native invocation.
No live Tegra MMU implementation, physical execution, deployment or
license resolution is implied by this refactor.
