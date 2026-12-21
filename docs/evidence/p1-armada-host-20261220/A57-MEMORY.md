# Cortex-A57 and shared memory for Exodus

**Keep the single-vCPU installed1280 baseline, zero host swap and existing
memory floors.** First measure peak allocations during graphics startup
and the cost of the first write to each compressed disk chunk. The SD
scheduler is a separate experiment for a later SD-backed system.

This is a source review of [Armada's Switch port](https://github.com/ETCHDEV/armada/tree/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch/)
at 8c71a6a5cefb5712406d1298152187daef892104. No Armada program was run.

## Host instructions and guest ordering

* Armada's build-packages.sh lines 11–24 targets Armv8.0 with CRC and A57
  tuning for Mesa, gamescope, MangoHud and FEX. build.sh lines 32–43
  replaces matching installed packages. Keep Exoboot's existing
  [runtime flags](https://github.com/Garyu-tt/exoboot/blob/850cb09ed9765fc3c61d7fb6be9cba6cc1b7cd36/tools/p1/build_integrated_native_runtime_v2.py)
  at lines 393, 506 and 551–566, including -mcpu=cortex-a57 and
  -mno-outline-atomics. Check the loader, libraries and generated code
  separately for unconditional later-ISA instructions. A reachable CPU
  dispatch fallback matters more than a count of opcodes in an ELF.
* Armada kernel/armada.config line 28 enables
  [patch 0002](https://github.com/ETCHDEV/armada/blob/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch/kernel/patches/0002-arm64-emulate-LSE-atomics-for-userspace.patch).
  It traps selected EL0 Armv8.1 LSE atomics and the distinct Armv8.3
  LDAPR acquire load. It keeps HWCAP_ATOMICS clear. Each trapped operation
  costs an exception. Its [test](https://github.com/ETCHDEV/armada/blob/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch/kernel/tests/lsetest.c)
  checks widths, wrap, CAS/CASP, LDAPR value and four workers making
  20,000 increments each. A correct count alone cannot establish ordering.
  For Exodus retain the native A57 exclusive paths and test message
  passing, locked RMW, fences, split-page faults and contention separately.
* Armada build.sh lines 216–225 disables several FEX TSO controls. Its
  README warns of crashes and hangs. Keep x86 ordering requirements.
  [Skrillex's LOCK contract](https://github.com/Garyu-tt/skrillex/blob/612cc924d2c54d9b46a53ff565e9d500311479ae/docs/machine.md) at lines 145–160
  relies on external serialization. Its [CMPXCHG8B tests](https://github.com/Garyu-tt/skrillex/blob/612cc924d2c54d9b46a53ff565e9d500311479ae/tests/x64_cmpxchg8b_regression.c)
  and [fixed-cache lease tests](https://github.com/Garyu-tt/skrillex/blob/612cc924d2c54d9b46a53ff565e9d500311479ae/tests/x64_native_fixed_cache_concurrent.c)
  address different properties. Neither qualifies guest SMP.

## A 4 GiB ledger

Use fresh MemFree minus CmaFree in KiB at every gate. Exclude swap, CMA,
Cached and MemAvailable credits. Already resident immutable files and old
evidence have reduced free RAM. Verify their identity and residency.
Charge only additional copies. Count one DMA allocation once across imports.
Guest RSS and page cache lie within its mapping. Separate host shadows,
scatter/gather arrays and driver allocations can consume additional RAM.

| Installed1280 policy | KiB required |
| --- | ---: |
| G08 read-only, no overlay | 1,777,664 |
| Stock after staging with fresh 128 MiB COW | 1,908,736 |
| Stock before staging, including 32 MiB transfer | 1,941,504 |
| Stock after staging plus maximum SG arrays and command sensitivity | 2,173,008 |

The [preflight](https://github.com/Garyu-tt/exoboot/blob/850cb09ed9765fc3c61d7fb6be9cba6cc1b7cd36/docs/evidence/p1-stock-installed1280-preflight-20261220/README.md)
charges 1,280 MiB guest, 8 disk, 128 host, 8 capture, 16 evidence, 16 mapping
margin and the larger of 280 startup or 24 core plus 256 GPU shadow.
The last row adds 256 MiB SG and 2,128 KiB commands to the steady phase.
It illustrates exposure. Driver and allocator peaks remain open.
[G08's final margin](https://github.com/Garyu-tt/exoboot/blob/850cb09ed9765fc3c61d7fb6be9cba6cc1b7cd36/docs/evidence/p1-g08-native16-physical-20261220/G08-START-1442.md)
of 212,160 KiB would leave 81,088 KiB after COW alone at that historical
reading. It grants no stock admission. Run python3 -B shared_ram.py for
four synthetic accounting checks.

## Pressure and I/O trials

Armada enables MGLRU in kernel/armada.config lines 34–35. Its tmpfiles
60-armada-switch-mglru.conf requests a 1,000 ms minimum age. Test the
default first. Protected working sets can increase OOM risk. Assume no
particular victim. The [game-memory helper](https://github.com/ETCHDEV/armada/blob/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch/system_files/usr/libexec/armada-switch/game-memory)
checks every 3 s, waits at least 20 s and repeats after 120 s. It advises
private ranges of named idle tasks with process_madvise(MADV_PAGEOUT).
An RSS drop cannot prove net savings or zram placement. The device sources
do not establish a zram capacity. In a separate future profile, measure
physical zram use, refaults and resume latency. Never credit compressed
capacity upfront or target the runner, renderer or display service.

Armada's system_files/usr/lib settings request BFQ and 1,024 KiB read-ahead
for SD cards (udev/rules.d/60-armada-switch-sdcard.rules), 16/64 MiB
background and dirty writeback thresholds (sysctl.d/60-armada-switch-io.conf)
and a 48 MiB volatile journal. No queue-depth change appears in that rule.
The installed RAM-backed path instead has [one VirtIO block queue](https://github.com/Garyu-tt/skrillex/blob/612cc924d2c54d9b46a53ff565e9d500311479ae/source/virtio_mmio.c)
with up to 256 split-ring descriptors. Preserve negotiated FLUSH semantics
and the [backend's](https://github.com/Garyu-tt/skrillex/blob/612cc924d2c54d9b46a53ff565e9d500311479ae/tools/linux/replay_compressed_disk.c) data
sync before publishing and syncing its next COW map. Monitor the 2,041
64 KiB slots independently of guest free space.

Compare matched cold and warm runs by boot, Xorg, desktop and app launch.
Keep the same image, power profile and clock source. Alternate trial order.
Record host ordinary free and CMA separately, memory and I/O pressure
stalls, guest faults, GPU peaks, retired instructions and emitter calls.
For storage record decompressions, first writes, queue occupancy and p95/p99
read and flush latency. Defer background indexing and downloads, then
reintroduce one load at a time. Only on real SD media vary BFQ, read-ahead
and writeback separately. Reject changes causing lost writes, OOM, timing
or rendering regressions. No physical performance improvement was measured.
