# R48 - bounded screenshot request windows

Native only. R48 KVM submits up to four consecutive unauthenticated screenshot-read requests before draining the corresponding ordered replies on the existing management lane. Fixed 536-byte wire slots, DMA ABI and firmware broker remain unchanged. Authenticated input is serviced between windows; mutations are never batched. Transport exceptions or negative/incomplete window receipts poison the client session; the viewer exits on any invalid chunk. No replay after ambiguous transport failures. Older firmware continues single-request mode.

For a 3686400-byte raw frame, 7373 reads become 1844 windows; the count of wire slots remains unchanged. This is a scheduling improvement, not measured 4x throughput or a larger physical USB transfer. A full window can increase input latency and real USB driver behavior requires hardware acceptance.

Validation: 48 ordered screenshot reads in 12 windows under simulated TX backpressure; 200 simulated link sessions; 30 Python MEAPI tests; 20 route tests; full ARM build. Existing compiler/linker warnings remain. No physical Switch access, deployment or storage modification. R37 activation remains unresolved, Safe stays R44.

Native Nyx 523525 bytes; SHA256 ecd78e7c49d58b1dfa792399ab911bc77d70db76d369efc5545026c4e9a72f2a.
