# Fresh bounded COW feasibility, Native18 installed1280

The hosted compressed-disk API supports smaller whole-MiB limits. **The published S36 contract requires exactly 128 MiB.** Keep that gate unchanged. This is offline sensitivity work for a separate, disposable diagnostic. It grants no launch authority. The historical G11 reading precedes any G12 retention.

## Contract and arithmetic

Skrillex tools/linux/replay.c lines 470–491 and 518–519 require the Zstd build and the compressed base, overlay path and limit together for writable media. The CLI and replay_compressed_disk.h allow 1 through 1,024 MiB. The backend additionally needs room for at least one slot. A different limit cannot reopen an existing overlay.

Exoboot p1-stock-installed1280-preflight-20261220/stock_installed1280.awk checks the exact cap at line 24 and exact phase totals at line 49. The stock mount predicate checks 32,768 empty pages, mount identity and the fixed source. Native18 candidate10.py lines 143–155 seal the entire proposed 30-word argument vector. Substituting another cap fails the current contract even if the arithmetic fits.

The independent fixed allowance in MiB is 1,280 guest + 8 backend + 128 host + 8 capture + 16 evidence + 16 mapping + max(280 startup, 24 steady + 256 GPU) = 1,736. Charge the full overlay limit on both checks, plus 32 MiB for transfer before staging. The model assumes the original sealed base remains fully resident. It gives no credit for CMA, cache, data removal, sparse allocation or pending work. Reuse of the same scalar after staging cannot establish admission.

| Cap MiB | Pages | Writable 64 KiB slots | Guest bytes to fill at 512 B per distinct chunk | Pre KiB | Post KiB | Pre margin against 1,925,848 KiB |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 64 | 16,384 | 1,017 | 520,704 | 1,875,968 | 1,843,200 | +49,880 |
| 80 | 20,480 | 1,273 | 651,776 | 1,892,352 | 1,859,584 | +33,496 |
| 96 | 24,576 | 1,529 | 782,848 | 1,908,736 | 1,875,968 | +17,112 |
| 112 | 28,672 | 1,785 | 913,920 | 1,925,120 | 1,892,352 | +728 |
| 128 | 32,768 | 2,041 | 1,044,992 | 1,941,504 | 1,908,736 | −15,656 |

The 3 GiB logical disk has 49,152 chunks. Each map is page-rounded from 64 + 49,152 × 4 bytes, giving 200,704 bytes. The data start is 405,504 bytes after rounding the 192-byte header and both maps together. Every whole-MiB limit here gives 16 × MiB − 7 slots and file length cap − 53,248 bytes. A new overlay's header and first map initially occupy only 200 KiB. Slots remain in use even when a chunk is overwritten.

On the old reading, 112 MiB is the whole-MiB arithmetic ceiling. 113 misses by 296 KiB. For sensitivity, another 32 MiB retained before staging leaves 728 KiB margin at 80 MiB and a 15,656 KiB shortfall at 96 MiB. With 48 MiB retained, even 64 leaves just 728 KiB. These are examples of future net memory loss, independent of the preserved 32 MiB transfer reserve. Recalculate from each fresh reading without double-counting prior artifacts.

## Evidence and risk

* S32, S33, S34 and S35 public closed COW digests equal the Native18 fresh-control digest 4135eac2e9507f8182d97c1de485bbb38e4a081755f21d794e58de2e6a47b8f7 for 134,164,480 bytes. S33 explicitly reports 12,288 bytes read and zero written. The Native18 262,144-instruction local control recorded zero reads and writes.
* S35 reached systemd on a read-only root. Its last sampled 4,561,628,552 instructions preceded operator TERM, without final counters. Matching archived bytes establish no retained slot growth. Unflushed activity cannot be reconstructed. These measurements provide no upper bound for the later read-write root, journaling, SDDM or Plasma. The base is still presented at full logical size, so filesystem free space alone cannot predict slot exhaustion.
* The synthetic test filled every slot on a fresh anonymous overlay with one 512-byte sector per distinct chunk. At 80 MiB, 651,776 guest bytes sufficed. Even the current 128 MiB cap filled with less than 1 MiB of sparse guest writes. A contiguous stream can use the full slot payload. No frequency or probability of either pattern follows from the historical evidence.
* At capacity, revisiting an allocated chunk worked. Requesting a new chunk returned ENOSPC. A single 1,024-byte data segment crossing an allocated and an unallocated chunk failed without changing bytes. The same payload in two segments changed the first 512 bytes before the second callback failed. Both write-through and writeback returned a completed VirtIO request with status IOERR. The modified prefix remained after explicit flush and reopen. This matches the committed-prefix contract in virtio_block.h lines 15–20. See virtio_block.c lines 73–87 and 136–155 and replay_compressed_disk.c lines 323–354.
* An I/O error can reach the guest while execution continues. replay_disk.c counts committed bytes. The normal terminal line in replay.c reports aggregate reads, writes and flushes. It omits rejected writes and dirty slot counts. Map snapshots record flushed allocations, and aggregate write bytes do not determine their count. A clean terminal line alone cannot certify reliable storage.

Prefer the largest independently qualified cap that passes fresh phase checks and covers the measured target workload with explicit room for uncertainty. Historical data support no reduced cap for full stock acceptance. An 80 MiB candidate buys 16 MiB of additional staging margin over 96 at a cost of 256 slots. A 64 MiB candidate loses another 256. For exploratory use, require a new versioned contract and argv, exclusive empty tmpfs with its own exact source/path/page count, fresh overlay, unchanged base and all other guards, new positive and refusal tests, and an independent writable control. Treat a full map, any storage error or uncertain write capacity as inconclusive. Require direct evidence of read-write remount and no failed writes before making broader claims. Keep old evidence and never reuse a failed overlay.

## Reproduce locally

Only standard Python is needed for the arithmetic check.

~~~sh
python3 -IB sizing.py
python3 -IBO sizing.py
~~~

For the backend test use a separate Linux build directory containing probe.c, the public Skrillex source tree and an existing GCC and libzstd. Use SKRILLEX_PARENT at commit 641471e010fe0cec76ba336bf00b7dd5d7d017ef and a fresh BUILD_TMP directory. Run from this directory. The linker redirects only two test names to anonymous memfds. File reopening, the actual COW backend and VirtIO request handlers run locally. The base uses a synthetic zero index and a dummy original-image identity. The test accepts no input paths. It bypasses real pathname selection and does not qualify mount policy, physical memory pressure, a filesystem, a guest, or an ARM64 executable.

~~~sh
export TMPDIR="$BUILD_TMP"
s="$SKRILLEX_PARENT"
nice -n 19 taskset -c 0 gcc -Wall -Wextra -Werror -O2 -std=gnu11 \
  -DSKR_REPLAY_KERNEL_ZSTD -I"$s/include" -I"$s/source" -I"$s/tools/linux" \
  probe.c "$s/tools/linux/replay_compressed_disk.c" "$s/source/virtio_block.c" \
  -Wl,--wrap=open64,--wrap=__open64_2 -lzstd -o "$BUILD_TMP/probe-local"
nice -n 19 taskset -c 0 "$BUILD_TMP/probe-local" | cmp - probe.csv
~~~

GCC 15.2 on AMD64 passed all six caps, 24 IOERR requests and six matching-cap reopen checks. The 1 MiB case validates the low endpoint. The 113 MiB row in sizing.csv is arithmetic only. sources.sha256 records public inputs relative to sibling exoboot and skrillex trees. The parent SHA256SUMS covers the portable experiment files.
