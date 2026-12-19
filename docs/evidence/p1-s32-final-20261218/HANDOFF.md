# S32 final archive and full COW backup

## Verified laptop copy

Only laptop WSL files were accessed. No physical-device, USB, serial, deletion
or unmount command was issued by this audit. The original captured archive and
the failed earlier export remain untouched.

Archive `s32-final-02.tar.gz`, 285537 bytes, SHA256:
`6ff8bc2dd6e50e684a4f7e64c94146b5ac22e8801ff99728df23f1b0aaf02eb6`.
All 43 members are regular files with validated relative, unique paths; their
total size is 135358287 bytes. The entire gzip stream passed its CRC check.
Extraction used a new directory, exclusive file creation and no tar link or
permission restoration. Every file was streamed to disk with SHA256, flushed
with fsync, then reopened and fully hashed again. Archive identity and hash
were unchanged after extraction.

The complete `cow/tmpfs/root.cow` is **134164480 bytes**, SHA256:
`4135eac2e9507f8182d97c1de485bbb38e4a081755f21d794e58de2e6a47b8f7`.
The expected digest matches the independently read-back copy. Full files stay
on the laptop under:

`/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-s32-stage-bbd0941-01/s32-final-verified-handoff-01`

`archive-verification.json` is the exact laptop receipt, including all member
sizes/hashes. Git contains 17 selected small original files and a derived
summary, not the COW, compressed archive, full runner log or build manifest.
Each selected original was checked against its member hash after transfer.

## Actual physical run result

S32 ran from **2026-12-18T20:23:19Z to 20:53:18Z**. The owner stopped runner
PID **18197**, starttime **7821507**, with SIGTERM after the equivalent hosted
run proved the old CPU-vendor/libc incompatibility. Raw status **143** is this
owned stop, not an observed physical guest crash. Physical serial contains
neither `/init` nor panic and ends at guest 74.908615 seconds after virtio-mmio
enumeration and initialization of the machine keyring.

The last periodic runtime record explicitly has `final=0`; it is **not the
exact terminal retirement count**:

| Counter | Last recorded value |
|---|---:|
| Retired instructions | 897305703 |
| Runner calls/results | 109549 |
| Recorded elapsed nanoseconds | 1794435205513 |
| Native blocks | 435969373 |
| Cache hits | 204158341 |
| Counter overflow / accounting fault | 0 / 0 |

Last RIP: `ffffffff817b64ea`. This gives about 0.500 million retired guest
instructions per recorded elapsed second during this partial kernel boot;
it is not desktop performance or a completed-boot benchmark.

The native NVIDIA Tegra X1 presenter opened a 720×1280 output for a rotated
1280×720 guest, reporting `cpu_upload=0 readback=0`. VirGL reported hardware
GL, one connected scanout and two capsets. There are **no producer, consumer
or resource frame records and no final frame totals**. These logs establish
host graphics initialization, not guest frames or KDE acceptance.

All five final input seals match the launcher pins: runtime, AArch64 loader,
original kernel, expanded original initrd and immutable compressed disk base.
The retained build-manifest and launcher digests also match their seals.
Supervisor output contains 94 successful asset checks. These are checks of
captured physical evidence; this audit did not rehash live Switch files.
Last RSS was 193740 KiB; peak recorded HWM 258616 KiB. CMA free remained
515072 KiB in the recorded samples.

Runtime source is published Skrillex `9ace70f9b95ead2a92737a22553479ff3855102e`,
tree `489fbd9debc4ce680751f55ba5e2df3a1c1bd89a`, experimental AMD64-v1.
The runtime build manifest's `physical_execution=false` describes its earlier
cross-build scope; it is retained as recorded and is not a relabelled run
result. No release CPU qualification is claimed.

Root owns any subsequent memory offload, hardware cleanup and S33 launch.
The full, verified COW copy is now available before that decision.
