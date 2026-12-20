# Installed1280 stock memory predicate

The standalone `stock_installed1280.awk` reads one immutable copy of meminfo from standard input. It has no launch, collection or device operations. **Exit 0 only records sufficient general free memory for the declared reservations.** Exit 3 records a shortfall. Any other result, malformed output or mismatch with an independent calculation must stop admission. A policy or data error normally returns 2. Require exactly one complete receipt line, empty stderr, the expected phase and `launch_authorized=0`.

| Phase | General free floor, KiB | Concurrent transfer |
|---|---:|---|
| prestage | 1,941,504 | Full 32 MiB reserve, including 4 MiB working space |
| poststage | 1,908,736 | Completed staging, no remaining transfer |

General free equals MemFree minus CmaFree. No cache, swap, prior-file recovery or process RSS credit applies. The 1,864 MiB floor comprises 1,280 guest, 128 fresh COW including metadata, 8 backend, max(280 startup, 24 steady + 256 shadows), 128 host, 8 capture, 16 evidence and 16 mapping margin. All existing RAM use must already be reflected in the latest snapshot. The policy does not bound scatter/gather entries or graphics driver allocations.

## Contract for future integration

Use the reviewed, pinned BusyBox as the `bb` shell function and verify the exact awk bytes in a private directory. This file is 4,422 bytes, SHA-256 `d2f596383609af087c41603427187031817efb274aab4c020a2a1185a0592d78`. Use the function below with six arguments in the listed order. Supply only canonical, independently validated ASCII decimal quantities. No extra awk variables, files or assignments may follow the program.

1. Reviewed awk filename.
2. Private immutable regular file with one fresh, complete, successful meminfo copy. Verify identity before and after the calculation. Repeat for each gate.
3. Literal `prestage` or `poststage`. Apply poststage at launch, admission and the final detached check before COW creation.
4. Measured compressed base size in bytes.
5. Measured compressed base allocation in 512-byte stat blocks.
6. Prestage transfer allocation in bytes, or exactly zero after completion. For prestage sum all concurrently present archive, wire, extracted and control file sizes rounded separately to 4096 bytes, then add 4,194,304 working bytes. The accepted total ranges from 4,198,400 to 33,554,432 bytes. The entire 32 MiB remains reserved even for a small transfer.

```sh
stock_capacity() (
    [ "$#" -eq 6 ] || exit 2
    LC_ALL=C
    export LC_ALL
    nbytes=$(bb wc -c <"$2") || exit 2
    nlines=$(bb wc -l <"$2") || exit 2
    bb awk -v phase="$3" -v snapshot_bytes="$nbytes" -v snapshot_lines="$nlines" \
        -v base_bytes="$4" -v base_blocks="$5" -v transfer_allocation_bytes="$6" \
        -v guest_mib=1280 -v cow_cap_mib=128 -v backend_mib=8 \
        -v startup_runtime_bytes=293601280 -v steady_runtime_bytes=25165824 \
        -v gpu_shadow_mib=256 -v host_reserve_mib=128 -v capture_reserve_mib=8 \
        -v evidence_reserve_mib=16 -v mapping_margin_mib=16 -v transfer_reserve_mib=32 \
        -f "$1" <"$2"
)
```

The base must already be resident and sealed, 682,305,938 bytes and 1,332,632 blocks. Independently confirm same boot, RAM mount, stable device and inode, read-only state, SHA-256, sole link and full kernel and expanded initrd residency. Preserve all prior evidence. Require quiescence, a new empty COW location and the independent profile and runtime checks. The awk process cannot authenticate these conditions or prove caller declarations. A missing original input requires separate restaging and a new review.

The accepted input is an ASCII Linux meminfo snapshot with LF endings, 256 lines and 65,536 bytes at most. Each line contains a distinct key, a canonical nonnegative integer and kB, except the four unitless HugePages counters. MemTotal, MemFree, CmaTotal, CmaFree, SwapTotal, SwapFree and SwapCached are mandatory, page-aligned and limited to the 4 GiB platform. The three swap quantities must be zero. Both wc measurements are needed because the tested BusyBox awk can split records at NUL. The caller must independently verify a successful complete snapshot. A syntactically valid forged or stale subset cannot prove freshness.

## Offline verification

Run here in Linux with Python 3.9+ and the local hash-pinned x86-64 Alpine BusyBox 1.38.0 and musl loader. No physical ARM64 BusyBox was exercised. The pinned `report.json` contains eight historical general-free amounts. Only those totals are used in synthetic fixtures. Ancillary field values are test inputs, with no claims about the physical system after G06.

```sh
export G06_BUSYBOX=/path/to/busybox G06_MUSL=/path/to/ld-musl-x86_64.so.1
sha256sum -c BUSYBOX.sha256
python3 -B -m unittest -v test_installed_gate
python3 -B -O -m unittest -q test_installed_gate
```

The BusyBox suite skips if either path is unset and fails on a digest mismatch. The tests also execute the shell fragment above under the pinned BusyBox sh with a temporary synthetic snapshot. No existing launcher is invoked.
