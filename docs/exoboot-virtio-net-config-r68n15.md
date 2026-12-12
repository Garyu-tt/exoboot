# R68n15 - VirtIO-net device configuration model

Baseline c9ed8a27. Reuse the R68n14 frame adapter and R68n13
split queues. VirtIO 1.2 sections 2.1, 2.2, 3.1, 5.1:
https://docs.oasis-open.org/virtio/virtio/v1.2/virtio-v1.2.html

Transport-independent C model offers VERSION_1, MAC and STATUS.
VERSION_1 is required; unsupported features leave FEATURES_OK
clear. Sequential cumulative ACKNOWLEDGE, DRIVER, FEATURES_OK
and DRIVER_OK; DRIVER_OK requires both validated queues.
FAILED and DEVICE_NEEDS_RESET block frame processing until reset.
Synchronous reset clears queue state and negotiated features,
increments a nonwrapping lifecycle generation and retains the
stable MAC and link observation. Caller must quiesce guest and
backend and provide initially empty queue rings on reprovision.
Config snapshot exposes MAC and little-endian link status;
8-bit config generation changes on link transitions. Link-down
blocks modeled data processing. Invalid descriptor chains latch
NEEDS_RESET; invalid caller arguments do not latch a fault.

Restricted subset: no transport registers, per-queue enable,
notification, interrupt delivery, concurrent guest execution,
DMA, offloads, indirect descriptors or actual guest driver.
Optional MAC negotiation is modeled; future fabric binding must
ensure the guest uses the authorized MAC. Link is a supplied
observation, not a real network probe. No C-to-Python backend
binding or usable platform network capability advertised.
No console contact or firmware activation.

1354 counted configuration cases per architecture and sanitizer:
all 255 nonzero status values at five stages, 64 individual
feature bits, valid optional feature subsets, rejected feature
sets, reset, link/config readback, queue validation, data gating
and fault transitions. CI guest-memory workflow extended.
