# Stock Plasma memory after G06

The minimum policy threshold is **1,908,736 KiB** after staging and **1,941,504 KiB** before staging the remaining transfer. No post-G06 admission is established. The 2,022,556 KiB reference is from the final G06 gate **before** its runner started. The amount remaining after that run is unknown.

Run here on Linux with Python 3.9+ and awk. Only the pinned public summaries, seals and launch sources in the local Exoboot tree are read. Tests feed synthetic text to the two reviewed awk calculations without running either launcher.

```sh
python3 -B stock_preflight.py ../../.. | cmp - report.json
python3 -B -m unittest -v test_stock_preflight
python3 -B -O -m unittest -q test_stock_preflight
```

See [BUSYBOX.md](BUSYBOX.md) for the standalone capacity check, its test dependencies and its limits.

## Accounting

Use MemFree minus CmaFree in KiB with zero swap. The poststage policy in MiB is

```
1280 guest + 8 disk + 128 host + 8 capture + 16 evidence + 16 mapping margin
+ 128 new COW + max(280 startup, 24 core + 256 GPU shadows) = 1864
```

The full installed mapping is charged including the BIOS region. Two independent derivations agree. Add 128 MiB COW to G06's 1,736 MiB, or subtract 256 MiB guest and add 16 MiB margin to the earlier 2,104 MiB stock comparison. The startup allowance retains 120,614,296 bytes of input copies (kernel 15,128,968, expanded initrd 38,792,704, decoded ELF 66,692,624), 128 MiB decoder, 24 MiB core and 13,603,432 bytes margin.

The 32 MiB transfer reserve includes 4 MiB working space plus the page-rounded sum of **all** concurrent received files, encoding, archives and extracted copies. For scale, the 668,536-byte locally qualified diagnostic runner alone occupies 656 KiB. No transfer or physical use of that candidate is assumed. The module function `compare_saved` compares saved scalar KiB values, the authenticated base extent in 512-byte blocks, and for prestage a list of transfer file sizes in bytes. Zero margin meets the arithmetic threshold. Every result leaves launch authorization false.

## Retention and sensitivity

S35's reconstructed final general free was 2,172,100 KiB. The saved end snapshot before G01 gives 2,167,700 KiB. By G06 final admission free memory had fallen **149,544 KiB net** since S35 admission. This includes all retained RAM then present, including old evidence, COW pages, control files and binaries. The difference also includes unrelated changes and previous offloads. A per-file total cannot be inferred. No prior file is released, charged twice or credited as reclaimable. No previous process RSS, free CMA, Cached or MemAvailable is added.

| Independent alternatives against G06 final admission | Before transfer, KiB left | After staging, KiB left |
|---|---:|---:|
| Before any further growth | 81,052 | 113,820 |
| Only the five selected G06 files | 79,744 | 112,512 |
| Assume 24 MiB total extra G06 retention | 56,476 | 89,244 |
| Same assumption plus another expanded initrd | 18,592 | 51,360 |
| Same assumption plus another initrd and kernel | 3,816 | 36,584 |
| Another compressed base alone | −585,264 | −552,496 |
| Full separate GPU entry arrays and command buffers | −183,220 | −150,452 |

The five sizes come from G06-START-0450 and G06-DRIVER-0542. The three control scripts and two log prefixes occupy an estimated 1,308 KiB at 4 KiB per page. This excludes later growth, samples, derived frame counters, capture, other controls and filesystem overhead. The 24 MiB sensitivity uses the former 16+8 allowances as an assumption, not a file-size cap. The separate next-run 16+8 remains reserved. The copy cases represent additional resident files **outside** the transfer reserve. An expanded initrd transfer alone exceeds that envelope. The graphics sensitivity adds 256 MiB of possible backing entry arrays plus 2,128 KiB for commands. Actual use is unknown. Host driver, VirGL and allocator peaks remain unbounded by this policy.

## Conditions still open

1. Establish G06 closure and quiescence. Obtain fresh, independently checked scalar readings before transfer, after staging, at admission and in the detached child immediately before COW creation. A later reading already includes all previously retained files. Reusing the historical deltas on it would double count. Preserve all prior evidence and sole ownership checks.
2. The original S35 awk predicate rejects 1280 MiB with status 2. G06's predicate accepts installed1280 but omits COW. A separately reviewed installed1280 launcher must combine the S35 residency and exclusive COW checks with the G06 guards and the higher floors. Neither existing launcher suffices. Verify the actual runtime on the expanded archive and writable overlay combination independently.
3. Keep the S30 kernel, S32 expanded initrd and S31 compressed base in place. Recheck their S35 SHA-256 seals and RAM filesystem identities. For the frozen boot the base must be read-only on the original tmpfs, single-link, stable before and after the reading, device/inode 19/37783 and 1,332,632 blocks (682,307,584 resident bytes). The G06 hash and mode checks alone do not prove this.
4. Require a fresh private 128 MiB tmpfs with 32,768 pages and an absent COW path. The file is 134,164,480 bytes including a 405,504-byte prefix and 2,041 slots of 64 KiB. Its initial 200 KiB page charge cannot replace the full cap. Reconfirm write capacity, actual root remount through COW and no I/O failures. Historical identical sparse overlay digests give no Plasma write budget.
5. The S35 archive omits early VirtIO GPU and input modules. Verify main-system loading from the installed root, actual seat/VT, logind, SDDM, both buses, KWin, shell, a real application and panel output following the separate stock route and session protocols. A memory comparison gives no session or hardware acceleration evidence.
