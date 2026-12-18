# Physical S31 preparation: stock compressed Ubuntu

The target is the original x86-64 Ubuntu kernel, initrd and disk reaching a
graphical desktop on the physical Switch. This packet currently records
input staging, native-runtime preflight, launcher review and the verified
physical start. **S31 started at 15:49:57 UTC and remained running in the
15:53:16–15:53:44 device snapshot. No completed stock-guest or KDE result is
accepted.**

| Packet | Observed scope |
| --- | --- |
| [staging-01](staging-01/) | Target BusyBox prestage admission; original base/initrd checks, previous addon preservation, kernel reuse and read-only tmpfs residency. |
| [preflight-01](preflight-01/) | Exact final RDSSP runtime delivery/dependencies; eight-instruction synthetic native HLT; NVIDIA context and cleanup-frame evidence. |
| [launcher-review](launcher-review/REVIEW.md) | Independent source review and 14 host controls for final launcher SHA `a384454b7d1da2406e05117ebdeb02a113f14e12bdaa13c1036c5317df121420`. |
| [start-01](start-01/) | Immutable actual launch, target gates, argv/process identity and bounded early logs; archive SHA `7c7edc7395f1a945277bfcf9082d7c895e01ad6aa1ebd5839e76f42a04ed962f`. |
| [Full native v3 build](../p1-integrated-native-runtime-rdssp-proshka-20261218/) | Separate 69-command build/component qualification of source `f393c246...`; its `physical_execution: false` scope is preserved. |

Only the coordinator operates the physical USB, network or console. Host
boot remains `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. The accepted WSL NCM
channel carries files into fresh RAM directories; A-slot, common IPL and SD
remain the rollback baseline. Saved prefixes do not stop the live capture.

The storage base is 682,305,938 bytes, SHA256
`91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f`.
Its reconstructed 3-GiB logical disk matches the unchanged original image.
The guest sees ordinary virtio-block; compression and the bounded separate
COW belong to the host. A 1536-MiB guest and 256-MiB total-file COW cap are
explicitly charged in admission alongside backend, runtime, GPU and host
allowances. No Cached or MemAvailable credit is used.

Actual prestage admission passed with only 4,386,816 bytes beyond all stated
reserves. The base is already resident in a separate read-only 704-MiB tmpfs.
The saved final poststage admission passed with 8,552,448 bytes remaining
at launch. Its exact result is reproduced from the immutable start snapshot;
the policy is not a measured upper bound for NVIDIA allocations.
The sole frame observed in the saved preparation evidence
has resource 0 and zero guest GPU commands. No guest rendering or desktop
result follows from it.

The [continuation journal](../../P1-CONTINUATION-20261218.md) and
[shared queue](../../P1-TASK-QUEUE.md) identify current ownership and next
conditions. Each future attempt must add its actual launch, raw completion,
input identities and frame counters without rewriting earlier evidence.
