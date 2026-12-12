# R129 - audited generated-page descriptor delta

R128 ARM64 callable job 150753351503, run 49012031007, completed
successfully, including the architecture-specific cache primitive.

Derive a single-page permission delta between independently audited
READY and EXECUTING snapshots. Return the target VA, descriptor pool
offset/address, exact old/new values and table indices. Verify the
changed entry is reachable as the target leaf. Reject unrelated
descriptor changes, wrong phase, bad topology and multi-page generated
regions. Both directions use identical logic; failure preserves output.
This is an offline plan only, not a live PTE write, TLB operation,
physical mapping, or an authorization to execute. The caller must
establish actual ownership and synchronization separately.

Local test covers synthetic and real R115 image, both directions and
68 refusals per fixture. Existing ELF/MMU regression included.
No physical Switch operation, firmware deployment or retry of blocked
installation. Hosted R129 result pending.
