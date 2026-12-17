# P0 physical Linux progress — session 2026-12-17

## Confirmed milestone

The physical Nintendo Switch Lite has booted the recovered **ARM64 Linux
4.9.140-l4t** RAM host through the existing Exoboot/L4T launch path. Its USB ACM
host shell answered commands, verified the packaged inputs, and ran the actual
Skrillex on AArch64 against an x86-64 Linux guest. Six bounded physical samples
are preserved, including a preconfigured 600-second native timeout and three
supported-runner comparisons. The second reached 8,000,000 retired guest
instructions and emitted the guest kernel message
`KASLR disabled: 'nokaslr' on cmdline.`

**Guest `/init` and an interactive x86-64 guest shell remain unverified.**
`HOST-ARM64-p0#` is the host shell. These observations do not qualify the
separate bare-metal receiver or clear its memory, DMA, CPU/reset, and launch
admission requirements.

The [Launch action receipt](evidence/p0-physical-linux-20261217/first-physical/47-launch-p0-v1.json)
records Exoboot Launch at **2026-12-17 22:39:39.625847 UTC**. Root observed
USB ACM COM3 at **22:39:50 UTC**. The raw serial captures below independently
contain the host responses and sample results. This pair of timestamps is not
a measured input-to-display latency result.

## Actual host and inputs

The serial evidence identifies `Nintendo Switch Lite`, `nvidia,vali`,
`nintendo,hoag`, `nintendo,nx`, and `nvidia,tegra210b01`. Host `uname` reports
`4.9.140-l4t #139 ... aarch64 GNU/Linux`. Boot ID:
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`.

The observed command line selects
`/switchroot/p0-skrillex-20261217-v1/`, `rdinit=/init`,
`root=/dev/ram0 rootfstype=ramfs`, `pmc_r2p.action=bootloader`, and
`fbcon=map:0`. The first host response records successful hashes for all six
inputs, including both XUSB firmware blobs, the host BusyBox, Skrillex runner,
guest kernel, and guest initramfs.

| Input | Bytes | SHA256 |
|---|---:|---|
| Recovered ARM64 `uImage` | 10,359,243 | `db359bbdc26eb593a9ec44a8d02413c62b0801c851c4e609a3c54b7d789cebba` |
| Fresh host `initramfs` | 17,537,974 | `1251e5a048a40bed0f5053a3d49353a3279649440b4cff6e78c30124c349dbf6` |
| `/p0/ld16-fixed-replay` | 926,152 | `4e896162cc16c3c54b4aa78a267d4c33d1c1beb6e413a5bdbf7b47ac7dcd6a67` |
| `/guest/bzImage` | 15,128,968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| `/guest/initramfs.gz` | 1,063,719 | `f70507a9ce1f00baac2b7b4c6b087221154edade07dabd3509e5e231515b355c` |

The fresh host generator is from Skrillex
`cb2c5ceed864cee807c81025b65bd5c369c08fb1`; the packaged native runner was built
from reviewed Skrillex `366337e59c799df2ec7b2c2d0fc3b1fbcde3dc68`, as recorded
in the [native runner build receipt](evidence/p0-physical-linux-20261217/first-physical/hosted-366337e5-build-receipt.json).
The exact generator command and output identities are preserved in
[ram-host-v1-build.json](evidence/p0-physical-linux-20261217/first-physical/ram-host-v1-build.json)
and [ram-host-v1-manifest.json](evidence/p0-physical-linux-20261217/first-physical/ram-host-v1-manifest.json).
Their build-time `physical_execution` / `physical_execution_verified` false
fields remain unchanged. The later physical observations are separate records.

**Receipt import correction:** the initial progress commit imported a
normalized copy of `ram-host-v1-build.json` (3,126 bytes, SHA256
`ee0c36b66eaf1cd43678b25e8abb9fb7684f233abefb619901225162d8738275`).
A separate corrective commit restores the exact Windows original: 3,191 bytes,
SHA256 `718821c24b694b2119a556d4813818500e0abd98b8908fb5bcb59efa3d42b2ce`,
66 CRLF pairs and no final newline. The earlier import converted CRLF to LF and
added one final LF. Parsed JSON contents are identical; input, output and
manifest hashes are unchanged. This corrects evidence serialization only,
without a new build or physical run. The earlier commit is retained in history.

## Completed samples

All six samples use a 1,536 MiB guest and profile 16, no attached guest disks,
and guest stdin redirected from `/dev/null`. Samples 01–03 use the original
fixed native runner; the comparison variants are identified below. The RAM
host performs no
SD mount or rootfs transition. The raw captures record no guest shell input.

| Sample | Guest instructions retired | Runner calls | Native syncs | Host uptime interval | Raw exit status and boundary |
|---|---:|---:|---:|---|---|
| 01, one automatic sample | 1,453 | 64 | 83 | 2.38 → 2.50 s (0.12 s) | `3`; runner-call limit reached |
| 02, explicit bounded sample | 8,000,000 | 2,855 | 170,788 | 157.61 → 166.51 s (8.90 s) | `3`; configured retired-instruction limit reached |
| 03, longer bounded sample | 352,159,162 last reported | 44,866 last reported | 90,170,000 last reported | 229.18 → 829.21 s (600.03 s) | `143`; preconfigured TERM timeout |
| 04, reference | 8,000,000 | 2,855 | Not reported | 1187.13 → 1197.90 s (10.77 s) | `3`; retired-instruction limit |
| 05, regular native | 8,000,000 | 2,855 | Not reported | 1207.09 → 1223.42 s (16.33 s) | `3`; retired-instruction limit |
| 06, fixed native / two-way cache | 8,000,000 | 2,855 | 143,746 | 1378.65 → 1387.57 s (8.92 s) | `3`; retired-instruction limit |

Sample 01 has no guest serial output. Sample 02 contains the KASLR message
quoted above. Its final RIP is `0x0000000005012711`. Raw status `3` is recorded
as returned; neither sample is presented as a completed guest boot or a clean
guest shutdown. The elapsed intervals are differences between captured
`/proc/uptime` values, not an end-to-end performance certification.

Sample 03 was started once in the background with a 3,200,000,000 retired
instruction cap, 440,000-call cap, and `timeout -s TERM -k 5 600`. Its start
command is present at the end of capture 02. The complete exported status and
logs confirm that the predetermined timeout ended it with raw status 143 and
final runner text `Terminated`.
The last progress entries are 336,151,994 / 42,912 / RIP `0x0500cbe4`,
344,155,578 / 43,889 / RIP `0x05000f05`, and
352,159,162 / 44,866 / RIP `0x05000da5` (retired / calls / RIP).
The last native-sync line is 90,170,000. These are last printed counters,
not exact totals at termination. Guest serial still contains only the KASLR
message. No unsupported-instruction stop or guest `/init` is reported.
The [complete sample archive](evidence/p0-physical-linux-20261217/first-physical/samples-01-03.tgz)
preserves all 17 regular log/status members;
[its index](evidence/p0-physical-linux-20261217/first-physical/samples-01-03-index.json)
records every member's size and SHA. The third cumulative capture retains an
unsuccessful initial tar/gzip export and the subsequent successful export.
Those transport events are separate from the guest execution outcome.

## Current performance investigation

The 600-second native-engine run did not reach a later guest boot witness.
This establishes a wall-time limit for the attempted configuration; it does
not by itself diagnose a decoder defect or prove that guest execution was
semantically correct throughout. The existing supported reference target was
built for AArch64 from the same Skrillex source, with no source changes:
[reference-build-receipt.json](evidence/p0-physical-linux-20261217/first-physical/reference-build-receipt.json),
[build log](evidence/p0-physical-linux-20261217/first-physical/reference-build.log),
and [ELF inspection](evidence/p0-physical-linux-20261217/first-physical/reference-readelf.txt).
Its static ELF is 925,680 bytes, SHA256
`e3ff307516f6a92096b52b30984fd40ff96d099b1ecda40ab58c1cc0b8850d79`.
Root verified that hash after transfer to a separate RAM path on the same host.

The [complete comparison archive](evidence/p0-physical-linux-20261217/first-physical/samples-04-06.tgz)
and [member index](evidence/p0-physical-linux-20261217/first-physical/samples-04-06-index.json)
verify samples 04–06 directly. Sample 04 uses `reference`; sample 05 uses
`native` with the same new ELF. Sample 06 uses a separately built fixed-cache
ELF with the existing `SKR_X64_FIXED_CACHE_2WAY=1` option. Its
[build receipt](evidence/p0-physical-linux-20261217/first-physical/fixed2way-build-receipt.json)
records 926,216 bytes, SHA256
`61c619eabd072ed05564fb7e10476e4317d9e8de61f74ed893d890cc70792a35`.
All three builds use the same Skrillex source commit; no product source was
changed for these comparisons.

Samples 02, 04, 05 and 06 each finish at 8,000,000 retired instructions and
2,855 calls, with the same reported RIP `0x05012711`, memory field
`0x05033c38`, and RCX `0x32`. Their guest serial files are byte-identical
45-byte KASLR output. The complete sample 04 and 05 runner logs are also
byte-identical. This establishes agreement in the recorded fields and logs,
not complete machine-state equivalence.

The recorded elapsed times are fixed native 8.90 s, reference 10.77 s,
regular native 16.33 s, and fixed two-way 8.92 s. The two-way cache reduces
reported syncs from 170,788 to 143,746 without a material elapsed-time gain in
this sample. These single bounded comparisons demonstrate no useful speedup
for the cold-start problem. Guest `/init` and an interactive guest shell remain
unverified. A separate minimal x86-64 Linux source artifact is being prepared
to reduce diagnostic cold-start cost; its results belong in a later receipt.
The Ubuntu kernel identified by `fc6f2a37...` remains the unchanged primary
compatibility target and has not completed boot.

## Evidence and retained boundaries

| Raw record | Bytes | SHA256 |
|---|---:|---|
| [first-physical-sample-01.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-01.serial) | 1,976 | `81b3694291d6a85f0d39d1404d531373ddaac6fb26bb3106b9236411b29cf7cc` |
| [first-physical-sample-02.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-02.serial) | 4,672 | `c6a3bf7b6c870fef0c97ee6ea14502784e11c91bc1f3e7a1a93cd28a91486576` |
| [first-physical-sample-03.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-03.serial) | 61,058 | `bac736e48e2451e589eaf25b70d8d3ce93c75f50548d20cc84fd668af19b456a` |
| [samples-01-03.tgz](evidence/p0-physical-linux-20261217/first-physical/samples-01-03.tgz) | 37,648 | `c771c413677cfce97d66146b4806610370ed90420880d3f505b22ee246ee0c14` |
| [first-physical-sample-06.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-06.serial) | 76,761 | `ee9abe59414993175c163dd3005bdaed0a8ac8f2fb89f204b8eeca70a7ca6274` |
| [samples-04-06.tgz](evidence/p0-physical-linux-20261217/first-physical/samples-04-06.tgz) | 2,374 | `5a4bf1bce4f6d47d07044cc466af89ca24af9db55ec4cfcf40109bbbbf546cd1` |

Captures are cumulative: 02 starts with the exact bytes of 01, and 06 starts
with the exact bytes of 03. The two archives preserve individual sample files.
Do not count earlier samples twice. Original CRLF and terminal control bytes
are preserved; scoped Git attributes prevent newline conversion. The
machine-readable summary is
[physical-observation.json](evidence/p0-physical-linux-20261217/first-physical/physical-observation.json).

The [staging plan](evidence/p0-physical-linux-20261217/first-physical/stage-v1-plan.json),
[staging result](evidence/p0-physical-linux-20261217/first-physical/stage-v1-result.json),
and raw UTF-16 [protected baseline](evidence/p0-physical-linux-20261217/first-physical/protected-before-manifest.json)
are preserved. Staging completed at 22:36:40.471352 UTC after payload and INI
read-back and successful before/after checks for all 15 protected files.
Those include working A, shared IPL, common firmware, and both A/B journal
records. The write list contains only eight files in the new private prefix
and its one additional INI.

The [post-stage A/B observation](evidence/p0-physical-linux-20261217/first-physical/33-after-stage-ab.json)
at 22:37:23.667648 UTC records running and confirmed A, sequence 132, no trial,
and zero attempts remaining. A matches its journal. The retained B payload does
not match its journal and is not qualified for activation by this result.
No post-launch protected-file comparison is inferred from the serial logs.

The reviewed [driver source](evidence/p0-physical-linux-20261217/first-physical/stage-driver-source.txt)
is retained as LF text. The actual Windows plan records its CRLF hash;
[stage-driver-line-endings.json](evidence/p0-physical-linux-20261217/first-physical/stage-driver-line-endings.json)
shows that LF-to-CRLF conversion alone exactly reproduces that hash. The
current SC7 B01 file, with fuse-version header 25, is retained. The
[recovery qualification](evidence/p0-physical-linux-20261217/l4t49-recovery/README.md)
records the archive differences and live launch guard. No suspend was requested.

The reference and fixed-two-way binaries were transferred only into `/run/p0`.
Their [reference](evidence/p0-physical-linux-20261217/first-physical/reference-transfer-manifest.json)
and [fixed-two-way](evidence/p0-physical-linux-20261217/first-physical/fixed2way-transfer-manifest.json)
manifests match the wire and decoded ELF hashes printed by the physical host
in capture 06. Normalized LF driver sources are retained for context;
[their line-ending receipt](evidence/p0-physical-linux-20261217/first-physical/transfer-driver-line-endings.json)
records derived CRLF variants without claiming that local LF and executed
Windows script hashes are identical. Historical transfer/build
`physical_execution=false` fields are preserved at their original scope.

The unverified milestones are guest cold boot through `/init`, bidirectional
guest console input with a verifiable command/response, persistent installation,
and the separate direct bare-metal path. Preserve
`memory_ownership_verified=false`, `all_dma_verified=false`,
`cpu_stop_verified=false`, and `launch_authorized=false` for that direct path.
Native Linux managing this hosted process does not satisfy those independent
receiver admission conditions.

## Review branches

The Primary GitHub connector confirms that both continuations are open Draft
PRs, unmerged at this observation:

- [Exoboot #284](https://github.com/Garyu-tt/exoboot/pull/284),
  `p0/physical-linux-20261217` → `integration/b130-shared-ui-20261217`,
  stacked on [#283](https://github.com/Garyu-tt/exoboot/pull/283).
- [Skrillex #1668](https://github.com/Garyu-tt/skrillex/pull/1668),
  `p0/physical-linux-shell-20261217` → `integration/b130-ubuntu-20261217`,
  stacked on [#1656](https://github.com/Garyu-tt/skrillex/pull/1656).

This report closes the evidence intake for samples 01–06. Subsequent minimal
kernel builds or physical results extend it in a separate commit; they must
not replace these Ubuntu-input observations or promote pending guest-boot
criteria to success.

Root's latest read-only default-ref comparison at 23:05 UTC still reports
Exoboot `master` at `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781` and
Skrillex `main` at `eb5cd79e192554eef3b8a71f49257730c673d2d2`, both
`identical`, zero ahead/behind commits and zero changed files. No new default
branch source delta was present at that check.
