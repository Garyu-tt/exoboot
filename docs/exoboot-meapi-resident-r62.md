# R62 - resident MEAPI ownership/handoff contract

The existing R21 IPC mailbox is retained for cooperative diagnostic traffic.
Its ordered loads/stores do not provide DMA isolation or an independent
scheduler. R62 adds a pure C supervisor-side resource state machine, not a
new mailbox, physical memory map, or actual resident firmware.

## Source audit
- bootloader/hos/hos.c resets USBD, USB2 and DMA for sleep validation, then
  parks BPMP. Keep this behavior for stock Horizon.
- bootloader/l4t/l4t.c hands execution to vendor BPMP firmware. Do not claim
  BPMP as unused hardware or replace its power/thermal/DRAM responsibilities.
- Nyx's current USB backend has a single cooperative scheduler; R61 WDT
  candidate remains disarmed by default.

## Contract
Preboot owns only its qualified resources. Prepare a transition, stop
accepting work, obtain explicit device-release and DMA-drain evidence,
commit the next owner/placement and increment epoch. Old requests must be
discarded. A failed or ambiguous transition latches a fault; no implicit
device reclaim or hardware reset. An abort before release requires trusted
proof that old ownership is unchanged. A successful preboot return does not
automatically reacquire resources. A new supervisor must provision again
with independently verified ownership.

Placement options: local (no retention for guest), cooperative guest
(Linux/Windows, only with verified scheduler, memory/DMA isolation and
power/thermal preservation), external (only with independent hardware path).
Stock Horizon is intentionally not a cooperative guest in this contract.
External placement represents a separately qualified topology, not a
software transfer from BPMP to an MCU. Each retained USB/WLAN resource
requires its own reservation evidence. Evidence must come from a trusted
platform backend and cannot be inferred from a guest claim. The state
machine does not itself enforce physical access permissions.

## Next gates
Implement a preboot radio backend on verified hardware, then test a
cooperative guest with explicit reservation, ordered IPC and DMA barriers.
Consider A57 scheduling only after measuring latency and isolation.
Maintain R60 stable logical NIC identity; continuity of actual WLAN, IPMI
and guest TCP sessions still needs hardware evidence. No changes to
stock HOS/L4T launch, hardware registers, secure monitor or authentication.
No live device access or deployment.

## Validation
12288 combinations of guest, placement, resource mask and qualification
evidence; lifecycle tests for stale epochs, incomplete quiesce, lost
qualification, fault latch, stock guest release and epoch exhaustion.
Host C test and CI integration. R62 is a reference contract, not actual
cross-OS residency. Native host R62, Safe R44; R61 hardware candidate and
previous activation blocker remain open.
